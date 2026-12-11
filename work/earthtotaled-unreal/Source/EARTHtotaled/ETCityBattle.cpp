#include "ETCityBattle.h"
#include "ETAgentMovement.h"
#include "ETConquest.h"
#include "ETCommandUI.h"
#include "ETRoadWatch.h"
#include "ETDeath.h"
#include "ETGame.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInterface.h"

namespace ETWatch
{
    static const AETCitySoldier* FrontRifleman(const AETWorld& World)
    {
        const auto& S=*World.State;
        const AETCitySoldier* Front=nullptr;double Best=MAX_dbl;
        for(const auto& Unit:World.WatchSoldiers){
            const auto* Soldier=Unit.Get();
            if(!Soldier||!Soldier->Column||Soldier->SiteId!=S.Conquest.MarchTo||ETConquest::SoldierHealth(S,Soldier->File)<=0)continue;
            const auto* Enemy=Soldier->Contact.Get();
            if(!Enemy||Enemy->Health<=0)continue;
            const double Range=FVector::DistSquared2D(Enemy->GetActorLocation(),Soldier->GetActorLocation());
            if(Range<Best){Best=Range;Front=Soldier;}
        }
        return Front;
    }

    FVector2D Focus(const AETWorld& World)
    {
        const auto& S=*World.State;
        if(S.Conquest.MarchTo<0&&S.Conquest.Incoming>0)return ETConquest::ReliefPosition(S,float(S.Conquest.Remainder));
        if(S.Conquest.MarchTo<0||S.Conquest.MarchLeft>0)return ETConquest::ColumnPosition(S,float(S.Conquest.Remainder));
        if(const auto* Rifleman=FrontRifleman(World)){
            const auto Here=FVector2D(Rifleman->GetActorLocation());
            const auto To=FVector2D(Rifleman->Contact->GetActorLocation())-Here;
            return Here+To.GetSafeNormal()*FMath::Min(220.,To.Size()*.20);
        }
        FVector2D Center(0,0);int Living=0;
        for(const auto& Unit:World.WatchSoldiers){
            const auto* Soldier=Unit.Get();
            if(Soldier&&Soldier->Column&&Soldier->SiteId==S.Conquest.MarchTo&&ETConquest::SoldierHealth(S,Soldier->File)>0){
                Center+=FVector2D(Soldier->GetActorLocation());++Living;
            }
        }
        if(Living)return Center/Living;
        for(const auto& Record:S.Conquest.WatchPositions){Center+=FVector2D(Record.Value);++Living;}
        return Living?Center/Living:ETConquest::Objective(S.Conquest.MarchTo);
    }

    bool ObservesBattle(const AETWorld& World,int Site,const AETCharacter& Player)
    {
        if(Site<0||Site!=World.State->Conquest.MarchTo)return false;
        FVector Viewer=Player.GetActorLocation();
        ETCommandUI::WatchPosition(Player,Viewer);
        const FVector2D Center=FVector2D(ETConquest::Cell(Site))*ETNav::DistrictSpacing;
        const double Radius=FMath::Clamp(World.State->ViewDistance*100.-3500.,31000.,50000.);
        return FVector2D::DistSquared(Center,FVector2D(Viewer))<FMath::Square(Radius);
    }

    FVector2D EngagementHeading(const AETWorld& World)
    {
        const auto& C=World.State->Conquest;
        if(C.MarchTo<0||C.MarchLeft>0)return FVector2D::ZeroVector;
        const auto* Rifleman=FrontRifleman(World);
        return Rifleman?FVector2D(Rifleman->Contact->GetActorLocation()-Rifleman->GetActorLocation()).GetSafeNormal():FVector2D::ZeroVector;
    }

