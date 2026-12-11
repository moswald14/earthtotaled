#include "ETGame.h"
#include "ETGeology.h"
#include "ETRingLine.h"
#include "ETTitleMath.h"
#include "ETLandfall.h"
#include "ETTownPlacement.h"
#include "Engine/DamageEvents.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

void ETInfestedChecks(AETWorld& W,AETCharacter& P)
{
    static bool Done=false;if(Done||!W.RingTrain||W.RailLines.Num()<4||!P.Controller)return;Done=true;
    TArray<FString> Report;bool Good=true;
    auto Check=[&](bool Pass,const FString& Detail){Report.Add((Pass?TEXT("PASS "):TEXT("FAIL "))+Detail);Good&=Pass;};
    auto& S=*W.State;auto& Line=*W.RingTrain;const auto Base=Line.Platform(0);
    Check(S.InfestedEdition==1&&!S.OwnsBorer&&!S.OwnsJet,TEXT("Fresh survivor has neither powered tool"));
    auto* Legacy=NewObject<UETSave>();Check(Legacy->InfestedEdition==0&&Legacy->OwnsBorer&&Legacy->OwnsJet,TEXT("Missing legacy fields preserve existing equipment and world layout"));
    const auto Seed=S.Seed;
    int Regions=0;
    for(int Lat=-60;Lat<=60;Lat+=20)for(int Lon=-140;Lon<=140;Lon+=20)Regions|=1<<ETTitle::Threat({double(Lat),double(Lon)});
    Check(Regions==7,TEXT("Archive and enemy creation share three geographic threat classes"));
    const FIntPoint Far(12,11);auto New=ETNav::TownOrigin(Far);ETNav::SetSettlementEdition(Seed,0);auto Old=ETNav::TownOrigin(Far);
    ETNav::SetSettlementEdition(Seed,1);
    Check(New.Equals(ETNav::TownOrigin(Far),.01)&&!New.Equals(Old,1000)&&ETNav::TownOrigin({0,0}).IsNearlyZero(),TEXT("New town follows the seeded wash; old geography and the shelter anchor stay fixed"));
    int TownSizes=0;for(int Y=7;Y<16;++Y)for(int X=10;X<20;++X)TownSizes|=1<<ETNav::TownSize({X,Y});
    Check(TownSizes==15,TEXT("Regional plan includes empty valleys, hamlets, towns and full urban districts"));
    P.Panel.Empty();P.InTitleContext=false;UGameplayStatics::SetGamePaused(&W,false);P.SetMouseMode(false);
    P.ToggleBorer();Check(!P.Borer,TEXT("Fresh survivor cannot equip the Borer by hotkey"));
    S.Scrap=18;P.OpenPanel(TEXT("bench"),TEXT("Workbench"),TEXT(""));P.Action(TEXT("fit-borer"));P.Action(TEXT("fit-jet"));P.ClosePanel();
    Check(S.OwnsBorer&&S.OwnsJet&&S.Scrap==0,TEXT("Ordinary workbench transactions earn both tools and debit the quoted scrap"));
    auto& Clock=Line.Clock();S.WatershedWatch=1;Clock=0;Line.PositionCar(0);Line.Tick(.5f);
    Check(FMath::IsNearlyEqual(Clock,.5,.01)&&Line.Phase.Seconds<12,TEXT("Unrepaired local breaker cannot freeze the through line"));
    P.SetActorLocation(Base.TransformPosition({0,615,0})+FVector(0,0,94));Clock=ETRing::DockTime(0,3);Line.PositionCar(Clock);
    Line.UseStation(P);Check(Line.Phase.Stop==0&&Line.Phase.Seconds<=7.01&&!Line.Phase.Docked,TEXT("Remote summons confirms and schedules a seven-second approach"));
    Line.Tick(7.1f);Check(Line.Phase.Docked&&Line.Phase.Stop==0,TEXT("Summoned train reaches the station"));
    const double Angle=ETRing::DockParam(0,0)+ETRing::StepSize(0)*8.;
    const auto RailPoint=Line.RoutePoint(Angle);FHitResult Hit;
    Check(W.GetWorld()->LineTraceSingleByChannel(Hit,RailPoint+FVector(0,0,25),RailPoint-FVector(0,0,205),ECC_Visibility)&&Hit.GetActor()==&Line,TEXT("Actual guideway collision supports pedestrians between stations"));
    FRandomStream Random(4567);auto* Target=W.GetWorld()->SpawnActor<AETAgent>(P.GetActorLocation()+FVector(850,0,0),FRotator::ZeroRotator);
    if(Target){
        Target->Configure(&W,TEXT("cert/warden"),TEXT("robot"));int Drops=0;TSet<int> Frames;
        for(int I=0;I<5000;++I)if(int Drop=W.FindDroppedGun(Random,*Target)){++Drops;Frames.Add(ETLandfall::FRoll(Drop).Frame);}
        Check(Drops>570&&Drops<830&&Frames.Num()==10,FString::Printf(TEXT("Seeded Supertech rolls dropped %d of 5000 with %d distinct frames"),Drops,Frames.Num()));
        Target->Destroy();
    }else Check(false,TEXT("Spawned test Warden"));
    S.Weapon=9;P.Aiming=true;P.Borer=false;P.ScopeStep=0;P.CycleWeapon(1);P.CycleWeapon(1);
    Check(P.Scoped()&&P.ScopeStep==2&&S.Weapon==9,TEXT("Scoped wheel input changes rifle magnification without selecting another weapon"));P.Aiming=false;
    for(const auto Name:{TEXT("RailHorn"),TEXT("CrossingBell"),TEXT("ShieldPing"),TEXT("SuitImpact"),TEXT("AlertWorker"),TEXT("AlertStag"),TEXT("AlertHare")}){
        auto* Clip=W.Sounds.FindRef(Name);Check(Clip&&Clip->GetDuration()>.1f,FString(TEXT("Cooked one-shot loads: "))+Name);
    }
    W.SpatialSound(TEXT("RailHorn"),P.GetActorLocation()+FVector(4200,0,0),.3f,1.f,20000);
    auto* Att=W.SpatialRanges.FindRef(20000);
    Check(Att&&Att->Attenuation.bSpatialize&&Att->Attenuation.bEnableOcclusion&&Att->Attenuation.FalloffDistance==20000,TEXT("Warning uses directional attenuation and environmental occlusion"));
    if(Att){const auto& Model=Att->Attenuation;
        const float Near=Model.Evaluate(FTransform::Identity,{180,0,0}),Mid=Model.Evaluate(FTransform::Identity,{5000,0,0}),FarGain=Model.Evaluate(FTransform::Identity,{17000,0,0});
        Check(Near>Mid&&Mid>FarGain&&FarGain<.35f,FString::Printf(TEXT("Engine attenuation gains at 1.8m / 50m / 170m: %.3f / %.3f / %.3f"),Near,Mid,FarGain));
    }
    const FIntPoint Town(1,0);W.RingTownBell(Town);Check(S.Towns.FindRef(Town).BellUntil>S.Elapsed&&W.TownRemaining(Town)>0,TEXT("City bell lures the surviving local roster"));
    for(int I=0;I<3;++I){
        auto At=W.Watershed.Pocket(I);At.Z+=W.SurfaceHeight(At.X,At.Y);
        int Amount=W.Geology->BottleAquifer(At,300);
        Check(Amount==3+I&&W.Geology->BottleAquifer(At,300)==0,FString::Printf(TEXT("Aquifer %d bottles %d once"),I,Amount));
    }
    const auto BaselinePocket=W.Watershed.Pocket(1);
    const bool OldLocation=S.HasArchiveLocation;const auto OldLat=S.ArchiveLatitude,OldLon=S.ArchiveLongitude;
    float HealthByRegion[3]={};int Seen=0;bool NoWaterTax=true;
    for(int Lat=-60;Lat<=60&&Seen!=7;Lat+=20)for(int Lon=-140;Lon<=140&&Seen!=7;Lon+=20){
        S.HasArchiveLocation=true;S.ArchiveLatitude=Lat;S.ArchiveLongitude=Lon;
        const int Threat=S.RegionThreat();if(Seen&(1<<Threat))continue;
        if(auto* A=W.GetWorld()->SpawnActor<AETAgent>(P.GetActorLocation()+FVector(800,450,25),FRotator::ZeroRotator)){
            A->Configure(&W,TEXT("survey/warden"),TEXT("robot"));HealthByRegion[Threat]=A->FullHealth;A->Destroy();Seen|=1<<Threat;
        }
        NoWaterTax&=BaselinePocket.Equals(W.Watershed.Pocket(1),.01);
    }
    S.HasArchiveLocation=OldLocation;S.ArchiveLatitude=OldLat;S.ArchiveLongitude=OldLon;
    Check(Seen==7&&HealthByRegion[2]>HealthByRegion[1]&&HealthByRegion[1]>HealthByRegion[0]&&NoWaterTax,
        FString::Printf(TEXT("Same seed and aquifer, three regional Warden health values: %.0f / %.0f / %.0f"),HealthByRegion[0],HealthByRegion[1],HealthByRegion[2]));
    if(auto* Deer=W.GetWorld()->SpawnActor<AETAgent>(P.GetActorLocation()+FVector(860,350,0),FRotator::ZeroRotator)){
        Deer->Configure(&W,TEXT("survey/wild-deer"),TEXT("deer"));const float Shot=W.Weapons[ETLandfall::Pistol].Damage;
        Deer->TakeDamage(Shot,FDamageEvent(),P.Controller,&P);const bool Survived=Deer->Health>0;
        Deer->TakeDamage(Shot,FDamageEvent(),P.Controller,&P);
        Check(Survived&&Deer->Health<=0,TEXT("Healthy wild deer survives one starter-pistol body hit and falls on the second"));
    }else Check(false,TEXT("Spawned wild deer for damage check"));
    // Compare animals on the same clear boarding platform through their ordinary AI and damage callbacks.
    const bool WasInvincible=P.TestInvincible;P.TestInvincible=false;P.EnemyReacquireTime=0;
    const FVector ContactPoint=P.GetActorLocation()+Base.GetRotation().GetForwardVector()*112.-FVector(0,0,77);
    for(const TCHAR* Species:{TEXT("infected-deer"),TEXT("infected-rabbit"),TEXT("rabbit")}){
        const bool Infected=FCString::Strncmp(Species,TEXT("infected-"),9)==0;
        auto* Animal=W.GetWorld()->SpawnActor<AETAgent>(ContactPoint,FRotator::ZeroRotator);
        if(!Animal){Check(false,FString(TEXT("Spawned "))+Species);continue;}
        Animal->Configure(&W,FString(TEXT("field-contact/"))+Species,Species);
        Animal->AttackTime=0;S.Shield=80;
        for(int Frame=0;Frame<31;++Frame)Animal->Tick(.04f);
        const double Moved=FVector::Dist2D(Animal->GetActorLocation(),ContactPoint);
        Check(Infected?S.Shield<80:S.Shield==80&&Moved>60.,FString::Printf(TEXT("%s at close range: %.0f shield damage, %.1f metres travelled"),Species,80.-S.Shield,Moved*.01));
        Animal->Destroy();
    }
    P.TestInvincible=WasInvincible;
    const FIntPoint Yard(100000+int(ETWatershed::Mill),-100000);
    auto& Muster=S.Towns.FindOrAdd(Yard);Muster.InfestationSize=9;
    const int FutureBefore=W.TownPopulation(FIntPoint(4,4));
    if(auto* Defender=W.GetWorld()->SpawnActor<AETAgent>(P.GetActorLocation()+FVector(1250,240,0),FRotator::ZeroRotator)){
        Defender->TownCell=Yard;Defender->TownIndex=0;Defender->Configure(&W,TEXT("survey/mill-defender"),TEXT("walker"));
        W.WalkerFell(Defender);const int BeforeBell=W.TownRemaining(Yard);W.RingTownBell(Yard);
        Check(BeforeBell==8&&W.TownRemaining(Yard)==8,TEXT("A street kill before ringing the bell stays credited"));
        for(int I=1;I<9;++I){Defender->TownIndex=I;W.WalkerFell(Defender);}
        Defender->Destroy();W.Save();
        auto* Claimed=Cast<UETSave>(UGameplayStatics::LoadGameFromSlot(W.SaveSlot,0));
        Check(W.TownRemaining(Yard)==0&&Claimed&&Claimed->Towns.FindRef(Yard).Claimed,TEXT("Last defender reclaims the workshop; the native save remembers it"));
        Check(W.TownPopulation(FIntPoint(4,4))>=FutureBefore,TEXT("Reclaiming a district preserves or increases future resistance"));
    }else Check(false,TEXT("Spawned a county defender for progressive clearance"));
    const FString BikeId=TEXT("bike/cert");
    if(auto* B=W.Item(BikeId,TEXT("bicycle"),TEXT("Ride field bicycle"),P.GetActorLocation())){
        P.ChangeCycle(B);Check(P.Cycling(),TEXT("Bike can be mounted without key or fuel"));
        S.CycleMetres=498;P.DriveAxis=1;P.Sprinting=true;P.GetCharacterMovement()->SetMovementMode(MOVE_Walking);P.GetCharacterMovement()->Velocity=FVector(1000,0,0);
        P.TickActivity(1);Check(S.CycleMetres>=500&&S.Exertion<100,TEXT("Cycling distance earns a rank and sprint consumes stamina"));
        P.Sprinting=false;P.TickActivity(2);P.ChangeCycle(nullptr);Check(!P.Cycling()&&S.ParkedCycles.Contains(BikeId)&&S.Exertion==100,TEXT("Dismount parks the bike and stamina recovers"));
    }
    W.Save();auto* Saved=Cast<UETSave>(UGameplayStatics::LoadGameFromSlot(W.SaveSlot,0));
    Check(Saved&&Saved->CycleMetres>=500&&Saved->OwnsJet&&Saved->Consumed.Contains(TEXT("watershed-aquifer-2"))&&Saved->Towns.FindRef(Town).BellUntil>0,TEXT("Skills, earned equipment, bell and depleted water survive native serialization"));
    auto Contact=[&](double Time){
        Line.Clock()=Time;Line.PositionCar(Time);
        auto At=Line.Deck->GetComponentLocation()+Line.Deck->GetForwardVector()*1230.;At.Z-=6.;
        P.SetBase(static_cast<UPrimitiveComponent*>(nullptr));P.SetActorLocation(At,false);Line.Tick(.025f);
    };
    P.TestInvincible=false;P.Panel.Empty();S.Health=100;S.Shield=S.Armor=0;Contact(ETRing::Dwell+.22);
    Check(S.Health>0&&S.Health<100,TEXT("Slow train contact injures an unmounted survivor"));
    P.SetActorLocation(Base.GetLocation()+FVector(7500,6000,280));Line.Tick(2.f);Contact(ETRing::Dwell+4.);
    Check(S.Health==0&&P.Panel==TEXT("death"),TEXT("A cruise-speed train collision kills a pedestrian through the normal damage path"));
    Report.Add(Good?TEXT("COMPLETE PASS"):TEXT("COMPLETE FAIL"));FFileHelper::SaveStringArrayToFile(Report,*(FPaths::ProjectSavedDir()/TEXT("infested-checks.txt")));FPlatformMisc::RequestExit(false);
}

