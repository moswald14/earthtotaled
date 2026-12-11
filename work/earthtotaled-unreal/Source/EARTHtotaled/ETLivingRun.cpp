#include "ETGame.h"
#include "ETRingLine.h"
#include "ETSettlementMuster.h"
#include "Components/BoxComponent.h"
#include "ETPlayerController.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/InputSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// This route only steers, uses equipped gear and selects ordinary in-game actions.
// It never assigns a position, clock, inventory, quest flag, health or combat result.
namespace {
struct FWalk {
    FString Dir;int Stage=0,LastStop=-1,Stops=0,Minutes=12;
    double Began=0,LastLog=0,LastUse=0,LastJump=0,StageAt=0,RideAt=0,SampleAt=0,IdleSeconds=0;
    FVector Sample=FVector::ZeroVector;
    bool Fired=false,Summoned=false,Boarded=false,CityVisit=false,GateShot=false;
    int Recoveries=0,CourseStep=-1;double Course=-1.;
    void Log(const FString& S){
        FFileHelper::SaveStringToFile(FString::Printf(TEXT("%7.1f  %s\n"),FPlatformTime::Seconds()-Began,*S),*(Dir/TEXT("normal-run.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
    }
    void Next(int N,const FString& Why){Stage=N;StageAt=FPlatformTime::Seconds();IdleSeconds=0;SampleAt=StageAt;Log(Why);}
    void Photo(const TCHAR* Name){FScreenshotRequest::RequestScreenshot(Dir/(FString(Name)+TEXT(".png")),true,false);}
    void Look(AETCharacter& P,FVector At,float D){
        auto* C=Cast<AETPlayerController>(P.Controller);if(!C)return;
        const auto Aim=(At-P.Camera->GetComponentLocation()).Rotation(),View=C->GetControlRotation();
        // Feed bounded input through the normal camera accumulator, including the configured pitch inversion.
        const bool Scaled=GetDefault<UInputSettings>()->bEnableLegacyInputScales;
        const float YawScale=Scaled?C->GetDeprecatedInputYawScale():1.f,PitchScale=Scaled?C->GetDeprecatedInputPitchScale():1.f;
        if(!FMath::IsNearlyZero(YawScale))C->AddYawInput(FMath::Clamp(FMath::FindDeltaAngleDegrees(View.Yaw,Aim.Yaw),-145.*D,145.*D)/YawScale);
        if(!FMath::IsNearlyZero(PitchScale))C->AddPitchInput(FMath::Clamp(FMath::FindDeltaAngleDegrees(View.Pitch,Aim.Pitch),-110.*D,110.*D)/PitchScale);
    }
    void Walk(AETCharacter& P,FVector Goal,float D,bool Face=true){
        auto DirTo=(Goal-P.GetActorLocation()).GetSafeNormal2D();const double Now=FPlatformTime::Seconds();
        if(Face)Look(P,Goal+FVector(0,0,65),D);
        if(IdleSeconds>1.4){const double Sign=int(Now/3.)%2?1.:-1.;DirTo=(DirTo+FVector(-DirTo.Y,DirTo.X,0)*(1.15*Sign)).GetSafeNormal2D();
            if(Now-LastJump>1.6){P.JumpRelease();P.JumpPress();LastJump=Now;}}
        P.AddMovementInput(DirTo,1.f);
    }
    bool Tick(float D){
        if(!GEngine||!GEngine->GameViewport)return true;
        auto* W=GEngine->GameViewport->GetWorld();auto* PC=W?Cast<AETPlayerController>(W->GetFirstPlayerController()):nullptr;
        auto* P=PC?Cast<AETCharacter>(PC->GetPawn()):nullptr;auto* H=PC?Cast<AETHUD>(PC->GetHUD()):nullptr;
        if(!P||!H||!P->World||!P->World->State)return true;
        auto& Field=*P->World;auto& S=*Field.State;auto* L=Field.RingTrain;if(!L)return true;
        const double Now=FPlatformTime::Seconds();if(!Began){Began=StageAt=Now;Log(TEXT("Beginning fresh ordinary free-roam profile"));}
        int GateCleared=0;
        for(int I=0;I<3;++I)if(S.Consumed.Contains(FString::Printf(TEXT("watershed-watch-%d"),I)))++GateCleared;
        if(Now-LastLog>=12){
            Log(FString::Printf(TEXT("stage=%d panel=%s at=(%.0f,%.0f,%.0f) health=%.0f water=%.0f ammo=%d gate=%d/3 watch=%d clock=%.1f dock=%d stop=%d feet=%s"),Stage,*P->Panel,P->GetActorLocation().X,P->GetActorLocation().Y,P->GetActorLocation().Z,S.Health,S.Hydration,S.Ammo.IsValidIndex(S.Weapon)?S.Ammo[S.Weapon]:-1,GateCleared,S.WatershedWatch,L->Clock(),L->Phase.Docked,L->Phase.Stop,*GetNameSafe(P->GetMovementBaseObject())));LastLog=Now;
            if(P->Cycling())Log(FString::Printf(TEXT("bicycle distance=%.1f m speed=%.1f km/h stamina=%.0f"),S.CycleMetres,P->GetVelocity().Size2D()*.036,S.Exertion));
        }
        if(P->Panel==TEXT("death")||Now-Began>Minutes*60.){
            if(P->Panel==TEXT("death")&&!P->ConsoleLines.IsEmpty())Log(P->ConsoleLines.Last().Replace(TEXT("\n"),TEXT(" ")));
            if(P->Panel==TEXT("death")&&Boarded&&CityVisit&&!Recoveries&&Now-Began<Minutes*60.-10.){
                ++Recoveries;Fired=false;P->Action(TEXT("reload-save"));Next(8,TEXT("Loaded the last living save through Survivor Down"));return true;
            }
            const bool Passed=Boarded&&Stops>=2&&S.Health>0;
            Log(FString::Printf(TEXT("%s / %.1f real minutes, %d distinct arrivals, summon=%d, city visit=%d, gate Drained defeated=%d/3, Wardens credited=%d, cycling=%.0f m, recoveries=%d"),Passed?TEXT("COMPLETE PASS"):TEXT("COMPLETE PARTIAL"),(Now-Began)/60.,Stops,Summoned,CityVisit,GateCleared,S.Kills,S.CycleMetres,Recoveries));Photo(TEXT("normal-final"));FPlatformMisc::RequestExit(false);return false;
        }
        if(Now-StageAt<.5)return true;
        if(Stage==0){
            if(P->Panel==TEXT("title")){
                if(FSlateApplication::IsInitialized()){
                    auto& Slate=FSlateApplication::Get();
                    const auto Window=GEngine->GameViewport->GetWindow();
                    if(Window.IsValid()){
                        Slate.OnApplicationActivationChanged(true);
                        Slate.ProcessWindowActivatedEvent(FWindowActivateEvent(FWindowActivateEvent::EA_Activate,Window.ToSharedRef()));
                    }
                }
                Photo(TEXT("archive"));P->Action(TEXT("title-new"));Next(1,TEXT("Opened New World in archive"));
            }
            return true;
        }
        if(Stage==1){if(P->Panel==TEXT("title-new")){P->Action(TEXT("title-guide"));P->Action(TEXT("title-create"));Next(2,TEXT("Selected Explore freely and created a world"));}return true;}
        if(Stage==2){if(P->Panel.IsEmpty()&&S.ArrivalStage>0){Next(3,TEXT("Survivor has control at Shelter 09"));Photo(TEXT("shelter"));}return true;}
        if(!P->Panel.IsEmpty()){if(P->Panel!=TEXT("travel")&&P->Panel!=TEXT("arrival")&&Now-LastUse>1.5){P->Pause();LastUse=Now;}return true;}
        if(S.Hydration<58&&S.Water>0&&Now-LastUse>1.){P->Drink();LastUse=Now;}
        if(S.Health<55&&S.Meds>0&&Now-LastUse>1.){P->Heal();LastUse=Now;}
        if(Now-LastJump>.27)P->JumpRelease();
        const FVector Here=P->GetActorLocation();
        if(Now-SampleAt>.8){IdleSeconds=FVector::Dist2D(Here,Sample)<20?IdleSeconds+Now-SampleAt:0;Sample=Here;SampleAt=Now;}
        if(Stage==3){
            FVector Goal=L->StreetLift(0);const double Range=FVector::Dist2D(Goal,Here);
            AETAgent* Target=nullptr;double Best=FMath::Square(5600.);
            for(const auto& Pair:Field.LiveThreats){auto* A=Pair.Value;
                if(!IsValid(A)||A->Health<=0||!Pair.Key.StartsWith(TEXT("watershed-watch-")))continue;
                const double Dist=FVector::DistSquared2D(Here,A->GetActorLocation());
                if(Dist<Best){FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(ETWalkLook),false,P);
                    if(!W->LineTraceSingleByChannel(Hit,P->Camera->GetComponentLocation(),A->AimPoint(),ECC_Visibility,Q)||Hit.GetActor()==A){Target=A;Best=Dist;}}
            }
            if(Target&&Now-StageAt<70){
                Look(*P,Target->AimPoint(),D);
                auto Aim=(Target->AimPoint()-P->Camera->GetComponentLocation()).GetSafeNormal();
                if((Aim|P->Camera->GetForwardVector())>.993){P->FireStart();Fired=true;GateShot=true;}else P->FireStop();
                if(S.Ammo.IsValidIndex(S.Weapon)&&!S.Ammo[S.Weapon])P->Reload();
                if(Best>FMath::Square(2700.))Walk(*P,Target->GetActorLocation(),D,false);
            }else{if(Fired){P->FireStop();Fired=false;} Walk(*P,Goal,D);}
            if(Range<325&&Now-LastUse>.8){P->FireStop();Look(*P,Goal+FVector(0,0,300),D);P->Interact();LastUse=Now;
                if(FMath::Abs(P->GetActorLocation().Z-L->Platform(0).GetLocation().Z)<180&&FVector::Dist2D(P->GetActorLocation(),Goal)>450){Next(4,TEXT("Used the actual station street lift"));}}
            return true;
        }
        if(Stage==4){
            if(!L->Phase.Docked||L->Phase.Stop!=0){IdleSeconds=0;SampleAt=Now;if(Now-LastUse>1.8){P->Interact();LastUse=Now;Summoned=true;}return true;}
            const auto Frame=L->Platform(0);const auto Local=Frame.InverseTransformPosition(Here);
            const auto Goal=Frame.TransformPosition({0,0,0});
            if(L->Riding(*P)){Boarded=true;Stops=0;Next(5,TEXT("Boarded by walking and jumping; timetable now advances in real time"));Photo(TEXT("passenger"));return true;}
            if(Local.Y<500&&Local.Y>300&&P->GetCharacterMovement()->IsMovingOnGround()&&Now-LastJump>1.){P->JumpPress();LastJump=Now;}
            if(Local.Y>30)Walk(*P,Goal,D);
            return true;
        }
        if(Stage==5){
            if(!L->Riding(*P)){Log(TEXT("Passenger lost deck during journey"));Boarded=false;Next(3,TEXT("Returning to Shelter station on foot"));return true;}
            const auto Ahead=L->Deck->GetForwardVector()*L->Phase.Direction;
            const auto Side=L->Deck->GetRightVector();
            Look(*P,P->Camera->GetComponentLocation()+Ahead*8200.+Side*4600.+FVector(0,0,180),D);
            if(L->Phase.Docked&&L->Phase.Stop!=LastStop){LastStop=L->Phase.Stop;++Stops;Log(FString::Printf(TEXT("Observed scheduled arrival at %s"),ETRing::Name(LastStop)));if(Stops==3)Photo(TEXT("rail-journey"));}
            if(Stops>=9&&L->Phase.Docked&&L->Phase.Stop==1){Next(6,TEXT("First circuit complete, stepping off at Cinder Quay"));}
            return true;
        }
        if(Stage==6){
            auto F=L->Platform(1);double Y=F.InverseTransformPosition(Here).Y;
            // Walk to the edge of the moving deck before jumping across the gap to the arrival platform.
            if(Y>205&&Y<315&&L->Riding(*P)&&Now-LastJump>1.2){P->JumpPress();LastJump=Now;}
            if(!L->Riding(*P)&&P->GetCharacterMovement()->IsMovingOnGround()&&Cast<AETRegion>(P->GetCharacterMovement()->CurrentFloor.HitResult.GetActor())&&Here.Z<F.GetLocation().Z-70.){
                CityVisit=true;Photo(TEXT("quay"));Next(7,TEXT("Reached Cinder Quay on the ground beside the station"));return true;
            }
            Walk(*P,F.TransformPosition({0,830,0}),D);
            if(Y>745&&Now-LastUse>.65){P->Interact();LastUse=Now;if(FVector::Dist2D(P->GetActorLocation(),L->StreetLift(1))<450){CityVisit=true;Photo(TEXT("quay"));Next(7,TEXT("Reached Cinder Quay streets through the passenger exit"));}}
            return true;
        }
        if(Stage==7){
            const auto Town=ETNav::District(FVector2D(ETRing::CityStation(1)));
            const auto XY=ETMuster::Bell(Field,Town);
            const FVector Goal(XY,Field.SurfaceHeight(XY.X,XY.Y));
            AETAgent* Enemy=nullptr;double Best=FMath::Square(3800.);
            for(const auto& Pair:Field.TownUnits){
                auto* A=Pair.Value.Get();if(!IsValid(A)||A->Health<=0)continue;
                const double Distance=FVector::DistSquared2D(Here,A->GetActorLocation());
                if(Distance>=Best)continue;
                FHitResult Hit;FCollisionQueryParams Trace(SCENE_QUERY_STAT(StreetSight),false,P);
                if(!W->LineTraceSingleByChannel(Hit,P->Camera->GetComponentLocation(),A->AimPoint(),ECC_Visibility,Trace)||Hit.GetActor()==A){Enemy=A;Best=Distance;}
            }
            if(Enemy){
                const auto Aim=Enemy->AimPoint();Look(*P,Aim,D);
                if(((Aim-P->Camera->GetComponentLocation()).GetSafeNormal()|P->Camera->GetForwardVector())>.992){P->FireStart();Fired=true;}
                else if(Fired){P->FireStop();Fired=false;}
                if(Best<FMath::Square(900.))Walk(*P,Here+(Here-Enemy->GetActorLocation()).GetSafeNormal2D()*450,D,false);
            }else{
                if(Fired){P->FireStop();Fired=false;}
                if(FVector::Dist2D(Here,Goal)>160)Walk(*P,Goal,D);
                else if(Now-LastUse>5){P->Interact();LastUse=Now;}
            }
            if(S.Ammo.IsValidIndex(S.Weapon)&&!S.Ammo[S.Weapon])P->Reload();
            if(Now-StageAt>35.||S.Health<55.){P->FireStop();Fired=false;Next(8,TEXT("Leaving the waterfront to look for a bicycle"));}
            return true;
        }
        if(Stage==8){
            if(P->Cycling()){Next(9,TEXT("Mounted a field bicycle through its interaction prompt"));Photo(TEXT("field-bicycle"));return true;}
            AETItem* Nearest=nullptr;double Best=FMath::Square(26000.);
            for(TActorIterator<AETItem> It(W);It;++It)if(It->Kind==TEXT("bicycle")){
                const double Range=FVector::DistSquared2D(Here,It->GetActorLocation());
                if(Range<Best){Best=Range;Nearest=*It;}
            }
            if(Nearest){
                const FVector Bike=Nearest->GetActorLocation();
                if(Best>FMath::Square(150.))Walk(*P,Bike,D);
                else {Look(*P,Bike+FVector(0,0,38),D);if(P->Focus==Nearest&&Now-LastUse>.5){P->Interact();LastUse=Now;}}
            }else Walk(*P,L->StreetLift(0),D);
            return true;
        }
        if(Stage==9&&P->Cycling()){
            const auto& Plan=Field.Watershed;
            if(Course<0){double Best=DBL_MAX;for(int Step=0;Step<=86;++Step){
                const double Along=Step*2000.;const auto Range=FVector2D::DistSquared(Plan.Road(Along),FVector2D(Here));
                if(Range<Best){Course=Along;Best=Range;}
            }}
            auto XY=Plan.Road(Course);
            if(FVector2D::Distance(FVector2D(Here),XY)<900.){
                if(Course<=600.)CourseStep=1;else if(Course>=172500.)CourseStep=-1;
                Course=FMath::Clamp(Course+1200.*CourseStep,0.,173400.);XY=Plan.Road(Course);
            }
            const FVector Goal(XY,Field.SurfaceHeight(XY.X,XY.Y)+130.);
            const auto Direction=(Goal-Here).GetSafeNormal2D();Look(*P,Here+Direction*3500.+FVector(0,0,150),D);
            double DesiredHeading=Direction.Rotation().Yaw;
            if(IdleSeconds>2.)DesiredHeading+=FMath::Fmod(IdleSeconds,12.)<8.?68.:-90.;
            const double Turn=FMath::FindDeltaAngleDegrees(double(S.CycleHeading),DesiredHeading);
            // Deliver stick input before the next input pass. The idle keyboard bindings run each frame.
            auto* VP=W->GetGameViewport();
            const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
            auto Axis=[&](FKey Key,float Amount){VP->InputAxis(FInputKeyEventArgs(VP->Viewport,Device,Key,Amount,D,1,FPlatformTime::Cycles64()));};
            Axis(EKeys::Gamepad_LeftX,FMath::Clamp(Turn/23.,-1.,1.));
            Axis(EKeys::Gamepad_LeftY,FMath::Abs(Turn)>65.?.38f:1.f);
            if(S.Exertion>35&&FMath::Abs(Turn)<20.)P->SprintStart();else P->SprintStop();
            if(IdleSeconds>2.&&Now-LastJump>2.){P->JumpPress();LastJump=Now;}
        }
        return true;
    }
};
}
void ETStartLivingRun()
{
    static bool Launched=false;FString Root;const TCHAR* Args=FCommandLine::Get();
    if(Launched||!FParse::Param(Args,TEXT("ETLivingRun"))||!FParse::Value(Args,TEXT("-UserDir="),Root))return;
    FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),Expected=FPaths::ConvertRelativePathToFull(Root)/TEXT("Saved");
    FPaths::NormalizeDirectoryName(Dir);FPaths::NormalizeDirectoryName(Expected);
    if(!FPaths::IsSamePath(Dir,Expected)||!FPaths::FileExists(Dir/TEXT("normal-run.fixture")))return;
    auto Route=MakeShared<FWalk>();Route->Dir=Dir;FParse::Value(Args,TEXT("ETLivingMinutes="),Route->Minutes);Route->Minutes=FMath::Clamp(Route->Minutes,8,65);
    Launched=true;FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Route](float D){return Route->Tick(D);}));
}