    bool HuntsTownPlayer(const AETAgent& Walker,const AETCharacter& Player)
    {
        if(Walker.TownIndex==INDEX_NONE||!Walker.World||Walker.Kind!=TEXT("walker"))return false;
        const FVector Here=Player.GetActorLocation();
        if(Walker.TownCell.Y==-100000&&Walker.TownCell.X>=100000&&Walker.World->Watershed.Active()){
            const auto* Town=Walker.World->State->Towns.Find(Walker.TownCell);
            return Town&&Town->BellUntil>Walker.World->State->Elapsed&&FVector::DistSquared2D(Walker.Home,Here)<FMath::Square(23000.);
        }
        return ETNav::District(FVector2D(Here))==Walker.TownCell&&Walker.World->InCity(Here)
            &&Walker.World->TownRemaining(Walker.TownCell)>0 && ([&]{const auto* Town=Walker.World->State->Towns.Find(Walker.TownCell);return Town&&Town->BellUntil>Walker.World->State->Elapsed;})();
    }

    FVector AlongStreet(FIntPoint Town,FVector From,FVector To)
    {
        // Same avenue and street centerlines as ETNav::Roads. Walk a block to the next
        // crossing when a building masks the survivor, then use the normal ground solver.
        const FVector Origin(ETNav::TownOrigin(Town),0);
        const FVector Start=From-Origin,Goal=To-Origin;
        auto Lane=[](double Value,double First){return First+6400.*FMath::Clamp(FMath::RoundToInt((Value-First)/6400.),-3,3);};
        const double Column=Lane(Goal.X,3200),Row=Lane(Goal.Y,-1700);
        const double MyColumn=Lane(Start.X,3200),MyRow=Lane(Start.Y,-1700);
        FVector Via=Goal;
        if(FMath::Abs(Start.Y-Row)<460.){
            if(FMath::Abs(Start.X-Column)>560.)Via=FVector(Column,Row,0);
        }else if(FMath::Abs(Start.X-Column)<460.)Via=FVector(Column,Row,0);
        else if(FMath::Abs(Start.X-MyColumn)<460.)Via=FVector(MyColumn,Row,0);
        else if(FMath::Abs(Start.Y-MyRow)<460.)Via=FVector(Column,MyRow,0);
        else if(FMath::Abs(Start.X-MyColumn)<FMath::Abs(Start.Y-MyRow))Via=FVector(MyColumn,Start.Y,0);
        else Via=FVector(Start.X,MyRow,0);
        return (Via-Start).GetSafeNormal2D();
    }

    AETCitySoldier* BlockingSoldier(const AETAgent& Walker,const AETCharacter& Player)
    {
        if(!Walker.World||Walker.TownIndex<0||Walker.Kind!=TEXT("walker"))return nullptr;
        const auto& C=Walker.World->State->Conquest;
        if(C.MarchLeft>0||C.MarchTo<0||ETConquest::Cell(C.MarchTo)!=Walker.TownCell)return nullptr;
        const FVector Here=Walker.GetActorLocation();
        double Best=MAX_dbl;
        if(Player.Panel!=TEXT("rail-watch")&&HuntsTownPlayer(Walker,Player)){
            Best=FVector::DistSquared(Here,Player.GetActorLocation())*.87;
            if(Best<FMath::Square(Walker.PlayerAggro>0?1800.:250.))return nullptr;
        }
        AETCitySoldier* Target=nullptr;
        for(const auto& Weak:Walker.World->WatchSoldiers){
            auto* Ally=Weak.Get();
            if(!Ally||!Ally->Column||Ally->SiteId!=C.MarchTo)continue;
            const double Range=FVector::DistSquared(Ally->GetActorLocation(),Here);
            if(Range<Best){Best=Range;Target=Ally;}
        }
        return Target;
    }

