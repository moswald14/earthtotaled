#include "ETRailCampaignTrial.h"
#include "ETWatchUpdateTrial.h"
#include "ETAgentMovement.h"
#include "ETCampaignField.h"
#include "ETCityBattle.h"
#include "ETCommandUI.h"
#include "ETConquest.h"
#include "ETGame.h"
#include "ETDeath.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
    // Pose a short contact on a real Cinder Quay cross street. The regular town and
    // squad actors take over as soon as the camera is in place.
    bool FrameStreetBattle(AETWorld& W,AETCharacter& P)
    {
        constexpr int Site=1;
        if(!P.Panel.IsEmpty())P.ClosePanel();
        P.TestInvincible=true;P.GetCharacterMovement()->DisableMovement();
        auto& C=W.State->Conquest;C=FETConquestState();C.Active=C.HeardCall=true;C.HeldMask=1;
        ETConquest::Migrate(*W.State); // Start this field encounter under the same rules as a fresh survivor.
        C.From=0;C.MarchTo=Site;C.MarchDuration=ETConquest::MarchSeconds(*W.State,0,Site);C.MarchStrength=2;C.WatchHealth.Init(0.f,ETConquest::MaximumSquad);C.WatchHealth[0]=C.WatchHealth[1]=ETConquest::WatchMaxHealth;
        const auto Town=ETConquest::Cell(Site);
        const auto Cross=FVector2D(Town)*ETNav::DistrictSpacing+FVector2D(-3200,-1700);
        const auto Camera=Cross+FVector2D(425,-1030);
        const FVector Eye(Camera,W.SurfaceHeight(Camera.X,Camera.Y)+128);
        P.SetActorLocation(Eye);W.StreamAround(Eye,true);
        W.AtRefuge=false;W.TownTick=0;W.TickTowns(&P,1);
        W.WatchTick=0;W.TickCityBattle(&P,.05f);
        auto Mark=[&](AActor& A,FVector2D Offset,float Yaw){
            FVector Place(Cross+Offset,0);
            if(!ETAgentMovement::FindGroundSpawn(W,Place))return false;
            A.SetActorLocationAndRotation(Place,FRotator(0,Yaw,0));return true;
        };
        int Watch=0,Infected=0;
        for(auto Weak:W.WatchSoldiers)if(auto* Soldier=Weak.Get()){
            const auto N=Soldier->File;
            Watch+=Mark(*Soldier,FVector2D((N%2?1:-1)*(170+80*(N/2)),-395+N*120),88);
        }
        for(auto& Pair:W.TownUnits){
            auto* Walker=Pair.Value.Get();if(!Walker||Walker->TownCell!=Town||Infected>=3)continue;
            Infected+=Mark(*Walker,FVector2D(-195+190*Infected,530+165*Infected),-86);
        }
        if(auto* PC=Cast<APlayerController>(P.Controller)){
            PC->SetViewTarget(&P);
            const FVector Focus(Cross,W.SurfaceHeight(Cross.X,Cross.Y)+92);
            PC->SetControlRotation((Focus-P.Camera->GetComponentLocation()).Rotation());
        }
        W.StopDialogue();
        return Watch>=2&&Infected>=2;
    }
}

