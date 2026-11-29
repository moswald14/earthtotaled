#include "ETWake.h"
#include "ETGame.h"
#include "ETLandfall.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace {
    FVector SetRange(AETWorld& W,AETCharacter& P)
    {
        auto* PC=CastChecked<APlayerController>(P.GetController());
        PC->SetViewTarget(&P);W.GetWorld()->bIsCameraMoveableWhenPaused=true;
        P.Gun->SetVisibility(true);P.GetCharacterMovement()->DisableMovement();
        const FVector Base=W.WakeSpot("roadgate")+FVector(5100,-2900,0);
        W.StreamAround(Base,true);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ETOutingSightline),false,&P);
        FVector Feet=Base;
        for(int I=0;I<40;++I){
            Feet=Base+FVector((I%5-2)*530,(I/5-3)*630,0);
            Feet.Z=W.SurfaceHeight(Feet.X,Feet.Y)+94;
            const FVector Eye=Feet+FVector(0,0,72);
            bool Clear=true;
            for(double Side:{-90.,0.,210.}){
                FVector Far=Feet+FVector(980,Side,0);Far.Z=W.SurfaceHeight(Far.X,Far.Y)+94;
                if(W.GetWorld()->SweepTestByChannel(Eye,Far,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(38),Query)){Clear=false;break;}
            }
            if(Clear)break;
        }
        P.SetActorLocation(Feet,false,nullptr,ETeleportType::TeleportPhysics);
        return Feet;
    }
    void RefreshView(AETCharacter& Player,float Step)
    {
        FMinimalViewInfo View;Player.Camera->GetCameraView(Step,View);
        if(auto* PC=Cast<APlayerController>(Player.GetController());PC&&PC->PlayerCameraManager)PC->PlayerCameraManager->UpdateCamera(Step);
    }
    void CheckView(AETCharacter& P,AETAgent& A)
    {
        auto* PC=CastChecked<APlayerController>(P.GetController());APlayerCameraManager* Cam=PC->PlayerCameraManager;
        FVector2D Sight,Weapon;PC->ProjectWorldLocationToScreen(A.AimPoint(),Sight);PC->ProjectWorldLocationToScreen(P.Gun->Bounds.Origin,Weapon);
        const FString Info=FString::Printf(TEXT("Pawn %s\nEyes %s %s\nView %s %s %s\nGun %s screen %s\nWarden %s screen %s\n"),*P.GetActorLocation().ToString(),*P.Camera->GetComponentLocation().ToString(),*P.Camera->GetComponentRotation().ToString(),*GetNameSafe(PC->GetViewTarget()),*Cam->GetCameraLocation().ToString(),*Cam->GetCameraRotation().ToString(),*P.Gun->Bounds.Origin.ToString(),*Weapon.ToString(),*A.AimPoint().ToString(),*Sight.ToString());
        FFileHelper::SaveStringToFile(Info,*(FPaths::ProjectSavedDir()/TEXT("range-camera.txt")));
    }
    void FilmHandling(AETWorld& W,AETCharacter& P)
    {
        static int Frame=0;static bool Started=false,Requested=false;
        static TWeakObjectPtr<AETAgent> Guard,Runner;
        const FString File=FPaths::ProjectSavedDir()/FString::Printf(TEXT("handling-%03d.png"),Frame);
        constexpr float Step=1.f/15;
        if(!Started){
            if(P.Panel=="title"){P.Action(TEXT("roam"));return;}if(!P.Panel.IsEmpty())return;
            Started=true;auto& S=*W.State;P.Panel.Empty();P.SetMouseMode(false);UGameplayStatics::SetGamePaused(&W,false);
            S.FreeRoam=true;S.ArrivalStage=2;S.ClockOffset=ETDay::At(11)-S.Elapsed;P.TestInvincible=true;P.EnemyReacquireTime=0;
            const FVector Camera=SetRange(W,P);S.Unlocked.AddUnique(ETLandfall::Pistol);P.SelectWeapon(ETLandfall::Pistol);
            auto Place=[&](FVector Spot,const TCHAR* Kind){Spot.Z=W.SurfaceHeight(Spot.X,Spot.Y)+8;
                auto* A=W.GetWorld()->SpawnActor<AETAgent>(Spot,(Camera-Spot).Rotation());if(A){A->FrontUnit=true;A->Configure(&W,FString(TEXT("film-"))+Kind,Kind);A->SetActorTickEnabled(false);}return A;};
            Guard=Place(Camera+FVector(920,-48,0),TEXT("robot"));Runner=Place(Camera+FVector(750,250,0),TEXT("runner"));
            if(!Guard.IsValid()||!Runner.IsValid()){FPlatformMisc::RequestExitWithStatus(false,2);return;}
            P.Controller->SetControlRotation((Guard->AimPoint()-P.Camera->GetComponentLocation()).Rotation());
            W.StopDialogue();UGameplayStatics::SetGamePaused(&W,true);
        }
        if(Requested){
            if(!FPaths::FileExists(File))return;
            Requested=false;if(++Frame==58){FPlatformMisc::RequestExit(false);return;}return;
        }
        if(Frame==4)P.AimStart();
        if(Frame==17){P.AimStop();P.CurrentMagazine()=0;P.Reload();}
        if(Frame==47)P.AimStart();
        W.AtRefuge=false;
        for(auto* A:{Guard.Get(),Runner.Get()})if(A){
            A->SetActorHiddenInGame(false);A->PlayerAggro=5;A->RivalScan=5;A->Tick(Step);
        }
        P.Tick(Step);RefreshView(P,Step);if(Frame==9&&Guard.IsValid())CheckView(P,*Guard.Get());
        FScreenshotRequest::RequestScreenshot(File,false,false);Requested=true;
    }
}