    void FitWalkerArmor(AETAgent& Walker,int Protection)
    {
        if(Protection<1)return;
        auto Plate=[&](const TCHAR* Shape,const TCHAR* Finish,FVector At,FVector Scale,FRotator Angle){
            auto* Piece=NewObject<UStaticMeshComponent>(&Walker);
            Walker.AddInstanceComponent(Piece);Piece->SetupAttachment(Walker.GetRootComponent());
            Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Shape));Piece->SetMaterial(0,Walker.World->Material(Finish));
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);Piece->SetCanEverAffectNavigation(false);
            Piece->SetRelativeLocationAndRotation(At,Angle);Piece->SetRelativeScale3D(Scale);Piece->RegisterComponent();
        };
        constexpr const TCHAR* Dome=TEXT("/Engine/BasicShapes/Sphere.Sphere");
        constexpr const TCHAR* Slab=TEXT("/Engine/BasicShapes/Cube.Cube");
        Plate(Slab,TEXT("Canvas"),FVector(14,0,121),FVector(.075,.078,.47),FRotator(7,0,27));
        Plate(Dome,TEXT("Rust"),FVector(5,-21,138),FVector(.25,.28,.17),FRotator(-12,8,25));
        if(Protection>=2){
            Plate(Slab,TEXT("DarkMetal"),FVector(17,1,123),FVector(.09,.33,.25),FRotator(7,-5,6));
            Plate(Dome,TEXT("Steel"),FVector(6,22,137),FVector(.26,.29,.21),FRotator(12,8,-23));
        }
        if(Protection>=3){
            Plate(Dome,TEXT("Rust"),FVector(12,0,166),FVector(.27,.24,.17),FRotator(12,4,2));
            Plate(Slab,TEXT("Steel"),FVector(19,0,110),FVector(.065,.31,.12),FRotator(15,7,9));
        }
    }
}

AETCitySoldier::AETCitySoldier()
{
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WatchUniform"));SetRootComponent(Body);
    Rifle=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ServiceRifle"));Rifle->SetupAttachment(Body);
    for(auto* Part:{Body,Rifle})Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AETCitySoldier::Enlist(AETWorld& InWorld,int InSite,int Slot,bool InColumn)
{
    Field=&InWorld;SiteId=InSite;File=Slot;Column=InColumn;Post=GetActorLocation();
    Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Slot%2?TEXT("/Game/EARTHtotaled/Art/SM_WatchScout.SM_WatchScout"):TEXT("/Game/EARTHtotaled/Art/SM_WatchRifleman.SM_WatchRifleman")));
    Field->DressMesh(Body,TEXT("Canvas"));
    for(int I=0;I<Body->GetNumMaterials();++I){
        auto* Base=Body->GetMaterial(I);
        if(!Base)continue;
        const auto Name=Base->GetName();
        if(Name==TEXT("M_Skin")||Name==TEXT("M_Greenline"))continue;
        auto* Animated=LoadObject<UMaterialInterface>(nullptr,*(TEXT("/Game/EARTHtotaled/Materials/Motion/")+Name+TEXT(".")+Name));
        if(Animated)Body->SetMaterial(I,Animated);
    }
    Body->SetEvaluateWorldPositionOffset(true);Body->SetBoundsScale(1.3f);
    Rifle->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/EARTHtotaled/Art/SM_Weapon3.SM_Weapon3")));
    Field->DressMesh(Rifle,TEXT("Steel"));Rifle->SetRelativeScale3D(FVector(.82));
    FireDelay=.4f+.16f*File;ScanDelay=.12f*File;Stride=File;PatrolLeg=File*2;Animate(0,0);
}

void AETCitySoldier::Hit(float Damage,FVector Impact)
{
    if(!Field||Damage<=0||(!Relief&&(!Column||ETConquest::SoldierHealth(*Field->State,File)<=0)))return;
    Flinch=.28f;
    Field->ImpactSound(GetActorLocation()+FVector(0,0,107),false,false);
    if(!(Relief?ETConquest::HurtRelief(*Field->State,Damage):ETConquest::HurtSoldier(*Field,SiteId,File,Damage)))return;
    ETDeath::Fall(*this,TEXT("soldier"),Impact);
    Field->Say(TEXT("Watch rifleman down"));Destroy();Field->Save();
}