// Only reachable through the opt-in test driver with an isolated -UserDir.
void ETRailCampaignTrial::Run(AETWorld& W,AETCharacter& P,const FString& Route)
{
    using namespace ETConquest;
    static int Phase=0,Failures=0;
    static double Since=0;
    static FString Report;
    static bool Finished=false;
    if(Finished)return;
    auto& S=*W.State;auto& C=S.Conquest;
    const FString Dir=FPaths::ProjectSavedDir();
    auto Check=[&](bool Okay,const FString& Label){
        Failures+=!Okay;Report+=(Okay?TEXT("PASS "):TEXT("FAIL "))+Label+TEXT("\n");
        FFileHelper::SaveStringToFile(Report,*(Dir/TEXT("rail-command.txt")));
    };
    auto Finish=[&](){
        Finished=true;Report+=FString::Printf(TEXT("TOTAL %d failures\n"),Failures);
        FFileHelper::SaveStringToFile(Report,*(Dir/TEXT("rail-command.txt")));
        FPlatformMisc::RequestExitWithStatus(false,Failures?2:0);
    };
    if(Route==TEXT("rail-guard")){
        static TArray<uint8> Original;
        const FString Key=W.SlotName(1);
        if(!Phase){
            if(P.Panel!=TEXT("title"))return;
            auto* Future=NewObject<UETSave>(&W);Future->Schema=2;Future->XP=173;
            if(UGameplayStatics::DoesSaveGameExist(Key,0)||!UGameplayStatics::SaveGameToSlot(Future,Key,0)||
                !UGameplayStatics::LoadDataFromSlot(Original,Key,0)){
                Check(false,TEXT("Created a disposable future-version survivor"));Finish();return;
            }
            Phase=1;Since=FPlatformTime::Seconds();P.TravelSlot(1,false);return;
        }
        if(FPlatformTime::Seconds()-Since>60){Check(false,TEXT("Slot guard completed level travel within one minute"));Finish();return;}
        if(Phase==1&&P.Panel==TEXT("title")){
            Check(!W.HadSave&&W.ActiveSlot==1,TEXT("A future-format slot reaches the title without being loaded"));
            P.Action(TEXT("roam"));
            Check(P.Panel==TEXT("slots")&&P.SlotLabels.Num()==10&&P.SlotLabels[0]==TEXT("Unreadable"),TEXT("Rail Command routes an unreadable slot to the save selector"));
            if(P.Panel!=TEXT("slots")){Finish();return;}
            P.Action(TEXT("slot-back"));Check(P.Panel==TEXT("title")&&!P.ChoosingNewSlot,TEXT("Backing out cancels the pending campaign entry"));
            P.Action(TEXT("roam"));P.Action(TEXT("pick-2"));P.Action(TEXT("slot-new"));
            Phase=2;Since=FPlatformTime::Seconds();return;
        }
        if(Phase==2&&P.Panel.IsEmpty()&&C.Active){
            TArray<uint8> Preserved;
            Check(W.ActiveSlot==2&&S.FreeRoam&&Held(S,0),TEXT("An explicitly selected empty slot starts in the regular world with its city campaign"));
            Check(UGameplayStatics::LoadDataFromSlot(Preserved,Key,0)&&Preserved==Original,TEXT("The unreadable survivor remains byte-for-byte intact"));
            Finish();
        }
        return;
    }
    if(!Phase){
        if(P.Panel!=TEXT("title"))return;
        Phase=1;Since=FPlatformTime::Seconds();
        if(Route==TEXT("rail-homecoming")||Route==TEXT("rail-liberate")||Route==TEXT("rail-legacy")||Route==TEXT("rail-v122")||Route=="rail-industry-return"||Route=="rail-v123")P.Action(TEXT("continue"));
        else if(Route==TEXT("rail-mobilize"))P.Action(TEXT("new"));
        else P.Action(TEXT("roam"));
        return;
    }
    const double Now=FPlatformTime::Seconds();
    if(Phase==1&&Now-Since>60){Check(false,TEXT("Title action reached its destination within one minute"));Finish();return;}
    if(Route==TEXT("rail-homecoming")){
        if(Phase==1){
            if(!W.GetWorld()->URL.HasOption(TEXT("ETContinue"))||!P.Panel.IsEmpty())return;
            Check(W.HadSave&&C.Won&&C.VictorySeen&&HeldCount(S)==Sites,TEXT("A fresh process restores all nineteen human cities and the acknowledged ending"));
            ETCommandUI::Victory(P);Check(P.Panel.IsEmpty(),TEXT("Continuing the liberated world leaves the survivor in control"));
            const FVector2D Town=Objective(Apex);
            const FVector2D XY=Town+FVector2D(-6250,-2800);
            const FVector Eye(XY,W.SurfaceHeight(XY.X,XY.Y)+1450);
            W.StreamAround(FVector(Town,Eye.Z),true);
            P.GetCharacterMovement()->DisableMovement();P.SetActorLocation(Eye);
            if(auto* PC=Cast<APlayerController>(P.Controller)){
                PC->SetViewTarget(&P);
                const FVector2D Tower=Town+FVector2D(-1650,875);
                const FVector Crown(Tower,W.SurfaceHeight(Tower.X,Tower.Y)+1950);
                PC->SetControlRotation((Crown-P.Camera->GetComponentLocation()).Rotation());
            }
            P.TestInvincible=true;Since=Now;Phase=2;return;
        }
        if(Now-Since<1.4)return;
        if(Phase==2){
            Check(W.ApexColors.IsValid()&&W.ApexColors->IsVisible(),TEXT("The Apex streams back with the human colors flying over the city"));
            FScreenshotRequest::RequestScreenshot(Dir/TEXT("apex-liberated.png"),false,false);Since=Now;Phase=3;return;
        }
        Finish();return;
    }
    if(Route==TEXT("rail-clock")&&Phase>1){
        static float LastLeft=RecruitPeriod;
        static int LoggedMinute=-1;
        const float Left=CityRecruitLeft(S,0);
        const double Wall=Now-Since;
        const int Minute=int(Wall)/60;
        if(Minute!=LoggedMinute){
            LoggedMinute=Minute;
            FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.0f real seconds, %.1f seconds until Shelter trains, %d human cities\n"),Wall,Left,HeldCount(S)),*(Dir/TEXT("clock-progress.txt")));
        }
        if(Left>LastLeft+900){
            Check(Wall>=1795&&Wall<2100,FString::Printf(TEXT("Shelter trained its first additional soldier after %.1f real seconds at normal speed"),Wall));
            Check(Held(S,1),TEXT("The original pair cleared Cinder Quay during the real-time run"));
            Check(CityRecruitLeft(S,1)<RecruitPeriod,TEXT("The captured town has started a separate half-hour clock"));
            Finish();return;
        }
        if(Wall>2100){Check(false,TEXT("Shelter recruitment completed during a real half hour of active play"));Finish();return;}
        LastLeft=Left;return;
    }
    if(Phase==1){
        if(P.Panel==TEXT("arrival")){P.Action(TEXT("skip"));return;}
        if(!P.Panel.IsEmpty()||!W.GetWorld()->URL.HasOption(TEXT("ETContinue"))||!C.Active)return;
    }
    if(Route==TEXT("rail-clock")){
        P.Pause();P.Action(TEXT("rail-command"));
        Check(ETCampaignField::LiveDesk(P)&&HeldCount(S)==1&&C.Soldiers+C.MarchStrength==2,TEXT("Real-time test starts with Shelter and two watch soldiers"));
        Phase=2;Since=Now;return;
    }
    if(Route=="rail-industry"||Route=="rail-escort"||Route=="rail-industry-return"||Route=="rail-cast"||Route=="rail-v123"){
        Phase=2;
        if(ETWatchUpdateTrial::Run(W,P,Route,Check))Finish();
        return;
    }
    if(Route==TEXT("rail-deaths")){
        static TWeakObjectPtr<AETAgent> Head;
        static float OriginZ=0;
        if(Phase==1){
            P.TestInvincible=true;
            const FVector2D Site(49500,14500);
            W.StreamAround(FVector(Site,0),true);
            const FVector Pad(Site,W.SurfaceHeight(Site.X,Site.Y)+4);
            const FVector2D Eyes=Site+FVector2D(520,-190);
            P.SetActorLocation(FVector(Eyes,W.SurfaceHeight(Eyes.X,Eyes.Y)+100));
            P.GetCharacterMovement()->DisableMovement();
            auto* PC=Cast<APlayerController>(P.Controller);
            PC->SetViewTarget(&P);PC->SetControlRotation((Pad+FVector(0,0,117)-P.Camera->GetComponentLocation()).Rotation());
            // Real daytime faction combat makes the Warden visible for the recording.
            auto* Warden=W.FrontFighter(TEXT("front/death-trial"),TEXT("robot"),Pad);
            if(!Warden){Check(false,TEXT("The Warden spawned in wilderness"));Finish();return;}
            Warden->SetActorRotation(FRotator(0,-18,0));
            Warden->PlayerAggro=6;
            Warden->TakeDamage(9999,FDamageEvent(),nullptr,&W);
            Head=W.FrontUnits.FindRef(TEXT("front/death-trial/shard0"));OriginZ=Head.IsValid()?Head->GetActorLocation().Z:0;
            bool Shell=false;
            for(TActorIterator<AETFall> It(W.GetWorld());It;++It){
                TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
                for(auto* Part:Parts)Shell|=Part->GetStaticMesh()&&Part->GetStaticMesh()->GetName()==TEXT("SM_WardenShell");
            }
            Check(Shell&&Head.IsValid()&&!W.FrontUnits.Contains(TEXT("front/death-trial/shard1")),TEXT("A headless Warden shell falls and releases exactly one head"));
            Since=Now;Phase=2;return;
        }
        if(Phase==2){
            if(Head.IsValid()&&Head->HeadRelease>=0&&Head->HeadRelease<.51f&&Now-Since<5)return;
            Check(Head.IsValid()&&Head->GetActorLocation().Z>OriginZ+12&&Head->HeadFans.Num()==2,TEXT("The head lifts visibly and unfolds its two propulsion fans"));
            FScreenshotRequest::RequestScreenshot(Dir/TEXT("supertech-detachment.png"),false,false);Since=Now;Phase=3;return;
        }
        if(Phase==3){
            if(Now-Since<1.)return;
            P.Command(TEXT("time night"));
            int Posed=0;
            for(const TCHAR* Type:{TEXT("walker"),TEXT("runner"),TEXT("spitter"),TEXT("bulwark"),TEXT("skimmer"),TEXT("hive"),TEXT("wolf"),TEXT("bear"),TEXT("deer"),TEXT("boar"),TEXT("drone")}){
                TSet<AETFall*> Before;
                for(TActorIterator<AETFall> It(W.GetWorld());It;++It)Before.Add(*It);
                auto* Agent=W.GetWorld()->SpawnActor<AETAgent>(P.GetActorLocation()+FVector(750.,Posed*125.,-82),FRotator::ZeroRotator);
                Agent->Configure(&W,FString(TEXT("death-trial/"))+Type,Type);Agent->TakeDamage(10000,FDamageEvent(),nullptr,&W);
                bool Fell=false;
                for(TActorIterator<AETFall> It(W.GetWorld());It;++It)if(!Before.Contains(*It)){
                    It->Tick(.86f);
                    Fell|=!It->GetActorEnableCollision()&&FMath::Abs(It->GetActorRotation().Roll)>6;
                }
                if(Fell)++Posed;
                else Check(false,FString::Printf(TEXT("%s produced a visible, nonblocking fall"),Type));
            }
            Check(Posed==11,FString::Printf(TEXT("%d of 11 walker, wildlife, drone and Bug bodies animate after lethal damage, with collision released"),Posed));
            P.Die(TEXT("Test impact"));Since=Now;Phase=4;return;
        }
        if(P.DeathAge<.88f&&Now-Since<5)return;
        Check(P.Panel==TEXT("death")&&P.Camera->GetRelativeLocation().Z<P.DeathEye.Z-75&&FMath::Abs(P.Camera->GetRelativeRotation().Roll)>20,TEXT("Mara falls to ground level before the recovery menu is shown"));
        Finish();return;
    }
    if(Route==TEXT("rail-street")){
        if(Phase==1){Check(FrameStreetBattle(W,P),TEXT("Human watch and walkers are present on the Cinder Quay cross street"));Since=FPlatformTime::Seconds();Phase=2;return;}
        if(Now-Since<.8)return;
        if(Phase==2){FScreenshotRequest::RequestScreenshot(Dir/TEXT("rail-street.png"),false,false);Since=Now;Phase=3;return;}
        Finish();return;
    }
    if(Route==TEXT("rail-legacy")||Route==TEXT("rail-v122")){
        Check(W.HadSave&&Valid(S)&&C.Active&&Held(S,0),TEXT("A returning survivor gets the city campaign through ordinary Continue"));
        if(Route==TEXT("rail-v122")){
            Check(C.MarchTo==7&&C.MarchStrength>=4&&C.MarchDuration>300&&C.MarchLeft>0,TEXT("A 1.22 column retains its destination and people, at the new walking pace"));
        }else Check(S.Wake.Chapter>0&&S.Wake.Body!=0,TEXT("The returning survivor keeps the completed Kit story and transformed body"));
        Finish();return;
    }
    if(Route==TEXT("rail-mobilize")){
        if(Phase==1){
            Check(!S.FreeRoam&&C.Active&&!P.Panel.Len()&&C.Soldiers+C.MarchStrength==2,TEXT("Ordinary story play starts with two watch soldiers after the crash"));
            CheckRules(Check);
            ETWatch::TestPhysical(W,P,Check);
            if(C.MarchTo==INDEX_NONE)Advance(W,.5f);
            Check(C.MarchTo==1&&C.MarchStrength==2&&C.Soldiers==0&&C.MarchLeft>300,TEXT("Both starting soldiers leave on foot for Cinder Quay, with no extra reserve"));
            P.Pause();P.Action(TEXT("rail-command"));
            Check(P.Panel==TEXT("rail-command"),TEXT("The regular pause menu opens command"));
            P.Action(TEXT("rail-kit"));
            Check(P.Panel==TEXT("wake")&&P.WakePanelNode==TEXT("journal"),TEXT("The watch dispatch links directly to Kit's current story objective"));
            P.ClosePanel();P.Pause();P.Action(TEXT("rail-command"));
            P.Action(TEXT("rail-site-7"));P.Action(TEXT("rail-order"));
            Check(C.Ordered==7&&C.MarchTo==1,TEXT("A new instruction queues the next route without teleporting the current squad"));
            P.Action(TEXT("rail-watch"));
            FVector CameraFocus;
            Check(P.Panel==TEXT("rail-watch")&&!UGameplayStatics::IsGamePaused(&P)&&ETCommandUI::WatchPosition(P,CameraFocus),TEXT("The field camera watches the real column in unpaused gameplay"));
            Since=Now;Phase=2;return;
        }
        if(Phase==2){
            if(Now-Since<3)return;
            Check(W.WatchSoldiers.ContainsByPredicate([](const auto& Unit){return Unit.IsValid()&&Unit->Column;}),
                TEXT("The live view streams marching soldiers"));
            FScreenshotRequest::RequestScreenshot(Dir/TEXT("living-column.png"),false,false);
            Since=Now;Phase=3;return;
        }
        if(Now-Since<.8)return;
        const auto BeforeRelief=C;
        if(C.RecruitElapsed.IsValidIndex(0)){
            C.RecruitElapsed[0]=RecruitPeriod-.5;Advance(W,.5f);Reinforce(S);
        }
        const auto MovingMain=ColumnPosition(S,float(C.Remainder));
        const auto MovingRelief=ReliefPosition(S);
        const float MainLeft=C.MarchLeft,ReliefLeft=C.ReliefLeft;
        P.Action(TEXT("rail-switch"));FVector ReliefView;
        Check(C.Incoming>0&&ETCommandUI::WatchPosition(P,ReliefView)&&
            FVector2D(ReliefView).Equals(MovingRelief,1),TEXT("The second live feed follows the independent relief party"));
        P.Action(TEXT("rail-switch"));FVector MainView;
        Check(ETCommandUI::WatchPosition(P,MainView)&&
            FVector2D(MainView).Equals(MovingMain,1)&&!MovingMain.Equals(MovingRelief,100)&&C.MarchLeft==MainLeft&&C.ReliefLeft==ReliefLeft,
            TEXT("Switching back follows the primary column without moving either army"));
        C=BeforeRelief;ETCommandUI::UpdateWatch(P,0);
        P.ClosePanel();Check(P.Panel==TEXT("rail-command"),TEXT("Leaving the live camera returns to the board"));
        P.ClosePanel();
        Check(P.Panel.IsEmpty()&&FVector2D::Distance(FVector2D(P.GetActorLocation()),Objective(0))<6000,TEXT("Closing command gives control back at Shelter 09"));
        FString Error;const auto Path=Dir/TEXT("rail-survivor.etsave");
        const auto* Portable=P.ExportProfile(&S,Path,Error)?P.ReadProfile(Path,Error):nullptr;
        Check(Portable&&Portable->Conquest.MarchTo==1&&Portable->Conquest.MarchLeft==C.MarchLeft&&Portable->Conquest.RecruitElapsed==C.RecruitElapsed,
            TEXT("Portable save round-trip preserves marching and every town's recruiting clock"));
        Check(W.Save(),TEXT("A marching column is saved in the regular story slot"));Finish();return;
    }
    if(Phase==1){
        Check(W.HadSave&&C.MarchTo==1&&C.MarchStrength==2&&C.MarchLeft>0,TEXT("Ordinary Continue restores both marching soldiers and their route"));
        bool Ordered=true,WorldTowns=true;
        const int OriginalChapter=S.Wake.Chapter;
        // Use the real training and battle clocks; accelerate elapsed steps in this test only.
        int DispatchSeconds=0;
        for(;DispatchSeconds<36*3600&&HeldCount(S)<18;DispatchSeconds+=15){
            Advance(W,15.f);
            if((C.HeldMask&0xff00)&&((C.HeldMask&255)!=255))Ordered=false;
            if((Held(S,WestCenter)||Held(S,EastCenter))&&((C.HeldMask&0xffff)!=0xffff))Ordered=false;
        }
        for(int I=1;I<Apex;++I){
            const auto* Town=S.Towns.Find(Cell(I));WorldTowns&=Town&&Town->Claimed&&W.TownRemaining(Cell(I))==0;
        }
        Check(Ordered&&HeldCount(S)==18&&!C.Won&&Available(S,Apex),FString::Printf(TEXT("Human squads take both rings and both center cities in sequence after %d simulated dispatch seconds"),DispatchSeconds));
        Check(WorldTowns&&NextRecruitLeft(S)<=RecruitPeriod&&TrainingSeconds(S)==RecruitPeriod&&S.Wake.Chapter==OriginalChapter,TEXT("Held cities are actual safe towns, each supply their own recruits, and preserve Kit's story"));
        if(!Available(S,Apex)){Finish();return;}
        ETCommandUI::Open(P);P.Action(TEXT("rail-site-18"));P.Action(TEXT("rail-order"));
        Since=Now;Phase=2;return;
    }
    if(Now-Since<1.1)return;
    if(Phase==2){FScreenshotRequest::RequestScreenshot(Dir/TEXT("rail-command.png"),false,false);Since=Now;Phase=3;return;}
    if(Phase==3){
        P.ClosePanel();if(!P.Panel.IsEmpty())P.ClosePanel();
        for(int I=0;I<3600&&!C.Won;++I)Advance(W,15.f);
        Check(C.Won&&HeldCount(S)==Sites&&Valid(S),TEXT("The last force liberates the Apex and wins the human campaign"));
        W.StopDialogue();P.CombatTime=0;ETCommandUI::Victory(P);
        Check(P.Panel==TEXT("rail-victory")&&W.VoiceId==TEXT("wakeapexvictory"),TEXT("Victory opens the voiced human ending"));
        Since=Now;Phase=4;return;
    }
    if(Phase==4){FScreenshotRequest::RequestScreenshot(Dir/TEXT("rail-victory.png"),false,false);Since=Now;Phase=5;return;}
    P.ClosePanel();Check(C.VictorySeen&&W.Save(),TEXT("Dismissing the ending saves it and returns to the liberated world"));Finish();
}
