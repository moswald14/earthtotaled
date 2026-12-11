#include "ETGame.h"
#include "Misc/ScopeExit.h"
#include "ETGeology.h"
#include "ETAgentMovement.h"
#include "ETCombat.h"
#include "ETCityBattle.h"
#include "ETSettlementMuster.h"
#include "ETRoadWatch.h"
#include "ETDeath.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"

namespace {
    constexpr double GuardRadius=1200.;
    constexpr double NightGuardRadius=2200.;
    constexpr float ReturnFireTime=16.f;
    bool SeesSurvivor(AETAgent& Agent,const AETCharacter& Player) {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ETGuardSight),false,&Agent);
        Q.AddIgnoredActor(&Player);
        return !Agent.GetWorld()->LineTraceTestByChannel(Agent.AimPoint(),Player.GetActorLocation(),ECC_Visibility,Q);
    }
}

bool ETCombat::HostileInDaylight(const AETAgent& Agent) {
    return Agent.WakeEnemy()||(Agent.FrontUnit&&Agent.PlayerAggro>0);
}

AETAgent::AETAgent()
{
    PrimaryActorTick.bCanEverTick=true; Pivot=CreateDefaultSubobject<USceneComponent>(TEXT("Body")); SetRootComponent(Pivot);
}
bool AETAgent::IsMachine() const {return Kind==TEXT("robot")||Kind==TEXT("drone");}
bool AETAgent::Awake() const {return World&&(RoadParty!=INDEX_NONE||WakeEnemy()||FrontUnit||Kind==TEXT("walker")||Kind==TEXT("deer")||Kind==TEXT("rabbit")||Kind.StartsWith(TEXT("infected-"))||World->IsNight());}
void AETAgent::UpdatePresence(FVector Viewer)
{
    const double Distance=FVector::DistSquared2D(GetActorLocation(),Viewer);
    const bool Present=Awake()&&Distance<FMath::Square(World->State->ViewDistance*100.+5000.);
    if(!Present){BearWindup=0;SetDroneCharge(0);}
    const bool RespondingToCity=TownIndex!=INDEX_NONE&&World->InCity(Viewer)&&ETNav::District(FVector2D(Viewer))==TownCell;
    if(!Present||(!RespondingToCity&&Distance>=FMath::Square(14000.))) AlertHold=0;
    SetActorHiddenInGame(!Present);
    SetActorEnableCollision(Present);
    const float Interval=Distance<FMath::Square(9000.)?.04f:RespondingToCity||Distance<FMath::Square(14000.)?.14f:.85f;
    SetActorTickInterval(Interval);
    SetActorTickEnabled(Present);
}
bool AETAgent::IsBrood() const {return Kind==TEXT("runner")||Kind==TEXT("spitter")||Kind==TEXT("bulwark")||Kind==TEXT("skimmer")||Kind==TEXT("hive")||Kind==TEXT("worker");}
void AETAgent::Snapshot(FETThreat& Record) const
{
    Record.Position=GetActorLocation();
    Record.Health=Health;
    Record.AttackCooldown=FMath::Max(0.f,AttackTime);
    Record.HeadRelease=HeadRelease;
}
void AETAgent::Configure(AETWorld* InWorld,const FString& InId,const FString& InKind)
{
    World=InWorld; Id=InId; Kind=InKind; Home=GetActorLocation();
    if(World->State->Consumed.Contains(Id)) {Destroy(); return;}
    if(Kind==TEXT("robot")) Health=120;
    else if(Kind==TEXT("drone")) Health=30;
    else if(Kind==TEXT("hive")) Health=480;
    else if(Kind==TEXT("bulwark")) Health=168;
    else if(Kind==TEXT("skimmer")) Health=62;
    else if(Kind==TEXT("spitter")) Health=78;
    else if(Kind==TEXT("runner")) Health=52;
    else if(Kind==TEXT("bear")) Health=360;
    else Health=Kind==TEXT("boar")?85:60;
    const int TownSite=TownIndex>=0&&Kind==TEXT("walker")&&World->State->Conquest.Active?ETConquest::Site(TownCell):INDEX_NONE;
    if(TownSite>0)Health=ETConquest::WalkerMaxHealth(*World->State,TownSite);
    if(Kind==TEXT("deer"))Health=78;
    if(Kind==TEXT("rabbit")||Kind==TEXT("infected-rabbit"))Health=24;
    if(Kind==TEXT("infected-deer"))Health=90;
    if(Kind==TEXT("worker"))Health=38;
    if(Kind!=TEXT("deer")&&Kind!=TEXT("rabbit")&&World->State->InfestedEdition)Health*=1.f+.12f*World->State->RegionThreat();
    FullHealth=Health;
    if(const float* Saved=World->State->AgentHealth.Find(Id)) Health=*Saved;
    FString Asset=Kind==TEXT("robot")?TEXT("SM_SupertechWarden"):Kind==TEXT("deer")?TEXT("SM_Deer"):Kind==TEXT("boar")?TEXT("SM_Boar"):TEXT("SM_Wolf");
    if(Kind==TEXT("walker")) Asset=(TownIndex>=0?TownIndex%2:FCrc::StrCrc32(*Id)%2)?TEXT("SM_QuayWalker"):TEXT("SM_HollowWalker");
    if(Kind==TEXT("infected-deer"))Asset=TEXT("SM_Deer");
    if(Kind.EndsWith(TEXT("rabbit")))Asset=TEXT("SM_InfestedRabbit");
    if(Kind==TEXT("worker")){Asset=TEXT("SM_MoltRunner");SetActorScale3D(FVector(.75,.72,.65));}
    if(Kind==TEXT("bear")) Asset=TEXT("SM_WoodlandBear");
    const bool Detached=Kind==TEXT("drone")&&(Id.EndsWith(TEXT("/shard0"))||Id.EndsWith(TEXT("/shard1")));
    if(Kind==TEXT("drone")) Asset=Detached?TEXT("SM_WardenHead"):TEXT("SM_SupertechScout");
    if(Kind==TEXT("hive")) {Asset=TEXT("SM_MoltBulwark"); SetActorScale3D(FVector(2.5,2.7,2.4));}
    if(Kind==TEXT("bulwark")) Asset=TEXT("SM_MoltBulwark");
    if(Kind==TEXT("skimmer")) Asset=TEXT("SM_MoltSkimmer");
    if(Kind==TEXT("runner")) Asset=TEXT("SM_MoltRunner");
    if(Kind==TEXT("spitter")) Asset=TEXT("SM_MoltSpitter");
    auto M=NewObject<UStaticMeshComponent>(this); M->SetupAttachment(Pivot); M->RegisterComponent();
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/EARTHtotaled/Art/")+Asset+TEXT(".")+Asset)));
    World->DressMesh(M,Kind==TEXT("robot")?TEXT("Rust"):TEXT("Hide")); M->SetCollisionProfileName(TEXT("BlockAll")); Parts.Add(M);
    if(Kind.StartsWith(TEXT("infected-"))){M->SetMaterial(0,World->Material(TEXT("Moss")));M->SetMaterial(1,World->Material(TEXT("Rust")));}
    if(Kind==TEXT("bear"))AttachBearLegs();
    if(TownSite>0)ETWatch::FitWalkerArmor(*this,ETConquest::WalkerProtection(*World->State,TownSite));
    FitMotion();
    if(Detached)FitHeadFans();
    if(Kind==TEXT("drone")){
        ChargeLamp=NewObject<UStaticMeshComponent>(this);ChargeLamp->SetupAttachment(Pivot);
        ChargeLamp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        ChargeLamp->SetRelativeLocation(FVector(29,0,12));ChargeLamp->SetMaterial(0,World->Material(TEXT("CircuitLight")));
        ChargeLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);ChargeLamp->RegisterComponent();SetDroneCharge(0);
    }
    SetActorTickInterval(.04f);
    UpdatePresence(UGameplayStatics::GetPlayerPawn(this,0)?UGameplayStatics::GetPlayerPawn(this,0)->GetActorLocation():World->State->Position);
}
void AETAgent::Fly(float D,AETCharacter* Player,AETAgent* Enemy)
{
    const bool Wing=Kind==TEXT("skimmer");
    const bool Siege=World->RaidMember(Id);
    const auto* Relay=Siege?World->State->Builds.Find(World->State->RaidCore):nullptr;
    const FVector Here=GetActorLocation(),Target=Relay?Relay->Anchor+FVector(0,0,100):Enemy?Enemy->AimPoint():Player->GetActorLocation()+FVector(0,0,35);
    const FVector To=Target-Here;
    const bool InRange=To.SizeSquared()<=FMath::Square(8500.);
    const bool CanEngage=Relay||Enemy||Player->EnemyReacquireTime<=0;
    UpdateAlert(InRange&&CanEngage,!Relay&&!Enemy,D);
    if(!InRange){SetDroneCharge(0);ETAgentMovement::Patrol(*this,D);return;}
    const FVector Radial=To.GetSafeNormal2D();
    const double Hand=Id.EndsWith(TEXT("1"))?-1.:1.;
    const FVector Orbit(-Radial.Y*Hand,Radial.X*Hand,0);
    const FVector Goal=Target-Radial*690+Orbit*(210+90*FMath::Sin(Phase))+FVector(0,0,95+65*FMath::Sin(Phase*2));
    FVector FlightGoal=Goal;
    if(Wing&&Here.Z>=World->SurfaceHeight(Here.X,Here.Y)-50) {
        const auto Next=Here+(Goal-Here).GetClampedToMaxSize(610.*D);const double Soil=World->SurfaceHeight(Next.X,Next.Y);
        if(World->Geology->SurfaceOpening(Next.X,Next.Y)<45) FlightGoal.Z=FMath::Max(FlightGoal.Z,Soil+100);
    }
    ETAgentMovement::FlyTo(*this,FlightGoal,Siege&&World->State->RaidStage==1?65:Wing?610:485,D);
    ETAgentMovement::Face(*this,To,D);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ETDrone),false,this);
    FHitResult H;
    if(!CanEngage||(Siege&&World->State->RaidStage==1)||AttackTime>0||To.SizeSquared()>FMath::Square(2700.)){SetDroneCharge(0);return;}
    const bool Blocked=GetWorld()->LineTraceSingleByChannel(H,Here,Target,ECC_Visibility,Q);
    if(Blocked&&H.GetActor()!=(Enemy?static_cast<AActor*>(Enemy):Player)&&!Cast<AETConstruction>(H.GetActor())){SetDroneCharge(0);return;}
    if(!Wing){
        if(DroneWindup<=0){
            SetDroneCharge(.7f);
            World->SpatialSound(TEXT("ShardChirp"),Here,.34f,1.55f);
            return;
        }
        SetDroneCharge(FMath::Max(0.f,DroneWindup-D));
        if(DroneWindup>0)return;
    }
    if(FrontUnit&&!Relay&&!Enemy&&PlayerAggro>0)PlayerAggro=FMath::Max(PlayerAggro,4.f);
    if(auto* Bolt=GetWorld()->SpawnActor<AETEnemyBolt>(Here,To.Rotation())) Bolt->Launch(this,Target,Wing);
    AttackPose=.34f;
    AttackTime=1.55f; World->SpatialSound(TEXT("ShardChirp"),Here,.36f,1.25f);
}
void AETAgent::Tick(float D)
{
    Super::Tick(D); if(!Awake()||Health<=0) return;
    auto Player=Cast<AETCharacter>(UGameplayStatics::GetPlayerCharacter(this,0)); if(!Player)return;
    if(RoadParty!=INDEX_NONE){ETRoadWatch::Fight(*this,*Player,D);return;}
    const bool Watching=Player->Panel==TEXT("rail-watch");
    if(Watching){
        if(TownIndex<0||!ETWatch::ObservesBattle(*World,ETConquest::Site(TownCell),*Player))return;
    }else if(!Player->Panel.IsEmpty())return;
    if(LiftHead(D))return;
    const FVector PoseFrom=GetActorLocation();bool HoldingStrike=false;
    ON_SCOPE_EXIT {if(!HoldingStrike)GroundWindup=0;PoseMotion(D,PoseFrom);};
    TickImpact(D);
    Phase+=D; AttackTime-=D;
    if(TickWakeDeer(D,*Player))return;
    if(Kind==TEXT("hive")) {
        const bool Calling=!WakeTruce()&&!World->AtRefuge&&FVector::DistSquared(Player->GetActorLocation(),GetActorLocation())<FMath::Square(4100.);
        UpdateAlert(Calling,true,D);
        if(AttackTime<=0&&Calling) {
            AttackTime=14;
            AttackPose=.34f;
            for(int32 I=0;I<3;++I) {
                const FString Guard=Id+FString::Printf(TEXT("/guard%d"),I);
                if(World->State->Threats.Contains(Guard)) continue;
                FVector Spot=GetActorLocation()+FRotator(0,I*120,0).Vector()*240;
                FHitResult Floor;
                FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(ETHiveFloor),false,this);
                if(!GetWorld()->LineTraceSingleByChannel(Floor,Spot+FVector(0,0,90),Spot-FVector(0,0,300),ECC_Visibility,GroundQuery)||
                    Floor.ImpactNormal.Z<.62||Cast<AETAgent>(Floor.GetActor())||Cast<APawn>(Floor.GetActor()))continue;
                const bool Flier=I==2&&World->ThreatTier()>=2;
                Spot.Z=Floor.ImpactPoint.Z+(Flier?120:9);
                World->AddThreat(Guard,Flier?TEXT("skimmer"):TEXT("runner"),Spot); break;
            }
        }
        return;
    }
    const bool Siege=World->RaidMember(Id);
    AETCitySoldier* Intercept=ETWatch::BlockingSoldier(*this,*Player);
    if(Watching&&!Intercept)return;
    const bool CityAlarm=Intercept||ETWatch::HuntsTownPlayer(*this,*Player);
    PlayerAggro=FMath::Max(0.f,PlayerAggro-D);
    if(!Siege&&!CityAlarm&&FVector::DistSquared2D(Player->GetActorLocation(),GetActorLocation())>FMath::Square(14000.)){
        AlertHold=0;ETAgentMovement::Patrol(*this,D);return;
    }
    const bool Truce=WakeTruce(),Ready=Player->EnemyReacquireTime<=0;
    const double PlayerD2=FVector::DistSquared(GetActorLocation(),Player->GetActorLocation());
    const bool Night=World->IsNight();
    if(FrontUnit&&Ready&&!Truce&&!World->AtRefuge&&PlayerD2<FMath::Square(Night?NightGuardRadius:GuardRadius)&&SeesSurvivor(*this,*Player)){
        if(PlayerAggro<=0)AttackTime=FMath::Max(AttackTime,.55f);
        PlayerAggro=FMath::Max(PlayerAggro,4.f);
    }
    const bool GateWalker=World->State->WatershedWatch==1&&Id.StartsWith(TEXT("watershed-watch-"));
    const bool Hostile=GateWalker||Intercept||Kind.StartsWith(TEXT("infected-"))||(!Truce&&!World->AtRefuge&&(Night||Kind==TEXT("walker")||ETCombat::HostileInDaylight(*this)));
    const bool FocusPlayer=Hostile&&Ready&&(PlayerAggro>0||PlayerD2<FMath::Square(600.));
    AETAgent* Enemy=Siege||Kind==TEXT("walker")||FocusPlayer?nullptr:FindRival(D);
    if(Enemy&&Hostile&&Ready&&PlayerD2<FMath::Square(3800.)&&PlayerD2<FVector::DistSquared(GetActorLocation(),Enemy->GetActorLocation())*.64&&SeesSurvivor(*this,*Player))
        Enemy=nullptr;
    if(!Enemy&&(Truce||(!Siege&&Kind!=TEXT("deer")&&Kind!=TEXT("rabbit")&&!Hostile))) {
        BearWindup=0;AlertHold=0;ETAgentMovement::Patrol(*this,D);return;
    }
    if(Kind==TEXT("drone")||Kind==TEXT("skimmer")) {Fly(D,Player,Enemy); return;}
    AActor* Target=Enemy?static_cast<AActor*>(Enemy):Player;
    if(Intercept) Target=Intercept;
    if(Siege) {
        auto* Relay=World->LiveBuilds.FindRef(World->State->RaidCore).Get();
        if(!Relay) {UpdateAlert(false,false,D);return;}
        if(World->State->RaidStage==1||FVector::DistSquared(Player->GetActorLocation(),GetActorLocation())>FMath::Square(470.)) Target=Relay;
    }
    FVector P=GetActorLocation(), To=Target->GetActorLocation()-P; To.Z=0; float Distance=To.Size();
    const bool Staging=Siege&&World->State->RaidStage==1;
    if((Staging&&Distance<1750)||(!CityAlarm&&Distance>14000)) {UpdateAlert(false,false,D);return;}
    FCollisionQueryParams Params; Params.AddIgnoredActor(this); FHitResult Sight;
    const bool Robot=Kind==TEXT("robot"), Flee=Kind==TEXT("deer")||Kind==TEXT("rabbit"), Brood=IsBrood(), Spitter=Kind==TEXT("spitter");
    const FVector Eye=P+FVector(0,0,Robot?120:65);
    const FVector Aim=Enemy?Enemy->AimPoint():Target->GetActorLocation()+FVector(0,0,Intercept?90:0);
    bool Clear=!GetWorld()->LineTraceSingleByChannel(Sight,Eye,Aim,ECC_Visibility,Params)||Sight.GetActor()==Target;
    auto* Cover=Cast<AETConstruction>(Sight.GetActor());
    const bool Bear=Kind==TEXT("bear");
    const bool Responding=FrontUnit&&Target==Player&&PlayerAggro>0;
    if(Responding&&Clear&&Distance<8000)PlayerAggro=FMath::Max(PlayerAggro,4.f);
    const float Engage=Responding?14000:Bear?(PlayerAggro>0?6500:2900):Kind==TEXT("walker")?9500:Robot?6000:Brood?5200:Flee?2200:1800;
    const bool Heard=!Flee&&Target==Player&&(PlayerAggro>0||Distance<1200);
    const bool StreetWalker=Kind==TEXT("walker");
    const double Noise=Player->Firing?9500.:Player->GetVelocity().Size2D()>470.?2550.:750.;
    const bool Detected=Clear||PlayerAggro>0||(Target==Player&&Distance<Noise);
    const bool Pursuing=CityAlarm||(Distance<Engage&&(StreetWalker?Detected:(Clear||Heard||Managed||Cover||Enemy)));
    if(StreetWalker&&Pursuing&&Clear&&Distance<Engage)PlayerAggro=3.5f;
    const bool CanEngage=Target!=Player||Player->EnemyReacquireTime<=0;
    UpdateAlert(!Flee&&CanEngage&&(Pursuing||(Bear&&BearWindup>0)),Target==Player,D);
    if(Bear&&BearSwipe(*Player,D,Clear))return;
    if(Flee&&Parts.Num()) {
        const bool Browsing=!Pursuing&&FMath::Fmod(Phase,15.f)<7.f;
        Parts[0]->SetRelativeRotation(FRotator(Browsing?-3.-2.*FMath::Sin(Phase*1.4):0.,0.,0.));
        if(Browsing)return;
    }
    FVector Direction;
    if(Pursuing) Direction=To.GetSafeNormal()*(Flee?-1:1);
    else Direction=(Home+FVector(FMath::Cos(Phase*.15f)*800,FMath::Sin(Phase*.15f)*800,0)-P).GetSafeNormal2D();
    if(CityAlarm&&!Clear&&Distance>3300.){
        const FVector Goal=StreetWalker&&!Intercept&&!Detected?FVector(ETMuster::Bell(*World,TownCell),P.Z):Target->GetActorLocation();
        Direction=TownCell.Y==-100000?(Goal-P).GetSafeNormal2D():ETWatch::AlongStreet(TownCell,P,Goal);
    }
    if(Brood&&!Spitter&&Distance>460) Direction=(Direction+FVector(-Direction.Y,Direction.X,0)*.29*FMath::Sin(Phase+double(GetTypeHash(Id)%9))).GetSafeNormal2D();
    if(!Pursuing&&Kind==TEXT("walker")&&Id.StartsWith(TEXT("roamer/"))){
        // Shared world time keeps a horde drifting down one broad loop after a tile reload.
        const float T=World->State->Elapsed*.022f+float(GetTypeHash(Id.Left(Id.Find(TEXT("/"),ESearchCase::CaseSensitive,ESearchDir::FromEnd)))%23);
        Direction=(Home+FVector(FMath::Sin(T)*3100.,FMath::Cos(T)*1900.,0)-P).GetSafeNormal2D();
    }
    if(Kind==TEXT("infected-rabbit")&&Pursuing)Direction=(Direction+FVector(-Direction.Y,Direction.X,0)*.48*FMath::Sin(Phase*5)).GetSafeNormal2D();
    const float Speed=Kind==TEXT("infected-rabbit")?355+110*FMath::Sin(Phase*5):Kind==TEXT("infected-deer")?(Clear&&Distance<2400?635:215):Bear?(Clear&&Distance<Engage?510:132):Staging?55:Kind==TEXT("walker")?170:Kind==TEXT("bulwark")?245:Robot?215:Flee?(Pursuing?475:95):Spitter?230:Brood?395:260;
    if((Distance>(Robot?1800:Spitter?850:145)||Flee)||!Clear)
    {
        ETAgentMovement::Walk(*this,Direction,Speed,D,Target);
    }
    else if(Pursuing)ETAgentMovement::Face(*this,To,D);
    if(Bear){
        BearStride+=FVector::Dist2D(P,GetActorLocation())*.028f;
        PoseBear(BearStride,0);return;
    }
    if(Staging||(Target==Player&&Player->EnemyReacquireTime>0)) return;
    const double AttackDistance=Cover?FVector::Dist(Eye,Sight.ImpactPoint):FVector::Dist(Eye,Aim);
    if(!Flee&&(Clear||Cover)&&AttackDistance<(Robot?4300:Spitter?2700:200)&&AttackTime<=0)
    {
        HoldingStrike=true;
        if(GroundWindup<=0){
            GroundWindup=Kind==TEXT("bulwark")?.45f:Robot||Spitter?.33f:.21f;
            return;
        }
        GroundWindup=FMath::Max(0.f,GroundWindup-D);if(GroundWindup>0)return;
        AttackPose=.34f;
        AttackTime=Robot?1.8f:1.1f;
        World->SpatialSound(Robot?TEXT("Robot"):Brood?TEXT("BroodCall"):TEXT("Animal"),Eye,.7f,1.f,11500);
        // Allied Greenline suppresses hostile robots near the shelter.
        if(Robot&&World->State->Allied&&P.Size2D()<6500) {TakeDamage(55,FDamageEvent(),nullptr,Player); World->Say(TEXT("GREENLINE / SALT-7 covering your approach"));}
        else if(Spitter||Robot) {
            if(auto* Bolt=GetWorld()->SpawnActor<AETEnemyBolt>(Eye,(Aim-Eye).Rotation())) Bolt->Launch(this,Aim,Spitter);
            if(Spitter) AttackTime=2.5f;
        } else if(Intercept&&Clear) Intercept->Hit(ETConquest::WalkerDamage,To.GetSafeNormal());
        else if(Enemy&&Clear) Enemy->TakeDamage(Kind==TEXT("bulwark")?28:16,FDamageEvent(),nullptr,this);
        else if(Cover||Target!=Player) World->HitBuild(Cover?Cover:Cast<AETConstruction>(Target),Kind==TEXT("bulwark")?25:14);
        else Player->TakeDamage(Kind==TEXT("bulwark")?23:Kind==TEXT("boar")?19:Brood?10:14,FDamageEvent(),nullptr,this);
    }
}
void AETAgent::SetDroneCharge(float Seconds)
{
    if(DroneWindup==Seconds&&(!ChargeLamp||ChargeLamp->IsVisible()==(Seconds>0)))return;
    DroneWindup=Seconds;
    if(ChargeLamp){
        ChargeLamp->SetVisibility(Seconds>0);
        if(Seconds>0)ChargeLamp->SetRelativeScale3D(FVector(.15f+.23f*(1.f-Seconds/.7f)));
    }
}
float AETAgent::TakeDamage(float Amount,const FDamageEvent& Event,AController*,AActor* Causer)
{
    if(WakeHerd>=0)return 0;
    if(!Awake()||Health<=0||Amount<=0) return 0;
    auto* Attacker=Cast<AETCharacter>(Causer);
    if(Attacker&&Kind!=TEXT("deer")&&!WakeTruce()){
        const int Rank=World->State->Rank(TEXT("marksman"));
        const bool Opening=Rank>0&&Health>=FullHealth;
        if(Opening)Amount*=1.f+.15f+.05f*Rank;
        if(DroneWindup>0){
            SetDroneCharge(0);AttackTime=1.55f;
            Attacker->FieldFeedback=TEXT("Charge broken");Attacker->FieldFeedbackTime=1.4f;
        }else if(Opening&&Attacker->FieldFeedbackTime<=0){
            Attacker->FieldFeedback=TEXT("Clean Shot   opening hit");Attacker->FieldFeedbackTime=1.4f;
        }
    }
    const float Applied=FMath::Min(Health,Amount*(Kind==TEXT("bulwark")?.72f:1.f)); Health-=Applied;
    ReceiveImpact(Applied,Event,Causer);
    const auto* Bolt=Cast<AETEnemyBolt>(Causer);
    const auto* Fighter=Cast<AETAgent>(Causer);
    if((Fighter&&Opposes(Fighter))||Bolt) {
        if(Bolt?Bolt->BugBolt:Fighter->IsBrood()) ++World->BugHits; else ++World->SupertechHits;
    }
    const bool Credited=Cast<AETCharacter>(Causer)||Cast<AETConstruction>(Causer);
    if(auto* InstigatorPawn=Cast<AETCharacter>(Causer)) {
        InstigatorPawn->RememberEnemy(this);
        if(!WakeTruce()&&!World->AtRefuge)PlayerAggro=FrontUnit?ReturnFireTime:3.5f;
        World->State->ShieldDelay=10.f;
    }
    if(RoadParty!=INDEX_NONE){
        auto& Road=ETRoadWatch::Contact(World->State->Conquest,RoadParty!=0);
        if(Health>0)Road.Health=Health;
        else{
            if(Road.Called)if(auto* Nearby=Cast<AETCharacter>(UGameplayStatics::GetPlayerPawn(this,0));Nearby&&
                FVector::DistSquared2D(Nearby->GetActorLocation(),GetActorLocation())<FMath::Square(25000.)){
                World->Say(TEXT("Watch / road clear"));
                if(!World->HasSubtitle()&&World->SpeechQueue.IsEmpty()&&!World->PreparingWords)World->Speak(TEXT("wakewatchclear"));
                else World->SpeechQueue.Emplace(FString(),TEXT("wakewatchclear"));
            }
            Road={};World->RoadPatrols[RoadParty].Reset();
        }
    }else if(Managed) {if(auto* R=World->State->Threats.Find(Id)) R->Health=Health;}
    else if(!FrontUnit) World->State->AgentHealth.Add(Id,Health);
    if(Health<=0)
    {
        auto P=Cast<AETCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
        if(FrontUnit) {
            World->FrontUnits.Remove(Id); World->State->FrontLosses.Add(Id,World->State->Elapsed+32.f+GetTypeHash(Id)%19);
        } else if(Managed) {World->State->Threats.Remove(Id); World->LiveThreats.Remove(Id);}
        else if(RoadParty==INDEX_NONE){if(TownIndex==INDEX_NONE) World->State->Consumed.Add(Id); World->State->AgentHealth.Remove(Id);}
        if(TownIndex!=INDEX_NONE) World->WalkerFell(this);
        const bool Robot=Kind==TEXT("robot"),Hive=Kind==TEXT("hive");
        if(Credited&&P) {
            if(Robot) ++World->State->Kills;
            if(Kind!=TEXT("deer")&&!WakeTruce())P->FieldExperience(Hive?95:Kind==TEXT("bear")?65:Robot?35:Kind==TEXT("drone")?8:20,false);
            else P->AddXP(Hive?95:Kind==TEXT("bear")?65:Robot?35:Kind==TEXT("drone")?8:20);
        }
        if(P) P->RecordHostileKill(*this,Credited);
        ETDeath::Fall(*this,Kind,FlinchVelocity);
        if(Robot) World->SplitRobot(this);
        World->SpillLoot(this,Credited);
        if(Hive) {World->State->Consumed.Add(Id); World->State->RaidWait+=90; World->Say(TEXT("Bug nest cleared / ore spilled from the chamber"));}
        if(Credited||TownIndex!=INDEX_NONE) World->Save(); Destroy();
    }
    return Applied;
}