void AETCitySoldier::Animate(float Distance,float Delta)
{
    Stride=FMath::Fmod(Stride+Distance*.045f,2.f*PI);
    const float Drive=Delta>0?FMath::Clamp(Distance/(220.f*Delta),0.f,1.f):0.f;
    const auto Ahead=GetActorForwardVector();
    const auto& C=Field->State->Conquest;
    const bool Pinned=(Column&&C.MainRoad.Blocked)||(Relief&&C.ReliefRoad.Blocked);
    const float Interval=Pinned?ETRoadWatch::ExchangeSeconds:ETConquest::RifleInterval;
    const float Recoil=FMath::Clamp((FireDelay-Interval+.16f)*6.f,0.f,1.f);
    const float Stagger=Flinch/.28f;
    Body->SetCustomPrimitiveDataVector4(0,FVector4(Stride,Drive,Recoil-Stagger,1));
    Body->SetCustomPrimitiveDataVector4(4,FVector4(Ahead.X,Ahead.Y,1,0));
    Rifle->SetRelativeRotation(FRotator(Recoil*8-Stagger*12-Drive*4,-15,FMath::Sin(Stride)*Drive*2));
    Rifle->SetRelativeLocation(FVector(24-Recoil*4,16,113+Drive*FMath::Cos(Stride)*2));
}

void AETCitySoldier::Walk(FVector Direction,float Speed,float Delta,AActor* Target)
{
    const auto Travel=ETAgentMovement::GroundStep(*this,*Field,Direction,Speed,Delta,Target,false,File%2?-1:1);
    Animate(Travel.Size2D(),Delta);
}

void AETCitySoldier::Patrol(float Delta)
{
    static const FVector2D Corners[]={{0,0},{1400,0},{1400,550},{0,550}};
    const FVector Goal=Post+FVector(Corners[PatrolLeg%4]*(File%2?-1.:1.),0);
    if(FVector::DistSquared2D(Goal,GetActorLocation())<FMath::Square(95.))PatrolLeg=(PatrolLeg+1)%4;
    Walk(Goal-GetActorLocation(),142.f,Delta);
}

