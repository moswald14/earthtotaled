#include "ETGame.h"
#include "ETTownPlacement.h"
#include "ETCommandUI.h"
#include "ETCityscape.h"
#include "ETField.h"
#include "ETWake.h"
#include "ETWakeVehicle.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace {
    AETHUD* MenuHUD(const AETCharacter& P){
        auto* PC=Cast<APlayerController>(P.GetController());return PC?Cast<AETHUD>(PC->GetHUD()):nullptr;
    }
    FString PanelSpeaker(const AETCharacter& P){
        for(const TCHAR* Who:{TEXT("Thrum"),TEXT("SALT-7"),TEXT("Kit"),TEXT("Mara")})
            if(P.PanelTitle.StartsWith(Who))return Who;
        return P.Panel==TEXT("contact")?P.Contact:FString(TEXT("Suit"));
    }
}

void AETHUD::Browse(AETCharacter& P,int Step)
{
    if(SpokenChoices.IsEmpty()||SpokenPanel!=P.Panel||P.Panel.IsEmpty())return;
    int I=SpokenChoices.IndexOfByPredicate([&](const auto& Option){return Option.Key==SpokenFocus;});
    if(!Step){if(I!=INDEX_NONE)P.Action(SpokenChoices[I].Key.ToString());return;}
    if(I==INDEX_NONE)I=Step>0?0:SpokenChoices.Num()-1;
    else I=(I+Step+SpokenChoices.Num())%SpokenChoices.Num();
    const auto& Option=SpokenChoices[I];SpokenFocus=Option.Key;
    P.World->Sound(TEXT("Switch"),.18f);
    if(ETMix::Value(ETMix::Narration)>0){P.World->StopDialogue();P.World->QueueWords(TEXT("Suit"),Option.Value);}
}
void AETCharacter::PreviousChoice(){if(auto* H=MenuHUD(*this))H->Browse(*this,-1);}
void AETCharacter::NextChoice(){if(auto* H=MenuHUD(*this))H->Browse(*this,1);}
void AETCharacter::UseChoice(){
    if(auto* H=MenuHUD(*this)){
        if(Panel==TEXT("skills")&&H->SpokenFocus==TEXT("learn-perk")){Action(TEXT("learn-perk"));return;}
        H->Browse(*this,0);
    }
}
void AETCharacter::MenuNumber(int Index)
{
    if(Panel.IsEmpty()){SelectWeapon(Index);return;}
    if(Panel==TEXT("skills")&&(Index==0||Index==1)){
        Action(Index==0?TEXT("perk:parkour"):TEXT("perk:marksman"));
        if(auto* H=MenuHUD(*this)){H->SpokenPanel=Panel;H->SpokenFocus=TEXT("learn-perk");}
    }else if(Panel==TEXT("wake")){
        const auto Choices=WakeChoices();if(Choices.IsValidIndex(Index))Action(Choices[Index].Key);
    }
}

void AETCharacter::HearContext()
{
    if(!World||!World->State)return;
    World->StopDialogue();
    if(!Panel.IsEmpty()){SpeakPanel(true);return;}
    auto& S=*World->State;
    if(auto* V=Ride()){World->Speak(V->Type==ETWake::Car?TEXT("wakefieldcar"):TEXT("wakefieldplane"));return;}
    if(Building){World->QueueWords(TEXT("Suit"),TEXT("Wheel chooses a piece. C changes material. R rotates. Left mouse places a green preview. Right mouse salvages. B puts the builder away."));return;}
    if(Borer){World->QueueWords(TEXT("Suit"),TEXT("Left mouse cuts open ground. Aim to survey. R cycles the cutter. V returns you to the surface."));return;}
    if(IsValid(Focus)){World->QueueWords(TEXT("Suit"),TEXT("Press E. ")+Focus->Label);return;}
    if(TreeInReach){World->QueueWords(TEXT("Suit"),TEXT("Press E to fell this tree for timber and field experience."));return;}
    if(auto* N=NearbyWake()){World->QueueWords(TEXT("Suit"),TEXT("Press E. ")+N->Label);return;}
    if(ETCommandUI::FieldDirection(*this))return;
    if(!S.FreeRoam){
        const auto Delta=ETWake::Waypoint(*World)-FVector2D(GetActorLocation());
        const double Angle=FMath::FindDeltaAngleDegrees(double(GetControlRotation().Yaw),FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X)));
        World->QueueWords(TEXT("Mara"),ETWake::Objective(S.Wake)+FString::Printf(TEXT(" %s. %.0f metres, %s."),*ETWake::Destination(S.Wake),Delta.Size()/100,FMath::Abs(Angle)<12?TEXT("ahead"):Angle>0?TEXT("to your right"):TEXT("to your left")));return;
    }
    if(S.FieldPractice<5){
        World->QueueWords(TEXT("Suit"),FString::Printf(TEXT("Press E at a cache or tree, mine an ore seam, or take on a hostile. %d more to your next field skill point."),(S.FieldPractice<2?2:5)-S.FieldPractice));
        AETItem* Cache=nullptr;double Best=FMath::Square(11000.);
        for(TActorIterator<AETItem> It(GetWorld());It;++It){
            if(It->IsHidden()||(It->Kind!="container"&&It->Kind!="loot")||S.Consumed.Contains(It->Id))continue;
            const auto Dist=FVector::DistSquared(GetActorLocation(),It->GetActorLocation());
            if(Dist<Best){Cache=*It;Best=Dist;}
        }
        if(Cache){const auto Delta=Cache->GetActorLocation()-GetActorLocation();
            const double Turn=FMath::FindDeltaAngleDegrees(double(GetControlRotation().Yaw),Delta.Rotation().Yaw);
            World->QueueWords(TEXT("Mara"),FString::Printf(TEXT("%s. %.0f metres, %s."),*Cache->Label,Delta.Size()/100,FMath::Abs(Turn)<13?TEXT("straight ahead"):FMath::Abs(Turn)>157?TEXT("behind me"):Turn>0?TEXT("to my right"):TEXT("to my left")));}
    }
    else World->QueueWords(TEXT("Mara"),TEXT("Free roaming. K for my skills. J for Kit's trail. M for the map. F two for my controls."));
}

