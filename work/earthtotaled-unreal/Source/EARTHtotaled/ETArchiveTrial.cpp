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
        FVector Point=FVector::ZeroVector;
        FRotator View=FRotator::ZeroRotator;
        double Longitude=0,Span=0;
        FVector2D MapOrigin=FVector2D::ZeroVector;
        int32 Ammo=0;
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
        bool Tick(float){
            if(!GEngine||!GEngine->GameViewport)return true;
            auto* World=GEngine->GameViewport->GetWorld();
            auto* PC=World?Cast<AETPlayerController>(World->GetFirstPlayerController()):nullptr;
            auto* P=PC?Cast<AETCharacter>(PC->GetPawn()):nullptr;
            auto* H=PC?Cast<AETHUD>(PC->GetHUD()):nullptr;
            if(!P||!H||!P->World||!P->World->State)return true;
            if(Release.IsValid()){Key(*PC,Release,false,SlateRelease);Release=FKey();return true;}
            if(Idle>0){--Idle;return true;}
            if(Row>=Steps.Num()){Log(TEXT("PASS end of script"));FPlatformMisc::RequestExit(false);return false;}
            const FString Line=Steps[Row];
            TArray<FString> Words;Line.ParseIntoArrayWS(Words);
            if(Words.Num()<2){++Row;return true;}
            const FString& Op=Words[0];const FString& Arg=Words[1];
            auto& W=*P->World;auto& S=*W.State;auto& UI=H->TitleUI;
            bool OK=true;
            if(Op==TEXT("wait")) Idle=FMath::Clamp(FCString::Atoi(*Arg),1,100);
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
                auto* VP=World->GetGameViewport();
                const auto D=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
                if(!P->Panel.IsEmpty())
                    FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(K,FModifierKeysState(),D,false,0,0,V));
                else VP->InputAxis(FInputKeyEventArgs(VP->Viewport,D,K,V,.016f,1,FPlatformTime::Cycles64()));
                // Re-submit as a held stick across real ticks, like XInput.
                const int N=FCString::Atoi(*Words[3]);
                if(N>1)Steps.Insert(FString::Printf(TEXT("axis %s %.3f %d"),*Arg,V,N-1),Row+1);
            }else if(Op==TEXT("photo")){
                FScreenshotRequest::RequestScreenshot(Directory/(FPaths::MakeValidFileName(Arg)+TEXT(".png")),false,false);Idle=3;
            }else if(Op==TEXT("remember")){
                Point=P->GetActorLocation();View=PC->GetControlRotation();Longitude=UI.Camera.Lon;
                Span=P->MapSpan;MapOrigin=P->MapCenter;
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
                else if(Arg==TEXT("car")||Arg==TEXT("plane")){
                    S.Wake.Chapter=ETWake::Flight;W.RefreshWake();
                    auto* Vehicle=Arg==TEXT("car")?W.WakeCar:W.WakePlane;
                    OK=IsValid(Vehicle);if(OK)P->EnterRide(Vehicle,true);
                }else if(Arg==TEXT("stop-vehicle")&&P->Ride()){P->Ride()->State().Flying=false;P->Ride()->State().Speed=0;}
                else if(Arg==TEXT("title"))P->Title();
                else if(Arg==TEXT("loop")&&H->TitleMusic&&H->TitleSound){H->TitleMusic->Play(FMath::Max(0.f,H->TitleSound->Duration-.4f));}
                else OK=false;
            }else if(Op==TEXT("check")){
                if(Arg==TEXT("assets"))OK=H->TitleWordmark&&H->TitleGlobe&&UI.Slots.Num()==10;
                else if(Arg==TEXT("music"))OK=H->TitleMusic&&H->TitleMusic->IsPlaying()&&Cast<USoundWave>(H->TitleSound)&&Cast<USoundWave>(H->TitleSound)->bLooping;
                else if(Arg==TEXT("mute"))OK=UI.MusicMuted&&H->TitleMusic&&H->TitleMusic->VolumeMultiplier<.03f;
                else if(Arg==TEXT("rotation"))OK=FMath::Abs(ETTitle::Wrap(UI.Camera.Lon-Longitude))>.1;
                else if(Arg==TEXT("slot")&&Words.Num()==3)OK=UI.Selected==FCString::Atoi(*Words[2]);
                else if(Arg==TEXT("framed"))OK=UI.Slots.IsValidIndex(UI.Selected-1)&&ETTitle::Distance(UI.Camera,UI.Slots[UI.Selected-1].Location)<1.;
                else if(Arg==TEXT("focus")&&Words.Num()==3)OK=H->SpokenFocus==FName(*Words[2]);
                else if(Arg==TEXT("name"))OK=S.ArchiveName==TEXT("KIT")&&S.HasArchiveLocation&&S.Seed==725;
                else if(Arg==TEXT("moved"))OK=FVector::Dist2D(P->GetActorLocation(),Point)>10.;
                else if(Arg==TEXT("looked"))OK=FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw-View.Yaw))>1.f;
                else if(Arg==TEXT("aim"))OK=P->Aiming;
                else if(Arg==TEXT("shot"))OK=P->CurrentMagazine()<Ammo;
                else if(Arg==TEXT("safe"))OK=!P->Firing&&!P->Aiming&&!P->Sprinting&&FVector::Dist2D(P->GetActorLocation(),Point)<12.;
                else if(Arg==TEXT("favorite"))OK=S.FavoriteKit.Num()>0;
                else if(Arg==TEXT("bound"))OK=PC->GameplayLayout.IsValidIndex(2)&&PC->GameplayLayout[2]==0;
                else if(Arg==TEXT("zoom"))OK=P->MapSpan<Span;
                else if(Arg==TEXT("pan"))OK=FVector2D::Distance(MapOrigin,P->MapCenter)>10.;
                else if(Arg==TEXT("pin"))OK=S.MapPins.IsValidIndex(S.TrackedPin);
                else if(Arg==TEXT("hopper")){const auto* Rig=S.Builds.Find(P->DeviceId);OK=Rig&&Rig->Iron==0&&Rig->GoldOre==0;}
                else if(Arg==TEXT("crafted"))OK=S.Inventory.FindRef(TEXT("bandage"))>50;
                else if(Arg==TEXT("unreadable"))OK=UI.Slots.IsValidIndex(8)&&UI.Slots[8].Occupied&&!UI.Slots[8].Readable;
                else if(Arg==TEXT("quiet-animation"))OK=UI.ReduceMotion&&FMath::Abs(ETTitle::Wrap(UI.Camera.Lon-Longitude))<.01;
                else if(Arg==TEXT("builder"))OK=P->Building;
                else if(Arg==TEXT("borer"))OK=P->Borer;
                else if(Arg==TEXT("square"))OK=S.SquareBorer;
                else if(Arg==TEXT("engine"))OK=P->Ride()&&P->Ride()->State().Started;
                else if(Arg==TEXT("speed"))OK=P->Ride()&&P->Ride()->State().Speed>2;
                else if(Arg==TEXT("foot"))OK=!P->Ride();
                else if(Arg==TEXT("ps2"))OK=P->FieldDisplayInstance&&P->Camera->PostProcessSettings.WeightedBlendables.Array.Num()>0;
                else if(Arg==TEXT("protected"))OK=P->IsTitleContext()&&!W.Save();
                else OK=false;
            }else OK=false;
            if(!OK){
                if(FPlatformTime::Seconds()<Deadline&&(Op==TEXT("choose")||Op==TEXT("panel")||Op==TEXT("check")))return true;
                Log(FString::Printf(TEXT("FAIL %d %s | panel=%s focus=%s selected=%d pad=%d active=%d"),Row+1,*Line,*P->Panel,*H->SpokenFocus.ToString(),UI.Selected,PC->IsUsingGamepad(),FSlateApplication::Get().IsActive()));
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
    const FString Saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    if(!FPaths::IsSamePath(Saved,FPaths::ConvertRelativePathToFull(UserDir)/TEXT("Saved")))return;
    TSharedRef<FArchiveProbe> Probe=MakeShared<FArchiveProbe>();
    Probe->Directory=Saved;
    if(!FFileHelper::LoadFileToStringArray(Probe->Steps,*(Saved/TEXT("archive.fixture"))))return;
    Started=true;Probe->Idle=8;Probe->Deadline=FPlatformTime::Seconds()+90.;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float Dt){return Probe->Tick(Dt);}),.11f);
}