void AETCitySoldier::Step(float Delta)
{
    FireDelay-=Delta;ScanDelay-=Delta;Flinch=FMath::Max(0.f,Flinch-Delta);
    const auto& C=Field->State->Conquest;
    if(Column&&C.MarchTo!=SiteId)return;
    const FVector Here=GetActorLocation();
    const bool OnRoad=Relief||(Column&&C.MarchLeft>0);
    const bool Stopped=OnRoad&&(Relief?C.ReliefRoad:C.MainRoad).Blocked;
    if(OnRoad&&!Stopped){
        Contact.Reset();
        const auto To=MarchGoal-Here;
        const float Speed=FMath::Clamp(float(To.Size2D())*2,0.f,ETConquest::WalkSpeed*1.4f);
        Walk(To,Speed,Delta);
        return;
    }
    if(!Column&&!Relief){Patrol(Delta);return;}
    if(Stopped)Contact=Field->RoadPatrols[Relief];
    else if(ScanDelay<=0){
        ScanDelay=.55f+.07f*File;double Best=MAX_dbl;
        Contact.Reset();
        for(const auto& Entry:Field->TownUnits){
            auto* Z=Entry.Value.Get();
            if(!Z||Z->Health<=0||Z->TownCell!=ETConquest::Cell(SiteId))continue;
            const double Distance=FVector::DistSquared2D(Here,Z->GetActorLocation());
            if(Distance<Best){Best=Distance;Contact=Z;}
        }
    }
    auto* Z=Contact.Get();
    if(!Z||Z->Health<=0){
        if(Stopped){Animate(0,Delta);return;}
        Patrol(Delta);return;
    }
    const FVector Muzzle=Here+FVector(0,0,110),To=Z->AimPoint();
    FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(ETWatchRifle),false,this);
    const bool Clear=!GetWorld()->LineTraceSingleByChannel(Hit,Muzzle,To,ECC_Visibility,Q)||Hit.GetActor()==Z;
    const auto Distance=FVector::Dist2D(Here,To);
    if(!Clear||Distance>3800.){
        const auto Heading=!Stopped&&!Clear&&Distance>3300.?ETWatch::AlongStreet(Z->TownCell,Here,To):To-Here;
        Walk(Heading,ETConquest::WalkSpeed,Delta,Z);
    }else{
        ETAgentMovement::Face(*this,To-Here,Delta);
        if(FireDelay<=0&&FVector::DotProduct(GetActorForwardVector(),(To-Here).GetSafeNormal2D())>.90){
            FireDelay=Stopped?ETRoadWatch::ExchangeSeconds:ETConquest::RifleInterval;
            const auto& Road=Relief?C.ReliefRoad:C.MainRoad;
            // Pinned pairs alternate covering fire with aimed shots. The player can flank at any time.
            const bool Aimed=!Stopped||(Road.Exchanges+File*2)%4==1;
            FVector End=To;
            if(!Aimed){
                const float Side=(Road.Exchanges+File)%2?1.f:-1.f;
                End+=FVector::CrossProduct((To-Muzzle).GetSafeNormal2D(),FVector::UpVector)*Side*(95.f+25.f*(File%3));
                End.Z-=45.f;
                if(GetWorld()->LineTraceSingleByChannel(Hit,Muzzle,End,ECC_Visibility,Q))End=Hit.ImpactPoint;
            }
            if(auto* Trace=GetWorld()->SpawnActor<AETEnemyBolt>(Muzzle,FRotator::ZeroRotator))Trace->Beam(Field,End);
            Field->SpatialSound(TEXT("Fire0"),Muzzle,.6f,1.05f,20000);
            if(Aimed)Z->TakeDamage(ETConquest::RifleDamage,FDamageEvent(),nullptr,this);
        }
        Animate(0,Delta);
    }
}