void ETInfestedTrack(AETWorld& W,AETCharacter& P)
{
    auto* Line=W.RingTrain;
    if(!Line||!P.Controller)return;
    static bool Started=false,Done=false;
    static double Began=0;
    static FVector From,Destination;
    static int Samples=0,Supported=0;
    if(Done)return;
    if(!Started){
        P.Panel.Empty();P.InTitleContext=false;UGameplayStatics::SetGamePaused(&W,false);P.SetMouseMode(false);
        const double Step=ETRing::StepSize(Line->Service),Dock=ETRing::DockParam(Line->Service,0);
        From=Line->RoutePoint(Dock+Step*7.8);Destination=Line->RoutePoint(Dock+Step*10.);
        P.SetActorLocation(From+FVector(0,0,70),false,nullptr,ETeleportType::TeleportPhysics);
        P.GetCharacterMovement()->StopMovementImmediately();P.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Began=FPlatformTime::Seconds();Started=true;return;
    }
    auto* Movement=P.GetCharacterMovement();
    const auto Here=P.GetActorLocation();const double Seconds=FPlatformTime::Seconds()-Began;
    if(Seconds>.9){
        ++Samples;if(Movement->IsMovingOnGround()&&Movement->CurrentFloor.HitResult.GetActor()==Line)++Supported;
        P.AddMovementInput((Destination-Here).GetSafeNormal2D());
    }
    const double Walked=FVector::Dist2D(From,Here);
    if(Walked>=3000.||Seconds>35.||Here.Z<From.Z-430.){
        const bool Passed=Walked>=3000.&&Samples>10&&Supported>Samples*.9;
        const FString Output=FString::Printf(TEXT("%s Walked %.1f metres across guideway segments; physical railway floor on %d/%d sampled frames.\n%s\n"),
            Passed?TEXT("PASS"):TEXT("FAIL"),Walked*.01,Supported,Samples,Passed?TEXT("COMPLETE PASS"):TEXT("COMPLETE FAIL"));
        FFileHelper::SaveStringToFile(Output,*(FPaths::ProjectSavedDir()/TEXT("track-walk.txt")));
        Done=true;FPlatformMisc::RequestExitWithStatus(false,Passed?0:2);
    }
}
