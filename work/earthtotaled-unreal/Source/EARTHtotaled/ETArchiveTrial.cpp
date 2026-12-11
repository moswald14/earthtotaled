#include "ETGame.h"
#include "ETPlayerController.h"
#include "ETWakeVehicle.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Input/Events.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

// Only a disposable profile with an explicit script can run this probe.
// Gamepad buttons go through the engine viewport or Slate, including release frames.
namespace
{
    struct FArchiveProbe
    {
        TArray<FString> Steps,Report;
        FString Directory;
        int32 Row=0,Idle=0;
        double Deadline=0;
        FKey Release;
        bool SlateRelease=false;
        TMap<FKey,float> HeldAxes;
        float StepTime=0;
        FVector Point=FVector::ZeroVector;
        FRotator View=FRotator::ZeroRotator;
        double Longitude=0,Span=0,GlobeZoom=1;
        FVector2D MapOrigin=FVector2D::ZeroVector;
        int32 Ammo=0,Volume=0,BuildCount=0,GoldOre=0;
        void Log(const FString& Message){
            Report.Add(Message);
            FFileHelper::SaveStringArrayToFile(Report,*(Directory/TEXT("archive-results.txt")));
        }
        void Key(AETPlayerController& PC,FKey Which,bool Down,bool Slate){
            auto* Viewport=PC.GetWorld()->GetGameViewport();
            const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
            if(Slate){
                const FKeyEvent Event(Which,FModifierKeysState(),Device,false,0,0);
                if(Down)FSlateApplication::Get().ProcessKeyDownEvent(Event);
                else FSlateApplication::Get().ProcessKeyUpEvent(Event);
            }else Viewport->InputKey(FInputKeyEventArgs::CreateSimulated(Which,Down?IE_Pressed:IE_Released,Down?1.f:0.f,1,Device,false,Viewport->Viewport));
        }
        void Axis(AETPlayerController& PC,const FKey& Key,float Value,float Dt){
            const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
            auto* Character=Cast<AETCharacter>(PC.GetPawn());
            if(Character&&!Character->Panel.IsEmpty()){
                FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(Key,FModifierKeysState(),Device,false,0,0,Value));
            }else{
                auto* VP=PC.GetWorld()->GetGameViewport();
                VP->InputAxis(FInputKeyEventArgs(VP->Viewport,Device,Key,Value,Dt,1,FPlatformTime::Cycles64()));
            }
        }
        bool Tick(float Dt){
            if(!GEngine||!GEngine->GameViewport)return true;
            auto* World=GEngine->GameViewport->GetWorld();
            auto* PC=World?Cast<AETPlayerController>(World->GetFirstPlayerController()):nullptr;
            auto* P=PC?Cast<AETCharacter>(PC->GetPawn()):nullptr;
            auto* H=PC?Cast<AETHUD>(PC->GetHUD()):nullptr;
            if(!P||!H||!P->World||!P->World->State)return true;
            for(const auto& Entry:HeldAxes)Axis(*PC,Entry.Key,Entry.Value,Dt);
            StepTime+=Dt;
            if(StepTime<.11f)return true;
            StepTime=0;
            if(Release.IsValid()){Key(*PC,Release,false,SlateRelease);Release=FKey();return true;}
            if(Idle>0){--Idle;return true;}
            if(Row>=Steps.Num()){Log(TEXT("PASS end of script"));FPlatformMisc::RequestExit(false);return false;}
            const FString Line=Steps[Row];
            TArray<FString> Words;Line.ParseIntoArrayWS(Words);
            if(Words.Num()<2){++Row;return true;}
            const FString& Op=Words[0];const FString& Arg=Words[1];
            auto& W=*P->World;auto& S=*W.State;auto& UI=H->TitleUI;
            bool OK=true;
            if(Op==TEXT("window")){
                auto& Slate=FSlateApplication::Get();
                const auto Window=World->GetGameViewport()->GetWindow();
                OK=Window.IsValid()&&(Arg==TEXT("active")||Arg==TEXT("inactive"));
                if(OK){
                    const bool Active=Arg==TEXT("active");
                    Slate.OnApplicationActivationChanged(Active);
                    Slate.ProcessWindowActivatedEvent(FWindowActivateEvent(Active?FWindowActivateEvent::EA_Activate:FWindowActivateEvent::EA_Deactivate,Window.ToSharedRef()));
                    Idle=3;
                }
            }else if(Op==TEXT("controller")){
                auto& Devices=IPlatformInputDeviceMapper::Get();
                const auto Device=Devices.GetDefaultInputDevice();
                OK=Arg==TEXT("disconnect")||Arg==TEXT("reconnect");
                if(OK)Devices.GetOnInputDeviceConnectionChange().Broadcast(Arg==TEXT("disconnect")?EInputDeviceConnectionState::Disconnected:EInputDeviceConnectionState::Connected,PC->GetPlatformUserId(),Device);
            }else if(Op==TEXT("wait")) Idle=FMath::Clamp(FCString::Atoi(*Arg),1,100);
            else if(Op==TEXT("panel"))OK=P->Panel==(Arg==TEXT("play")?FString():Arg)&&H->SpokenPanel==P->Panel;
            else if(Op==TEXT("choose")||Op==TEXT("focus")){
                OK=H->SpokenPanel==P->Panel&&H->SpokenChoices.ContainsByPredicate([&](const auto& C){return C.Key==FName(*Arg);});
                if(OK)H->SpokenFocus=FName(*Arg);
                if(OK&&Op==TEXT("choose")){Release=EKeys::Gamepad_FaceButton_Bottom;SlateRelease=true;Key(*PC,Release,true,true);}
            }else if(Op==TEXT("tap")||Op==TEXT("slate")||Op==TEXT("down")||Op==TEXT("up")){
                const FKey K{FName(*Arg)};OK=K.IsValid();const bool UseSlate=Op==TEXT("slate");
                if(OK){Key(*PC,K,Op!=TEXT("up"),UseSlate);if(Op==TEXT("tap")||UseSlate){Release=K;SlateRelease=UseSlate;}}
            }else if(Op==TEXT("axis")&&Words.Num()==4){
                const FKey K{FName(*Arg)};OK=K.IsValid();const float V=FCString::Atof(*Words[2]);
                if(FMath::IsNearlyZero(V)){HeldAxes.Remove(K);Axis(*PC,K,0.f,Dt);}
                else HeldAxes.Add(K,V);
                const int N=FCString::Atoi(*Words[3]);
                if(N>1)Steps.Insert(FString::Printf(TEXT("axis %s %.3f %d"),*Arg,V,N-1),Row+1);
            }else if(Op==TEXT("wheel")){
                const auto PointOnGlobe=UI.GlobeOrigin+FVector2D(UI.GlobeSize*.5f);
                const FPointerEvent Wheel(0,PointOnGlobe,PointOnGlobe,TSet<FKey>(),EKeys::MouseWheelAxis,FCString::Atof(*Arg),FModifierKeysState());
                FSlateApplication::Get().ProcessMouseWheelOrGestureEvent(Wheel,nullptr);
            }else if(Op==TEXT("photo")){
                FScreenshotRequest::RequestScreenshot(Directory/(FPaths::MakeValidFileName(Arg)+TEXT(".png")),false,false);Idle=3;
            }else if(Op==TEXT("remember")){
                Point=P->GetActorLocation();View=PC->GetControlRotation();Longitude=UI.Camera.Lon;
                Span=P->MapSpan;MapOrigin=P->MapCenter;Volume=UI.Volume;GlobeZoom=UI.Zoom;
                Ammo=S.Ammo.IsValidIndex(S.Weapon)?P->CurrentMagazine():0;
            }else if(Op==TEXT("fixture")){
                if(Arg==TEXT("kit")){S.Scrap=400;S.Gold=120;S.Meds=3;for(const auto& Item:W.Supplies)S.Inventory.Add(Item.Id,50);P->TestInvincible=true;}
                else if(Arg==TEXT("bench"))P->OpenPanel(TEXT("bench"),TEXT("SHELTER WORKBENCH"),TEXT(""));
                else if(Arg==TEXT("miner")){
                    FETBuild Rig;Rig.Piece=AETConstruction::Miner;Rig.Anchor=P->GetActorLocation()+FVector(800,500,0);
                    Rig.Anchor.Z=W.SurfaceHeight(Rig.Anchor.X,Rig.Anchor.Y);Rig.Iron=7;Rig.GoldOre=2;
                    const auto Id=FGuid::NewGuid();S.Builds.Add(Id,Rig);
                    auto* Device=W.SpawnBuild(Id,Rig);OK=Device!=nullptr;if(OK)P->OpenDevice(Device);
                }
                else if(Arg==TEXT("footing")||Arg==TEXT("outcrop")){
                    auto* Movement=P->GetCharacterMovement();
                    Movement->StopMovementImmediately();Movement->DisableMovement();
                    auto Aim=[&](FVector Eye,FVector Target){
                        W.EnsureRegion({FMath::FloorToInt32(Target.X/W.RegionSize),FMath::FloorToInt32(Target.Y/W.RegionSize)});
                        P->SetActorLocation(Eye-FVector(0,0,72),false,nullptr,ETeleportType::TeleportPhysics);
                        PC->SetControlRotation((Target-Eye).Rotation());
                        FMinimalViewInfo ViewInfo;P->Camera->GetCameraView(0,ViewInfo);
                    };
                    if(Arg==TEXT("footing")){
                        S.BuildStock=6;P->BuildPiece=1;BuildCount=S.Builds.Num();OK=false;
                        for(int32 I=0;I<40&&!OK;++I){
                            FVector At(36800+(I%8)*400,6000+(I/8)*400,0);At.Z=W.SurfaceHeight(At.X,At.Y);
                            Aim(At+FVector(-490,0,290),At);P->RefreshBuild();
                            FETBuild Site;FString Reason;OK=P->BuildTarget(Site,Reason);
                        }
                    }else{
                        FVector Seam(32000,-15300,W.SurfaceHeight(32000,-15300));
                        GoldOre=S.Inventory.FindRef(TEXT("goldore"));
                        Aim(Seam+FVector(0,0,230),Seam-FVector(0,0,300));
                    }
                }
                else if(Arg==TEXT("car")||Arg==TEXT("plane")){
                    S.Wake.Chapter=ETWake::Flight;W.RefreshWake();
                    auto* Vehicle=Arg==TEXT("car")?W.WakeCar:W.WakePlane;
                    OK=IsValid(Vehicle);
                    if(OK){
                        P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                        const auto At=Vehicle->GetActorLocation()+FVector(0,-170,45);
                        P->SetActorLocation(At,false);
                        PC->SetControlRotation((Vehicle->GetActorLocation()-At).Rotation());
                        P->Focus=nullptr;P->FocusBuild.Reset();
                    }
                }else if(Arg==TEXT("title"))P->Title();
                else if(Arg==TEXT("loop")&&H->TitleMusic&&H->TitleSound){H->TitleMusic->Play(FMath::Max(0.f,H->TitleSound->Duration-.4f));}
                else OK=false;
            }else if(Op==TEXT("check")){
                if(Arg==TEXT("assets"))OK=H->TitleWordmark&&H->TitleGlobe&&UI.Slots.Num()==10;
                else if(Arg==TEXT("music"))OK=H->TitleMusic&&H->TitleMusic->IsPlaying()&&Cast<USoundWave>(H->TitleSound)&&Cast<USoundWave>(H->TitleSound)->bLooping;
                else if(Arg==TEXT("mute"))OK=UI.MusicMuted&&H->TitleMusic&&H->TitleMusic->VolumeMultiplier<.03f;
                else if(Arg==TEXT("softer"))OK=UI.Volume<Volume&&H->TitleMusic&&FMath::Abs(H->TitleMusic->VolumeMultiplier-UI.Volume*.01f)<.02f;
                else if(Arg==TEXT("rotation"))OK=FMath::Abs(ETTitle::Wrap(UI.Camera.Lon-Longitude))>.1;
                else if(Arg==TEXT("slot")&&Words.Num()==3)OK=UI.Selected==FCString::Atoi(*Words[2]);
                else if(Arg==TEXT("framed"))OK=UI.Slots.IsValidIndex(UI.Selected-1)&&ETTitle::Distance(UI.Camera,UI.Slots[UI.Selected-1].Location)<1.;
                else if(Arg==TEXT("focus")&&Words.Num()==3)OK=H->SpokenFocus==FName(*Words[2]);
                else if(Arg==TEXT("name"))OK=S.ArchiveName==TEXT("KIT")&&S.HasArchiveLocation&&S.Seed==725;
                else if(Arg==TEXT("pad-mode"))OK=PC->IsUsingGamepad();
                else if(Arg==TEXT("moved"))OK=FVector::Dist2D(P->GetActorLocation(),Point)>10.;
                else if(Arg==TEXT("looked"))OK=FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw-View.Yaw))>1.f;
                else if(Arg==TEXT("aim"))OK=P->Aiming;
                else if(Arg==TEXT("shot"))OK=P->CurrentMagazine()<Ammo;
                else if(Arg==TEXT("safe"))OK=!P->Firing&&!P->Aiming&&!P->Sprinting&&FVector::Dist2D(P->GetActorLocation(),Point)<12.;
                else if(Arg==TEXT("favorite"))OK=S.FavoriteKit.Num()>0;
                else if(Arg==TEXT("bound"))OK=PC->GameplayLayout.IsValidIndex(2)&&PC->GameplayLayout[2]==0;
                else if(Arg==TEXT("calibration"))OK=PC->GamepadLookSpeed==130&&FMath::IsNearlyEqual(PC->GamepadDeadZone,.20f)&&PC->bInvertGamepadY&&PC->bToggleGamepadAim;
                else if(Arg==TEXT("defaults"))OK=PC->GamepadLookSpeed==120&&FMath::IsNearlyEqual(PC->GamepadDeadZone,.18f)&&!PC->bInvertGamepadY&&!PC->bToggleGamepadAim&&PC->GameplayLayout.Find(0)==0;
                else if(Arg==TEXT("free"))OK=S.FreeRoam;
                else if(Arg==TEXT("guided"))OK=!S.FreeRoam;
                else if(Arg==TEXT("globe-in"))OK=UI.Zoom>GlobeZoom;
                else if(Arg==TEXT("globe-out"))OK=UI.Zoom<GlobeZoom;
                else if(Arg==TEXT("quiet-menus"))OK=ETMix::Value(ETMix::Narration)==0;
                else if(Arg==TEXT("zoom"))OK=P->MapSpan<Span;
                else if(Arg==TEXT("pan"))OK=FVector2D::Distance(MapOrigin,P->MapCenter)>10.;
                else if(Arg==TEXT("pin"))OK=S.MapPins.IsValidIndex(S.TrackedPin);
                else if(Arg==TEXT("hopper")){const auto* Rig=S.Builds.Find(P->DeviceId);OK=Rig&&Rig->Iron==0&&Rig->GoldOre==0;}
                else if(Arg==TEXT("crafted"))OK=S.Inventory.FindRef(TEXT("bandage"))>50;
                else if(Arg==TEXT("unreadable"))OK=UI.Slots.IsValidIndex(8)&&UI.Slots[8].Occupied&&!UI.Slots[8].Readable;
                else if(Arg==TEXT("quiet-animation"))OK=UI.ReduceMotion&&FMath::Abs(ETTitle::Wrap(UI.Camera.Lon-Longitude))<.01;
                else if(Arg==TEXT("builder"))OK=P->Building;
                else if(Arg==TEXT("placed"))OK=S.Builds.Num()==BuildCount+1;
                else if(Arg==TEXT("mined"))OK=S.Inventory.FindRef(TEXT("goldore"))>GoldOre;
                else if(Arg==TEXT("borer"))OK=P->Borer;
                else if(Arg==TEXT("square"))OK=S.SquareBorer;
                else if(Arg==TEXT("engine"))OK=P->Ride()&&P->Ride()->State().Started;
                else if(Arg==TEXT("boarded"))OK=P->Ride()!=nullptr;
                else if(Arg==TEXT("speed"))OK=P->Ride()&&P->Ride()->State().Speed>2;
                else if(Arg==TEXT("coasting"))OK=P->Ride()&&FMath::IsNearlyZero(P->DriveAxis)&&FMath::IsNearlyZero(P->SteerAxis);
                else if(Arg==TEXT("parked"))OK=P->Ride()&&!P->Ride()->State().Flying&&FMath::Abs(P->Ride()->State().Speed)<2;
                else if(Arg==TEXT("airborne"))OK=P->Ride()&&P->Ride()->State().Flying;
                else if(Arg==TEXT("landed"))OK=P->Ride()&&!P->Ride()->State().Flying;
                else if(Arg==TEXT("foot"))OK=!P->Ride();
                else if(Arg==TEXT("ps2"))OK=P->FieldDisplayInstance&&P->Camera->PostProcessSettings.WeightedBlendables.Array.Num()>0;
                else if(Arg==TEXT("protected"))OK=P->IsTitleContext()&&!W.Save();
                else OK=false;
            }else OK=false;
            if(!OK){
                if(FPlatformTime::Seconds()<Deadline&&(Op==TEXT("choose")||Op==TEXT("panel")||Op==TEXT("check")))return true;
                const auto* Vehicle=P->Ride();
                const FString VehicleState=Vehicle?FString::Printf(TEXT(" speed=%.1f throttle=%.2f"),Vehicle->State().Speed,P->DriveAxis):FString();
                Log(FString::Printf(TEXT("FAIL %d %s | panel=%s focus=%s selected=%d pad=%d active=%d%s | %s"),Row+1,*Line,*P->Panel,*H->SpokenFocus.ToString(),UI.Selected,PC->IsUsingGamepad(),FSlateApplication::Get().IsActive(),*VehicleState,*W.Notice));
                FPlatformMisc::RequestExit(false);return false;
            }
            if(Op!=TEXT("axis")||Words.Last()==TEXT("1"))Log(TEXT("PASS ")+Line);
            ++Row;Deadline=FPlatformTime::Seconds()+12.;return true;
        }
    };
}

void StartArchiveTrial()
{
    static bool Started=false;
    if(Started||!FParse::Param(FCommandLine::Get(),TEXT("ETArchiveTrial")))return;
    FString UserDir;
    if(!FParse::Value(FCommandLine::Get(),TEXT("-UserDir="),UserDir))return;
    FString Saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    FString Expected=FPaths::ConvertRelativePathToFull(UserDir)/TEXT("Saved");
    FPaths::NormalizeDirectoryName(Saved);
    FPaths::NormalizeDirectoryName(Expected);
    if(!FPaths::IsSamePath(Saved,Expected))return;
    TSharedRef<FArchiveProbe> Probe=MakeShared<FArchiveProbe>();
    Probe->Directory=Saved;
    if(!FFileHelper::LoadFileToStringArray(Probe->Steps,*(Saved/TEXT("archive.fixture"))))return;
    Probe->Log(TEXT("START isolated native archive trial"));
    Started=true;Probe->Idle=8;Probe->Deadline=FPlatformTime::Seconds()+90.;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float Dt){return Probe->Tick(Dt);}));
}