void AETWorld::TickCityBattle(AETCharacter* P,float Delta)
{
    if(!P)return;
    auto& S=*State;auto& C=S.Conquest;
    FVector Viewer=P->GetActorLocation();
    ETCommandUI::WatchPosition(*P,Viewer);
    ETRoadWatch::Stream(*this,Viewer);
    const int Town=ETConquest::Site(ETNav::District(FVector2D(Viewer)));
    const int Garrison=C.Active&&InCity(Viewer)&&ETConquest::Held(S,Town)?Town:INDEX_NONE;
    const int GuardCount=Garrison>=0?FMath::Min(ETConquest::MaximumSquad,ETConquest::ReservesAt(S,Garrison)):0;
    const float Substep=FMath::Clamp(float(C.Remainder),0.f,.5f);
    const auto Center=ETConquest::ColumnPosition(S,Substep);
    const bool OnRoad=C.MarchLeft>0;
    const double ViewRadius=FMath::Clamp(S.ViewDistance*100.,26000.,50000.);
    const bool WatchColumn=C.MarchTo>=0&&(OnRoad
        ?FVector2D::DistSquared(Center,FVector2D(Viewer))<FMath::Square(ViewRadius)
        :ETWatch::ObservesBattle(*this,C.MarchTo,*P));
    const FVector2D Lead=OnRoad?ETConquest::ColumnPosition(S,Substep+1.f):Center;
    auto Heading=(Lead-Center).GetSafeNormal();
    if(OnRoad&&Heading.IsNearlyZero())Heading=(Center-ETConquest::ColumnPosition(S,-1.f)).GetSafeNormal();
    if(Heading.IsNearlyZero())Heading=FVector2D(1,0);
    const FVector2D Side(-Heading.Y,Heading.X);
    auto Goal=[&](int File){return Lead-Heading*(File/2*175.)+Side*((File%2?1.:-1.)*105.);};
    const bool HasRelief=C.Incoming>0&&C.ReliefTo>=0;
    const auto ReliefAt=HasRelief?ETConquest::ReliefPosition(S,Substep):Center;
    const bool WatchRelief=HasRelief&&FVector2D::DistSquared(ReliefAt,FVector2D(Viewer))<FMath::Square(ViewRadius);
    const auto ReliefLead=HasRelief?ETConquest::ReliefPosition(S,Substep+1.f):ReliefAt;
    auto ReliefHeading=(ReliefLead-ReliefAt).GetSafeNormal();
    if(ReliefHeading.IsNearlyZero())ReliefHeading=Heading;
    const FVector2D ReliefSide(-ReliefHeading.Y,ReliefHeading.X);
    auto ReliefGoal=[&](int File){return ReliefLead-ReliefHeading*(File/2*175.)+ReliefSide*((File%2?1.:-1.)*105.);};
    auto Occupied=[&](int Site,int File,bool Column,bool Relief){
        return WatchSoldiers.ContainsByPredicate([&](const auto& Weak){
            const auto* Unit=Weak.Get();return Unit&&Unit->SiteId==Site&&Unit->File==File&&Unit->Column==Column&&Unit->Relief==Relief;
        });
    };

    // Promote the actual departing guards or arriving relief into the formation.
    for(auto Weak:WatchSoldiers)if(auto* Unit=Weak.Get();Unit&&!Unit->Column){
        const bool Depart=OnRoad&&!Unit->Relief&&Unit->SiteId==C.From&&FVector2D::Distance(Center,ETConquest::Objective(C.From))<2200.;
        const bool Arrive=Unit->Relief&&!HasRelief&&!OnRoad&&Unit->SiteId==C.MarchTo;
        if(WatchColumn&&(Depart||Arrive)){
            for(int File=0;File<ETConquest::MaximumSquad;++File){
                if(ETConquest::SoldierHealth(S,File)<=0||Occupied(C.MarchTo,File,true,false))continue;
                Unit->Column=true;Unit->Relief=false;Unit->SiteId=C.MarchTo;Unit->File=File;break;
            }
        }else if(WatchRelief&&!Unit->Relief&&Unit->SiteId==C.ReliefFrom&&FVector2D::Distance(ReliefAt,ETConquest::Objective(C.ReliefFrom))<2200.){
            for(int File=0;File<C.Incoming;++File)if(!Occupied(C.ReliefTo,File,false,true)){
                Unit->Relief=true;Unit->SiteId=C.ReliefTo;Unit->File=File;break;
            }
        }
    }
    // Survivors take up posts in the city they won, beginning their watch where the shooting stopped.
    for(auto Weak:WatchSoldiers)if(auto* Unit=Weak.Get();Unit&&(Unit->Column||Unit->Relief)&&Unit->SiteId==Garrison&&Unit->SiteId!=C.MarchTo){
        if(Unit->Relief&&HasRelief)continue;
        for(int File=0;File<GuardCount;++File)if(!Occupied(Garrison,File,false,false)){
            Unit->Column=Unit->Relief=false;Unit->File=File;Unit->Post=Unit->GetActorLocation();
            Unit->Contact.Reset();break;
        }
    }

    for(int I=WatchSoldiers.Num()-1;I>=0;--I){
        auto* Ally=WatchSoldiers[I].Get();
        if(Ally&&(Ally->Column
                ?WatchColumn&&Ally->SiteId==C.MarchTo&&ETConquest::SoldierHealth(S,Ally->File)>0
                :Ally->Relief?WatchRelief&&Ally->SiteId==C.ReliefTo&&Ally->File<C.Incoming
                :Ally->SiteId==Garrison&&Ally->File<GuardCount))continue;
        if(Ally)Ally->Destroy();WatchSoldiers.RemoveAtSwap(I);
    }
    WatchTick-=Delta;
    if(WatchTick<=0){
        WatchTick=.45f;
        auto Muster=[&](int Site,int Slot,bool Mobile,bool Relief){
            if(Occupied(Site,Slot,Mobile,Relief))return;
            const auto Post=ETConquest::Objective(Site);
            FVector Spawn;bool Ready=false;
            if(Mobile||Relief){
                if(Relief)Spawn=FVector(ReliefGoal(Slot)-ReliefHeading*180.,0);
                else if(OnRoad)Spawn=FVector(Goal(Slot)-Heading*180.,0);
                else if(const auto* Last=C.WatchPositions.Find(Slot))Spawn=*Last;
                else Spawn=FVector(Post+FVector2D(970.+Slot/2*145.,(Slot%2?1:-1)*(440.+75*(Slot/2))),0);
                Ready=ETAgentMovement::FindGroundSpawn(*this,Spawn);
            }
            if(!Ready){
                const auto Anchor=Relief?ReliefAt:Mobile&&OnRoad?Center:Post;
                const FVector2D Rank(970.+(Slot/2)*145.,(Slot%2?1:-1)*(440.+75*(Slot/2)));
                for(double Bearing:{0.,90.,180.,270.,45.,225.}){
                    Spawn=FVector(Anchor+Rank.GetRotated(Bearing),0);
                    if(ETAgentMovement::FindGroundSpawn(*this,Spawn)){Ready=true;break;}
                }
            }
            if(!Ready)return;
            if(auto* Unit=GetWorld()->SpawnActor<AETCitySoldier>(Spawn,FVector(Relief?ReliefHeading:Heading,0).Rotation())){
                Unit->Enlist(*this,Site,Slot,Mobile);Unit->Relief=Relief;WatchSoldiers.Add(Unit);
            }
        };
        for(int File=0;File<GuardCount;++File)Muster(Garrison,File,false,false);
        if(WatchColumn)for(int File=0;File<ETConquest::MaximumSquad;++File)
            if(ETConquest::SoldierHealth(S,File)>0)Muster(C.MarchTo,File,true,false);
        if(WatchRelief)for(int File=0;File<C.Incoming;++File)Muster(C.ReliefTo,File,false,true);
    }
    for(auto Weak:WatchSoldiers)if(auto* Ally=Weak.Get()){
        if(Ally->Column){Ally->MarchGoal=FVector(Goal(Ally->File),0);}
        else if(Ally->Relief){Ally->MarchGoal=FVector(ReliefGoal(Ally->File),0);}
        Ally->Step(Delta);
        if(!OnRoad&&Ally->Column&&C.MarchTo==Ally->SiteId&&ETConquest::SoldierHealth(S,Ally->File)>0){
            const FVector Here=Ally->GetActorLocation();
            if(FVector2D::DistSquared(FVector2D(Here),FVector2D(ETConquest::Cell(C.MarchTo))*ETNav::DistrictSpacing)<FMath::Square(39000.))
                C.WatchPositions.Add(Ally->File,Here);
        }
    }
    if(WatchColumn&&!OnRoad&&C.MarchTo>=0){
        const auto District=ETConquest::Cell(C.MarchTo);
        const FVector2D Origin=ETNav::TownOrigin(District);
        for(const auto& Resident:TownUnits){
            const auto* Walker=Resident.Value.Get();
            if(!Walker||Walker->TownCell!=District||Walker->TownIndex<0||Walker->Health<=0)continue;
            const auto Here=Walker->GetActorLocation();
            if(FVector2D::DistSquared(FVector2D(Here),Origin)<FMath::Square(39000.))C.WalkerPositions.Add(Walker->TownIndex,Here);
        }
    }
}
