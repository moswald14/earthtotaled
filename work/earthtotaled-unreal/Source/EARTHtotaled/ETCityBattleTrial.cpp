#include "ETCityBattle.h"
#include "ETAgentMovement.h"
#include "ETConquest.h"
#include "ETCommandUI.h"
#include "ETDeath.h"
#include "ETGame.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// Used only by the opt-in conquest playtest in a disposable survivor profile.
void ETWatch::TestPhysical(AETWorld& W,AETCharacter& P,TFunctionRef<void(bool,const FString&)> Check)
{
    constexpr int SiteId=1;
    const auto Cell=ETConquest::Cell(SiteId);
    const FVector2D Base=FVector2D(Cell)*ETNav::DistrictSpacing;
    auto& S=*W.State;
    const auto Original=S.Conquest;
    const auto Towns=S.Towns;
    const auto PriorHealth=S.AgentHealth;
    const auto Previous=P.GetActorLocation();
    const FString PreviousPanel=P.Panel;
    const bool Safe=W.AtRefuge;
    const float Grace=P.EnemyReacquireTime;
    W.AtRefuge=false;P.EnemyReacquireTime=0;P.Panel.Empty();
    S.Towns.Remove(Cell);S.Conquest=FETConquestState();
    S.Conquest.HeldMask=1;S.Conquest.Active=true;S.Conquest.HeardCall=true;
    auto& C=S.Conquest;
    C.RulesVersion=2;C.RecruitElapsed.SetNumZeroed(ETConquest::Sites);C.ReservesByCity.Init(0,ETConquest::Sites);
    const auto Home=ETConquest::Objective(0);
    P.SetActorLocation(FVector(Home,W.SurfaceHeight(Home.X,Home.Y)+95));
    C.Soldiers=C.ReservesByCity[0]=2;W.WatchTick=0;W.TickCityBattle(&P,.05f);
    TArray<TWeakObjectPtr<AETCitySoldier>> Volunteers=W.WatchSoldiers;
    C.Soldiers=C.ReservesByCity[0]=0;C.From=0;C.MarchTo=SiteId;C.MarchStrength=2;
    C.MarchLeft=C.MarchDuration=ETConquest::MarchSeconds(S,0,SiteId);
    W.WatchTick=0;W.TickCityBattle(&P,.05f);
    Check(Volunteers.Num()==2&&W.WatchSoldiers.Num()==2&&Volunteers[0].IsValid()&&Volunteers[0]->Column&&Volunteers[1].IsValid()&&Volunteers[1]->Column,
        TEXT("Exactly two human volunteers at Shelter become the departing patrol without duplicate garrison actors"));
    C.From=0;C.MarchTo=SiteId;C.MarchStrength=4;
    C.WatchHealth.Init(0.f,ETConquest::MaximumSquad);
    for(int I=0;I<C.MarchStrength;++I)C.WatchHealth[I]=ETConquest::WatchMaxHealth;
    C.MarchDuration=ETConquest::MarchSeconds(S,0,SiteId);C.MarchLeft=C.MarchDuration*.50f;
    W.WatchTick=0;W.TickCityBattle(&P,.05f);
    const auto Road=ETConquest::ColumnPosition(S);
    const auto RouteHeading=(ETConquest::ColumnPosition(S,1.f)-Road).GetSafeNormal();
    for(int X:{-1,1})for(int Y:{-1,1}){
        const auto XY=Road+FVector2D(X*1200.,Y*1200.);
        W.EnsureRegion(FIntPoint(FMath::FloorToInt32(XY.X/W.RegionSize),FMath::FloorToInt32(XY.Y/W.RegionSize)));
    }
    const auto Shoulder=Road+FVector2D(-RouteHeading.Y,RouteHeading.X)*1250.;
    P.SetActorLocation(FVector(Shoulder,W.SurfaceHeight(Shoulder.X,Shoulder.Y)+95));
    auto File=[&](int Slot)->AETCitySoldier*{
        for(auto Weak:W.WatchSoldiers)if(auto* Unit=Weak.Get();Unit&&Unit->Column&&Unit->File==Slot)return Unit;
        return nullptr;
    };
    W.WatchTick=0;W.TickCityBattle(&P,.05f);
    auto* Scout=File(0);
    const FVector First=Scout?Scout->GetActorLocation():FVector::ZeroVector;
    for(int I=0;I<10;++I){ETConquest::Advance(W,.2f);W.TickCityBattle(&P,.2f);}
    const auto Travel=Scout?Scout->GetActorLocation()-First:FVector::ZeroVector;
    Check(Scout&&File(3)&&FVector2D::DotProduct(FVector2D(Travel),RouteHeading)>135.&&Travel.Size2D()<1100.,
        FString::Printf(TEXT("The live four-person column advances %.0f cm on its actual road while Mara watches"),Travel.Size2D()));
    C.ReliefFrom=0;C.ReliefTo=SiteId;C.Incoming=2;C.ReliefLeft=C.MarchLeft+9;
    W.WatchTick=0;W.TickCityBattle(&P,.1f);
    int Relief=0;for(auto Weak:W.WatchSoldiers)if(auto* A=Weak.Get();A&&A->Relief&&Scout
        &&FVector::Dist2D(A->GetActorLocation(),Scout->GetActorLocation())>600.)++Relief;
    Check(Relief==2&&C.MarchStrength==4,TEXT("Two live relief troops follow their own route behind the four-person column"));
    C.Incoming=0;C.ReliefLeft=0;C.ReliefFrom=C.ReliefTo=INDEX_NONE;
    P.SetActorLocation(Previous);W.WatchTick=0;W.TickCityBattle(&P,.1f);
    Check(!File(0)&&C.MarchStrength==4,TEXT("Leaving the road streams the column out and preserves its four living files"));
    P.SetActorLocation(FVector(Shoulder,W.SurfaceHeight(Shoulder.X,Shoulder.Y)+95));W.WatchTick=0;W.TickCityBattle(&P,.1f);
    Check(File(0)&&File(3)&&C.MarchLeft<C.MarchDuration*.50f,TEXT("Rejoining the march restores the column at its later position"));
    // Visit the battle district ahead of the approaching squad, then let it arrive.
    for(int X:{-1,1})for(int Y:{-1,1}){
        const FVector2D At=Base+FVector2D(X*4500,Y*7000);
        W.EnsureRegion(FIntPoint(FMath::FloorToInt(At.X/W.RegionSize),FMath::FloorToInt(At.Y/W.RegionSize)));
    }
    const FVector2D Edge=Base+FVector2D(21500,-1700);
    P.SetActorLocation(FVector(Edge,W.SurfaceHeight(Edge.X,Edge.Y)+94));
    W.TownTick=0;W.TickTowns(&P,1);
    TArray<AETAgent*> Roster;
    int Following=0,Moving=0,Distant=0;
    for(const auto& Pair:W.TownUnits){
        auto* Z=Pair.Value.Get();if(!Z||Z->TownCell!=Cell)continue;
        Roster.Add(Z);
        const FVector Before=Z->GetActorLocation();
        if(FVector::Dist2D(Before,P.GetActorLocation())>14000)++Distant;
        Z->Tick(.18f);
        if(Z->AlertHold>0&&HuntsTownPlayer(*Z,P))++Following;
        if(FVector::Dist2D(Before,Z->GetActorLocation())>1.)++Moving;
    }
    Check(Roster.Num()==W.TownPopulation(Cell)&&Distant>0&&Following==Roster.Num()&&Moving>0,
        FString::Printf(TEXT("City entry rallies every living walker, including beyond old patrol range (%d residents, %d responding, %d distant, %d moving)"),Roster.Num(),Following,Distant,Moving));
    P.SetActorLocation(FVector(Base+FVector2D(34000,0),110));
    Check(Roster.Num()>0&&!HuntsTownPlayer(*Roster[0],P),TEXT("Crossing out of the occupied city ends the citywide pursuit order"));
    P.SetActorLocation(FVector(Edge,W.SurfaceHeight(Edge.X,Edge.Y)+94));
    W.WatchTick=0;W.TickCityBattle(&P,.1f);C.MarchLeft=0;
    W.WatchTick=0;W.TickCityBattle(&P,.1f);
    Check(W.WatchSoldiers.Num()==4,TEXT("The arriving four-person squad appears on the actual streets"));
    AETCitySoldier* Ally=W.WatchSoldiers.Num()?W.WatchSoldiers[0].Get():nullptr;
    if(Ally&&Roster.Num()){
        auto* Z=Roster[0];bool Open=false;
        const FVector From=Ally->GetActorLocation();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ETWatchTestStreet),false,Z);Query.AddIgnoredActor(Ally);
        for(int I=0;I<24;++I){
            FVector Spot=From+FRotator(0,I*15,0).Vector()*650;
            if(!ETAgentMovement::FindGroundSpawn(W,Spot)||W.GetWorld()->LineTraceTestByChannel(From+FVector(0,0,110),Spot+FVector(0,0,100),ECC_Visibility,Query))continue;
            Z->SetActorLocation(Spot);Open=true;break;
        }
        const float OldHP=Z->Health;
        Ally->SetActorRotation((Z->GetActorLocation()-From).Rotation());Ally->Contact=Z;Ally->ScanDelay=3;Ally->FireDelay=0;
        Ally->Step(.1f);
        Check(Open&&Z->Health<OldHP,TEXT("An armed human turns and shoots a real walker in an open lane"));
        const FVector Muzzle=Ally->GetActorLocation()+FVector(0,0,110);
        auto* Cover=W.Static(TEXT("SM_Block"),TEXT("Concrete"),(Muzzle+Z->AimPoint())*.5,FVector(1.5,1.5,3.));
        const float Protected=Z->Health;Ally->FireDelay=0;Ally->Step(.12f);
        Check(Cover&&Z->Health==Protected,TEXT("A concrete obstruction stops the soldier's shot"));
        if(Cover)Cover->Destroy();
        const auto Stance=Ally->GetActorLocation();
        for(int I=0;I<16;++I){
            FVector Near=Stance+FRotator(0,I*22.5,0).Vector()*112.;
            if(!ETAgentMovement::FindGroundSpawn(W,Near)||FVector::Dist2D(Near,Stance)>149.)continue;
            if(W.GetWorld()->LineTraceTestByChannel(Near+FVector(0,0,65),Stance+FVector(0,0,90),ECC_Visibility,Query))continue;
            Z->SetActorLocation(Near);
            if(BlockingSoldier(*Z,P)==Ally)break;
        }
        Z->AttackTime=0;Z->GroundWindup=0;Z->Tick(.04f);
        const bool Warning=Z->GroundWindup>0&&S.Conquest.MarchStrength==4;
        const int WoundedFile=Ally->File;
        for(int I=0;I<9;++I)Z->Tick(.04f);
        const float Wounded=ETConquest::SoldierHealth(S,WoundedFile);
        Check(Warning&&Wounded>0&&Wounded<ETConquest::WatchMaxHealth&&C.MarchStrength==4,
            TEXT("A real melee windup wounds one specific rifleman and leaves him on his feet"));
        W.TickCityBattle(&P,.05f);
        const auto Last=C.WatchPositions.FindRef(WoundedFile);
        P.SetActorLocation(Previous);W.WatchTick=0;W.TickCityBattle(&P,.05f);
        P.SetActorLocation(FVector(Edge,W.SurfaceHeight(Edge.X,Edge.Y)+94));W.WatchTick=0;W.TickCityBattle(&P,.05f);
        Ally=File(WoundedFile);
        Check(Ally&&FVector::Dist2D(Ally->GetActorLocation(),Last)<260.&&ETConquest::SoldierHealth(S,WoundedFile)==Wounded&&C.WalkerPositions.Contains(Z->TownIndex),
            TEXT("Returning to a street fight restores wounded soldiers and records living walker positions"));
        const auto Desk=ETConquest::Objective(0);
        P.SetActorLocation(FVector(Desk,W.SurfaceHeight(Desk.X,Desk.Y)+95));
        P.Panel=TEXT("rail-command");W.AtRefuge=true;
        const bool TuneIn=ETCommandUI::BeginWatch(P);
        auto SumHP=[&](){float Total=0;for(int I=0;I<ETConquest::MaximumSquad;++I)Total+=ETConquest::SoldierHealth(S,I);return Total;};
        const float BeforeRadio=SumHP(),MaraHP=S.Health;
        Z->AttackTime=0;Z->GroundWindup=0;
        for(int I=0;TuneIn&&I<58&&SumHP()==BeforeRadio;++I)Z->Tick(.045f);
        Check(TuneIn&&ObservesBattle(W,SiteId,P)&&SumHP()<BeforeRadio&&S.Health==MaraHP&&FVector2D::Distance(FVector2D(P.GetActorLocation()),Desk)<200.,
            TEXT("The live scout camera witnesses a walker injuring a soldier while Mara stays at her safe dispatch desk"));
        if(TuneIn)ETCommandUI::LeaveWatch(P);
        P.Panel.Empty();W.AtRefuge=false;P.SetActorLocation(FVector(Edge,W.SurfaceHeight(Edge.X,Edge.Y)+94));W.UpdateVisibility(P.GetActorLocation());
        int BeforeFalls=0;for(TActorIterator<AETFall> It(W.GetWorld());It;++It)++BeforeFalls;
        if(Ally)Ally->Hit(Wounded,FVector::ForwardVector);
        int AfterFalls=0;for(TActorIterator<AETFall> It(W.GetWorld());It;++It)++AfterFalls;
        Check(C.MarchStrength==3&&ETConquest::SoldierHealth(S,WoundedFile)==0&&AfterFalls>BeforeFalls,
            TEXT("A lethal hit creates a visible falling rifleman and removes exactly his file from the squad"));
        for(auto* Walker:Roster)if(IsValid(Walker))Walker->TakeDamage(1000,FDamageEvent(),nullptr,&W);
        W.TownTick=0;W.TickTowns(&P,1);W.WatchTick=0;W.TickCityBattle(&P,.1f);
        Check(ETConquest::Held(S,SiteId)&&W.TownRemaining(Cell)==0&&W.SettledCity(P.GetActorLocation())&&
            ETConquest::ReservesAt(S,SiteId)==3&&W.WatchSoldiers.Num()==3,
            TEXT("The three surviving soldiers become the new city's real watch and prevent reinfestation"));
    }else Check(false,TEXT("The city fielded both sides of the battle"));
    for(auto Weak:W.WatchSoldiers)if(auto* A=Weak.Get())A->Destroy();
    W.WatchSoldiers.Empty();W.WatchTick=0;
    // Let the ordinary street spawns fight a complete battle with no staging, player
    // attacks, abstract strikes, or direct health edits.
    S.Towns.Remove(Cell);C=FETConquestState();C.Active=true;C.HeldMask=1;C.RulesVersion=2;C.ReservesByCity.Init(0,ETConquest::Sites);
    C.RecruitElapsed.SetNumZeroed(ETConquest::Sites);C.From=0;C.MarchTo=SiteId;
    C.MarchDuration=ETConquest::MarchSeconds(S,0,SiteId);C.MarchStrength=2;
    C.WatchHealth.Init(0.f,ETConquest::MaximumSquad);C.WatchHealth[0]=C.WatchHealth[1]=ETConquest::WatchMaxHealth;
    W.TownTick=0;W.TickTowns(&P,1);
    const int Defenders=W.TownRemaining(Cell);
    int Steps=0;
    for(;Steps<1500&&C.MarchTo==SiteId;++Steps){
        W.TickCityBattle(&P,.15f);
        TArray<TWeakObjectPtr<AETAgent>> Fighters;W.TownUnits.GenerateValueArray(Fighters);
        for(auto Weak:Fighters)if(auto* Walker=Weak.Get();Walker&&Walker->TownCell==Cell)Walker->Tick(.15f);
    }
    Check(Defenders>0&&C.MarchTo!=SiteId,
        FString::Printf(TEXT("Two riflemen fight the normal %d-walker street roster unaided in %.0f seconds (%d walkers left)"),
            Defenders,Steps*.15f,W.TownRemaining(Cell)));
    for(auto Weak:W.WatchSoldiers)if(auto* A=Weak.Get())A->Destroy();
    for(auto It=W.TownUnits.CreateIterator();It;++It)if(auto* Walker=It.Value().Get();Walker&&Walker->TownCell==Cell){
        Walker->Destroy();It.RemoveCurrent();
    }
    W.WatchSoldiers.Empty();W.WatchTick=0;S.Conquest=Original;S.Towns=Towns;S.AgentHealth=PriorHealth;W.AtRefuge=Safe;
    P.EnemyReacquireTime=Grace;P.SetActorLocation(Previous);P.Panel=PreviousPanel;
}