void AETCharacter::SpeakPanel(bool Full)
{
    if(ETMix::MenuContext(Panel)&&ETMix::Value(ETMix::Narration)==0)return;
    if(!World||!World->State||Panel==TEXT("travel")||Panel==TEXT("arrival")||Panel==TEXT("console"))return;
    if(Panel==TEXT("rail-command")||Panel==TEXT("rail-works")){World->QueueWords(TEXT("Dispatch"),ETCommandUI::Summary(*this));return;}
    if(Panel==TEXT("rail-watch")){World->QueueWords(TEXT("Nora"),TEXT("Live squad camera. You're seeing the same soldiers you can follow on foot. Escape returns you to the dispatch desk."));return;}
    if(Panel==TEXT("rail-victory")){World->Speak(TEXT("wakeapexvictory"));return;}
    if(Panel==TEXT("title")&&InstalledChoice.IsEmpty()){World->Speak(TEXT("wakefieldmenu"));return;}
    if(Panel==TEXT("skills")){World->Speak(TEXT("wakefieldskills"));return;}
    if(Panel==TEXT("aim-controls")){
        const auto& S=*World->State;
        World->QueueWords(TEXT("Suit"),FString::Printf(TEXT("Aim controls. Mouse speed %d percent. Through sights %d percent. %s right mouse to aim. Vertical look %s. Assist %s. Up and down read each setting. Enter changes it."),S.LookSensitivity,S.SightSensitivity,S.ToggleSights?TEXT("Click"):TEXT("Hold"),S.InvertLook?TEXT("inverted"):TEXT("standard"),S.LightAimAssist?TEXT("on"):TEXT("off")));return;
    }
    if(Panel==TEXT("map")){
        const auto& S=*World->State;const FVector2D Here(GetActorLocation());
        const bool Pin=S.MapPins.IsValidIndex(S.TrackedPin);
        const auto Delta=(Pin?S.MapPins[S.TrackedPin]:ETNav::Refuge(ETNav::NearestTown(Here)))-Here;
        const double Bearing=ETNav::Bearing(Delta);
        const auto Destination=Pin?ETCityscape::PinLabel(S.MapPins[S.TrackedPin],S.TrackedPin,S.Seed,S.RailSeed()):FString(TEXT("Nearest city"));
        World->QueueWords(TEXT("Suit"),FString::Printf(TEXT("%s. %.0f metres, compass bearing %.0f. H opens rail command. C tracks the nearest city. R shows the trains. L shows local loot. M returns to the world."),*Destination,Delta.Size()/100,Bearing));
        return;
    }
    if(Panel==TEXT("wake")){
        if(!Full&&(WakePanelNode=="juice"||WakePanelNode=="frame"))World->SpeechQueue.Emplace(FString(),WakePanelNode=="juice"?TEXT("wakefieldroot"):TEXT("wakefieldframe"));
        if(Full||!World->HasSubtitle())World->QueueWords(PanelSpeaker(*this),PanelBody);
        else {
            const auto& S=World->State->Wake;
            if(WakePanelNode=="trail"){} // The recording already contains this clue.
            else if(WakePanelNode=="herd")World->SpeechQueue.Emplace(FString(),TEXT("wakefieldherd"));
            else if(WakePanelNode=="garage"&&S.HasCar())World->SpeechQueue.Emplace(FString(),TEXT("wakefieldcar"));
            else if(WakePanelNode=="hangar"&&S.HasPlane())World->SpeechQueue.Emplace(FString(),TEXT("wakefieldplane"));
            else if(WakePanelNode=="dispatch")World->SpeechQueue.Emplace(FString(),TEXT("wakefieldward"));
            else if(WakePanelNode=="vault"&&S.VaultLine<4){} // The two actors speak in turn.
            else World->QueueWords(PanelSpeaker(*this),PanelBody);
        }
        const auto& S=World->State->Wake;
        if(S.TaskSide==ETWake::Frame&&S.ReadSource)
            World->QueueWords(TEXT("SALT-7"),FString::Printf(TEXT("The receiver band is %s."),ETWake::Frequency(S.TaskHerd)));
        const auto Options=WakeChoices();
        if(Options.Num()>1){
            for(int I=0;I<Options.Num();++I)World->QueueWords(TEXT("Suit"),FString::Printf(TEXT("%d. %s."),I+1,*Options[I].Value));
        }else World->QueueWords(TEXT("Suit"),TEXT("Escape returns to the world."));
        return;
    }
    if(Panel==TEXT("controls")){
        if(Full)if(auto* H=MenuHUD(*this))World->QueueWords(TEXT("Suit"),H->GuideSpeech);
        if(!Full)World->QueueWords(TEXT("Suit"),TEXT("Field guide. Use the arrows to hear a section, then Enter. F three reads that page."));
        return;
    }
    const FString Speaker=PanelSpeaker(*this);
    if(!PanelTitle.IsEmpty())World->QueueWords(Speaker,PanelTitle);
    if(!PanelBody.IsEmpty())World->QueueWords(Speaker,PanelBody);
    World->QueueWords(TEXT("Suit"),TEXT("Up and down for choices. Enter selects."));
}