// Called by the campaign test driver only in an isolated -UserDir.
void ETWake::OutingTrial(AETWorld& W,AETCharacter& P,const FString& Route)
{
    if(Route==TEXT("outing-demo")){FilmHandling(W,P);return;}
    static int Phase=0,Failures=0,InitialPoints=0;
    static double Since=0;static FString Results;static bool Done=false;
    if(Done)return;auto& S=*W.State;
    const FString Root=FPaths::ProjectSavedDir();
    auto Check=[&](bool Ok,const TCHAR* Why){if(!Ok)++Failures;Results+=(Ok?TEXT("PASS "):TEXT("FAIL "))+FString(Why)+TEXT("\n");FFileHelper::SaveStringToFile(Results,*(Root/TEXT("first-outing.txt")));};
    auto Finish=[&](){Done=true;Results+=FString::Printf(TEXT("TOTAL %d failures\n"),Failures);FFileHelper::SaveStringToFile(Results,*(Root/TEXT("first-outing.txt")));FPlatformMisc::RequestExitWithStatus(false,Failures?2:0);};
    const double Now=FPlatformTime::Seconds();
    auto Tap=[&](FKey Key){
        if(auto* Controller=Cast<APlayerController>(P.GetController())){
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1));
            Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Released,0));
        }
    };
    if(Route==TEXT("outing-handling")){
        static TWeakObjectPtr<AETAgent> Warden;static FVector Stand;
        if(Phase==0){
            if(P.Panel=="title"){P.Action(TEXT("roam"));return;}if(!P.Panel.IsEmpty())return;
            P.Panel.Empty();P.SetMouseMode(false);UGameplayStatics::SetGamePaused(&W,false);
            S.FreeRoam=true;S.ArrivalStage=2;S.ClockOffset=ETDay::At(11)-S.Elapsed;P.TestInvincible=true;
            Stand=SetRange(W,P);
            S.Unlocked.AddUnique(ETLandfall::Pistol);P.SelectWeapon(ETLandfall::Pistol);
            auto Ground=Stand+FVector(650,0,-104);Ground.Z=W.SurfaceHeight(Ground.X,Ground.Y)+8;
            auto* Unit=W.GetWorld()->SpawnActor<AETAgent>(Ground,FRotator(0,175,0));
            if(!Unit){Check(false,TEXT("Spawned an animated Warden"));Finish();return;}
            Unit->FrontUnit=true;Unit->Configure(&W,TEXT("test-motion-warden"),TEXT("robot"));Unit->SetActorTickEnabled(false);Warden=Unit;
            P.GetController()->SetControlRotation((Unit->AimPoint()-P.Camera->GetComponentLocation()).Rotation());
            Unit->PoseMotion(.1f,Ground-FVector(30,0,0));
            Check(Unit->MotionRig==1&&Unit->GaitStrength>.5&&Unit->Parts[0]->GetMaterial(0)->GetPathName().Contains(TEXT("/Motion/")),TEXT("Existing Warden uses articulated surface motion driven by distance travelled"));
            P.Pause();P.Action(TEXT("aim-controls"));P.Action(TEXT("sights-down"));P.Action(TEXT("aim-mode"));P.Action(TEXT("aim-invert"));P.ClosePanel();P.ClosePanel();
            const float Hip=P.MouseGain();P.AimStart();P.AimStop();P.Tick(.6f);
            Check(P.Aiming&&FMath::IsNearlyEqual(P.MouseGain()/Hip,.65f,.01f)&&FMath::Abs(P.Gun->GetRelativeLocation().Y)<.15f,TEXT("Toggle sights holds on release, centers the weapon and applies the saved 65 percent mouse speed"));
            UGameplayStatics::SetGamePaused(&W,true);Since=Now;Phase=1;return;
        }
        if(Now-Since<(Phase<=4?1.4:.3))return;
        if(Phase==5){
            Check(P.Aiming&&P.SightBlend>.85f,TEXT("A bound right mouse click raises the sights and its release keeps toggle aim engaged"));
            Tap(EKeys::RightMouseButton);Tap(EKeys::R);
            Since=Now;Phase=6;return;
        }
        if(Phase==6){
            Check(!P.Aiming&&P.ReloadTime>0&&P.LoadHand->IsVisible(),TEXT("The next bound right click lowers sights and the R key starts the visible reload"));
            P.Tick(P.ReloadTime+.05f);S.ToggleSights=false;
            CastChecked<APlayerController>(P.GetController())->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::RightMouseButton,IE_Pressed,1));
            Since=Now;Phase=7;return;
        }
        if(Phase==7){
            Check(P.Aiming&&P.SightBlend>.85f,TEXT("Holding the bound right mouse button raises sights in hold mode"));
            CastChecked<APlayerController>(P.GetController())->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::RightMouseButton,IE_Released,0));
            Since=Now;Phase=8;return;
        }
        if(Phase==8){
            Check(!P.Aiming&&P.SightBlend<.15f,TEXT("Releasing the bound mouse button returns to hip fire in hold mode"));Finish();return;
        }
        if(Phase==1){
            RefreshView(P,0);if(auto* Unit=Warden.Get())CheckView(P,*Unit);
            FScreenshotRequest::RequestScreenshot(Root/TEXT("sighting-warden.png"),false,false);Since=Now;Phase=2;return;
        }
        if(Phase==2){
            UGameplayStatics::SetGamePaused(&W,false);
            P.AimStart();P.PoseWeapon(.6f);P.CurrentMagazine()=0;P.Reload();
            const float Duration=P.ReloadDuration;P.Tick(Duration*.59f);P.Tick(.002f);
            Check(P.CurrentMagazine()==0&&P.LoadHand->IsVisible()&&P.LoadProp->IsVisible()&&P.LoadProp->GetStaticMesh()&&P.LoadProp->GetStaticMesh()->GetName()=="SM_FieldSpeedloader"&&FMath::Abs(P.Gun->GetRelativeRotation().Roll)>25,TEXT("Drifter tilts into the glove and offers its six-round speedloader before ammunition arrives"));
            if(auto* Unit=Warden.Get()){Unit->GroundWindup=.25f;Unit->PoseMotion(.08f,Unit->GetActorLocation());}
            UGameplayStatics::SetGamePaused(&W,true);Since=Now;Phase=3;return;
        }
        if(Phase==3){
            RefreshView(P,0);
            FScreenshotRequest::RequestScreenshot(Root/TEXT("drifter-reload.png"),false,false);Since=Now;Phase=4;return;
        }
        UGameplayStatics::SetGamePaused(&W,false);P.Tick(P.ReloadTime+.01f);
        Check(P.CurrentMagazine()==P.CurrentGun().Mag&&!P.LoadHand->IsVisible()&&!P.LoadProp->IsVisible(),TEXT("Rounds arrive on completion and the hand clears the sights"));
        for(int GunId:{0,1,2,3,4,5,7,8,9}){
            S.Unlocked.AddUnique(GunId);P.SelectWeapon(GunId);P.CurrentMagazine()=0;P.Reload();P.Tick(P.ReloadDuration*.54f);P.PoseWeapon(.01f);
            const bool Shown=P.LoadHand->IsVisible()&&P.LoadProp->IsVisible()&&P.LoadProp->GetStaticMesh();
            P.Tick(P.ReloadTime+.01f);Check(Shown&&P.CurrentMagazine()==P.CurrentGun().Mag,TEXT("Equipped weapon shows its reload prop and finishes its own timed reload"));
        }
        P.AimStart();P.Tick(.6f);
        Check(P.Aiming&&P.Gun->GetStaticMesh()&&P.Gun->GetRelativeLocation().Z+P.Gun->GetStaticMesh()->GetBoundingBox().Max.Z<0,TEXT("The Ranger's tall optic leaves the actual point of aim clear"));
        P.SelectWeapon(0);P.CurrentMagazine()=0;P.Reload();P.SelectWeapon(1);P.PoseWeapon(.05f);
        Check(!P.LoadHand->IsVisible()&&S.Ammo[0]==0,TEXT("Switching mid-reload clears the pose and leaves the interrupted magazine empty"));
        W.Save();const auto* Reloaded=Cast<UETSave>(UGameplayStatics::LoadGameFromSlot(W.SaveSlot,0));
        Check(Reloaded&&Reloaded->SightSensitivity==65&&Reloaded->ToggleSights&&Reloaded->InvertLook,TEXT("A native save preserves independent sight speed, toggle mode and vertical inversion"));
        P.SelectWeapon(ETLandfall::Pistol);P.CurrentMagazine()=0;P.Aiming=false;P.PoseWeapon(.6f);
        Tap(EKeys::RightMouseButton);Since=Now;Phase=5;return;
    }
    if(Route==TEXT("outing-loaded")){
        Check(W.HadSave&&S.FieldPractice==5&&S.FreeRoam&&S.Rank(TEXT("parkour"))&&S.Rank(TEXT("marksman")),TEXT("Relaunch restores free-roam, both trained ranks and spent practice milestones"));
        Check(S.Wake.Chapter==Missing&&S.Consumed.Contains(TEXT("starter-pantry")),TEXT("Consumed shelter supplies and untouched campaign persist"));
        Finish();return;
    }
    if(Route==TEXT("outing-legacy")){
        Check(W.HadSave&&!S.FreeRoam&&S.FieldPractice==0&&S.Skills.Num()>0,TEXT("Previous version's survivor keeps skills and guided play with unclaimed field rewards"));
        Finish();return;
    }
    auto UseCache=[&](const TCHAR* Id){
        AETItem* A=nullptr;for(TActorIterator<AETItem> It(W.GetWorld());It;++It)if(It->Id==Id){A=*It;break;}
        if(!A||S.Consumed.Contains(Id))return false;
        const FVector Aim=A->Mesh->Bounds.Origin;
        for(int K=0;K<12;++K){
            auto Here=A->GetActorLocation()+FRotator(0,30*K,0).Vector()*155;
            Here.Z=FMath::Max(W.SurfaceHeight(Here.X,Here.Y)+98, A->GetActorLocation().Z+50);
            P.SetActorLocation(Here,false,nullptr,ETeleportType::TeleportPhysics);
            P.Controller->SetControlRotation((Aim-P.Camera->GetComponentLocation()).Rotation());
            FMinimalViewInfo View;P.Camera->GetCameraView(0,View);P.Tick(.001f);
            if(P.Focus==A){P.Interact();return S.Consumed.Contains(Id);}
        }
        return false;
    };
    if(Phase==0){
        Check(P.Panel==TEXT("title"),TEXT("Fresh launch reaches the real title menu"));
        Phase=1;P.Action(TEXT("roam"));return;
    }
    if(Phase==1){
        Check(P.Panel.IsEmpty()&&S.FreeRoam&&S.Weapon==ETLandfall::Pistol&&S.Wake.Chapter==Missing,TEXT("Explore freely enters Shelter 09 with the Drifter and no required opening"));
        Check(W.VoiceId==TEXT("wakefieldstart")&&W.DialogueAudio&&W.DialogueAudio->IsPlaying(),TEXT("Mara's recorded field introduction plays through the game audio component"));
        InitialPoints=S.Points;P.TestInvincible=true;
        Check(UseCache(TEXT("starter-pantry"))&&UseCache(TEXT("starter-medical")),TEXT("Aimed at two separate placed containers and pressed the normal interact action"));
        const int XP=S.XP;W.Loot(&P,TEXT("starter-pantry"),TEXT("relief"));
        Check(S.FieldPractice==2&&S.Points==InitialPoints+1&&XP==S.XP&&XP>=40,TEXT("Two finds award one extra point plus loot XP; the already emptied cache cannot pay again"));
        P.Skills();Tap(EKeys::One);Since=Now;Phase=2;return;
    }
    if(Phase==2){
        if(Now-Since<1||(W.VoiceId!=TEXT("field-narration")&&Now-Since<10))return;
        Check(W.VoiceId==TEXT("field-narration")&&W.DialogueAudio&&W.DialogueAudio->IsPlaying()&&UGameplayStatics::IsGamePaused(&W)&&W.SubtitleText.Contains(TEXT("Light Footed")),TEXT("Native menu voice speaks this survivor's rank and cost through Unreal while paused"));
        Tap(EKeys::Enter);Phase=6;Since=Now;return;
    }
    if(Phase==6){
        if(!S.Rank(TEXT("parkour"))&&Now-Since<3)return;
        Check(S.Rank(TEXT("parkour"))==1&&S.Points==InitialPoints,TEXT("Bound One and Enter key events train Light Footed from the starting node while paused"));
        FScreenshotRequest::RequestScreenshot(Root/TEXT("first-field-upgrade.png"),false,false);
        Phase=3;Since=Now;return;
    }
    if(Phase==3&&Now-Since>1.2){
        P.ClosePanel();Check(UseCache(TEXT("starter-tools"))&&P.MoveSkill()>1.29f,TEXT("Gathering with Light Footed gives an immediate movement burst"));
        Check(UseCache(TEXT("starter-electronics"))&&UseCache(TEXT("starter-fuel"))&&S.FieldPractice==5,TEXT("Fifth field action reaches the second milestone without a kill, relay or story interaction"));
        const int Points=S.Points;P.Skills();P.MenuNumber(1);P.UseChoice();P.ClosePanel();
        Check(S.Rank(TEXT("marksman"))==1&&S.Points==Points-1,TEXT("Two then Enter trains Clean Shot without spending other inventory"));
        P.Pause();P.Action(TEXT("field-guidance"));Check(!S.FreeRoam,TEXT("Optional story tracking can be enabled from Pause at any time"));
        P.ClosePanel();P.Journal();P.Action(TEXT("field-guidance"));Check(S.FreeRoam&&P.Panel==TEXT("wake"),TEXT("Journal can return to free roaming without changing Kit's lead"));
        P.ClosePanel();P.GetCharacterMovement()->StopMovementImmediately();
        Phase=4;Since=Now;return;
    }
    if(Phase==4){
        const FVector Here(3200,0,2200);P.SetActorLocation(Here,false,nullptr,ETeleportType::TeleportPhysics);
        P.GetCharacterMovement()->DisableMovement();P.EnemyReacquireTime=0;
        auto* Drone=W.GetWorld()->SpawnActor<AETAgent>(Here+FVector(850,0,45),FRotator(0,180,0));
        if(Drone){
            Drone->FrontUnit=true;Drone->Configure(&W,TEXT("out-test-shard"),TEXT("drone"));Drone->AttackTime=0;Drone->Fly(.02f,&P);
            Check(Drone->DroneWindup>0&&Drone->ChargeLamp&&Drone->ChargeLamp->IsVisible(),TEXT("A Shard Drone telegraphs its first shot with a visible charge"));
            FDamageEvent Hit;const float Opening=Drone->TakeDamage(5,Hit,P.Controller,&P),Following=Drone->TakeDamage(5,Hit,P.Controller,&P);
            Check(Opening>Following*1.18f&&Drone->DroneWindup==0&&Drone->AttackTime>1,TEXT("First hit does extra damage and interrupts the charged shot"));
            Drone->AttackTime=0;for(int I=0;I<19;++I)Drone->Fly(.05f,&P);
            Check(Drone->AttackTime>0,TEXT("An uninterrupted telegraph completes and the drone fires"));
            Drone->Destroy();
        }else Check(false,TEXT("Spawned the real Shard Drone encounter"));
        P.SetActorLocation(FVector(0,0,W.SurfaceHeight(0,0)+105),false,nullptr,ETeleportType::TeleportPhysics);
        P.GetCharacterMovement()->SetMovementMode(MOVE_Walking);P.Controller->SetControlRotation(FRotator(0,24,0));
        W.Save();FString Message;const FString Path=Root/TEXT("field-survivor.etsave");
        auto* Imported=P.ExportProfile(&S,Path,Message)?P.ReadProfile(Path,Message):nullptr;
        Check(Imported&&Imported->FieldPractice==5&&Imported->FreeRoam&&Imported->Rank(TEXT("marksman"))==1,TEXT("Portable save round trip keeps rewards, skills and quiet exploration"));
        FScreenshotRequest::RequestScreenshot(Root/TEXT("shelter-free-roam.png"),false,false);Phase=5;Since=Now;return;
    }
    if(Phase==5&&Now-Since>2)Finish();
}
