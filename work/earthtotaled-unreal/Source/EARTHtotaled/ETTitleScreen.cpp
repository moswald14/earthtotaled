#include "ETGame.h"
#include "ETLandfall.h"
#include "ETSaveDisk.h"
#include "ETGamepad.h"
#include "ETPlayerController.h"
#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

namespace
{
    const TCHAR* OptionsSection=TEXT("EARTHtotaled.TitleScreen");
    AETHUD* TitleHUD(const AETCharacter& P) {
        auto* PC=Cast<APlayerController>(P.GetController());
        return PC?Cast<AETHUD>(PC->GetHUD()):nullptr;
    }
    FString Coordinate(ETTitle::Geo P) {
        return FString::Printf(TEXT("%.1f %s  /  %.1f %s"),FMath::Abs(P.Lat),P.Lat>=0?TEXT("N"):TEXT("S"),FMath::Abs(P.Lon),P.Lon>=0?TEXT("E"):TEXT("W"));
    }
    FString DisplayName(const FString& Value,int32 Slot) {
        FString Name=Value.Left(36).TrimStartAndEnd();
        for(TCHAR& C:Name) if(C<TEXT(' ')||C==127) C=TEXT(' ');
        return Name.IsEmpty()?FString::Printf(TEXT("Survivor %02d"),Slot):Name;
    }
    void SaveOptions(const FETTitleState& UI) {
        GConfig->SetInt(OptionsSection,TEXT("Volume"),UI.Volume,GGameUserSettingsIni);
        GConfig->SetBool(OptionsSection,TEXT("Muted"),UI.MusicMuted,GGameUserSettingsIni);
        GConfig->SetBool(OptionsSection,TEXT("ReduceMotion"),UI.ReduceMotion,GGameUserSettingsIni);
        GConfig->SetBool(OptionsSection,TEXT("Rotate"),UI.Rotate,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
    bool PlaceFree(const FETTitleState& UI,ETTitle::Geo Location,int32 ExceptSlot) {
        if(!ETTitle::Valid(Location)) return false;
        for(const auto& S:UI.Slots) if(S.Number!=ExceptSlot&&S.Occupied&&ETTitle::Distance(S.Location,Location)<8) return false;
        return true;
    }
    void Frame(FETTitleState& UI,ETTitle::Geo Place) {UI.Target=Place;UI.HasTarget=true;UI.Rotate=false;}
    void Panel(AETCharacter& P,AETHUD& H,const FString& Kind,const FString& Heading) {
        H.TitleUI.FocusHistory.Add(P.Panel,H.SpokenFocus);
        P.OpenPanel(Kind,Heading,TEXT(""));
    }
}

bool AETCharacter::IsTitleScreen() const
{
    return Panel==TEXT("title")||Panel.StartsWith(TEXT("title-"))||
        (Panel==TEXT("slots")&&SlotOrigin==TEXT("title"));
}
bool AETCharacter::TitleAction(const FString& Id)
{
    if(!IsTitleScreen()) return false;
    if(auto* H=TitleHUD(*this)) return H->HandleTitleAction(*this,Id);
    return false;
}
void AETHUD::RefreshTitleSlots(AETCharacter& P)
{
    auto& UI=TitleUI;UI.Slots.Reset();
    for(int32 Number=1;Number<=10;++Number) {
        FETTitleSlot Entry;Entry.Number=Number;Entry.Name=DisplayName(TEXT(""),Number);Entry.Location=ETTitle::LegacyLocation(Number);
        const FString Key=P.World->SlotName(Number);
        Entry.Occupied=UGameplayStatics::DoesSaveGameExist(Key,0);
        if(Entry.Occupied) {
            const auto* Saved=Cast<UETSave>(UGameplayStatics::LoadGameFromSlot(Key,0));
            Entry.Readable=Saved&&Saved->Schema==1;
            if(Entry.Readable) {
                Entry.Name=DisplayName(Saved->ArchiveName,Number);Entry.Seed=Saved->Seed;Entry.Level=Saved->Level;
                Entry.Minutes=FMath::FloorToInt(Saved->Elapsed/60);Entry.Builds=Saved->Builds.Num();
                ETTitle::Geo Point{Saved->ArchiveLatitude,Saved->ArchiveLongitude};
                if(Saved->HasArchiveLocation&&ETTitle::Valid(Point)) Entry.Location=Point;
                Entry.Summary=FString::Printf(TEXT("Seed %d   /   Level %d   /   %d min"),Entry.Seed,Entry.Level,Entry.Minutes);
            } else Entry.Summary=TEXT("Unreadable save / import or restore a backup");
        } else Entry.Summary=TEXT("Empty slot / begin an expedition");
        // Copies/imports can share world metadata. Give every archive slot a distinct UI pin,
        // without changing the imported checkpoint, seed or file on disk.
        if(Entry.Occupied) {
            const ETTitle::Geo Original=Entry.Location;
            for(int Attempt=0;Attempt<40;++Attempt) {
                bool Overlap=false;for(const auto& Previous:UI.Slots) if(Previous.Occupied&&ETTitle::Distance(Previous.Location,Entry.Location)<8) {Overlap=true;break;}
                if(!Overlap) break;
                Entry.Location={FMath::Clamp(Original.Lat+double((Attempt%5)-2)*11.,-72.,72.),ETTitle::Wrap(Original.Lon+17.*(Attempt+1))};
            }
        }
        UI.Slots.Add(Entry);
    }
    UI.Selected=FMath::Clamp(P.SelectedSlot,1,10);UI.Page=(UI.Selected-1)/5;UI.Loaded=true;
}
void AETHUD::TitleZoom(float Steps){
    auto* P=Cast<AETCharacter>(GetOwningPawn());if(!P||!P->IsTitleScreen())return;
    auto& UI=TitleUI;UI.Zoom=FMath::Clamp(UI.Zoom*FMath::Pow(1.28f,Steps),1.f,4.f);UI.Rotate=false;UI.HasTarget=false;
}
void AETHUD::TitleRotate(float Yaw,float Pitch)
{
    auto* P=Cast<AETCharacter>(GetOwningPawn());if(!P||!P->IsTitleScreen()) return;
    auto& UI=TitleUI;UI.HasTarget=false;UI.Rotate=false;
    UI.Camera.Lon=ETTitle::Wrap(UI.Camera.Lon+Yaw);UI.Camera.Lat=FMath::Clamp(UI.Camera.Lat+Pitch,-80.,80.);
}
void AETHUD::TitleSelectAdjacent(int32 Direction)
{
    auto* P=Cast<AETCharacter>(GetOwningPawn());if(!P||!P->IsTitleScreen()||P->Panel.StartsWith(TEXT("title-text"))) return;
    const int Next=1+(TitleUI.Selected-1+(Direction<0?9:1))%10;
    HandleTitleAction(*P,FString::Printf(TEXT("title-pick-%d"),Next));
}
void AETHUD::TitleSelectCenter()
{
    auto* P=Cast<AETCharacter>(GetOwningPawn());if(!P||!P->IsTitleScreen()) return;
    auto& UI=TitleUI;
    if(P->Panel==TEXT("title-new")) {
        if(PlaceFree(UI,UI.Camera,UI.DraftSlot)) {UI.DraftLocation=UI.Camera;UI.Notice=TEXT("Location selected. Create world when ready.");}
        else UI.Notice=TEXT("Another save is nearby. Move the globe and choose a different location.");
    } else if(UI.Slots.IsValidIndex(UI.Selected-1)) Frame(UI,UI.Slots[UI.Selected-1].Location);
}
bool AETHUD::TitlePointer(FVector2D Pixel,bool Place)
{
    auto& UI=TitleUI;const double Radius=UI.GlobeSize*ETTitle::GlobeRadius*UI.Zoom;
    if(!FBox2D(UI.GlobeOrigin,UI.GlobeOrigin+FVector2D(UI.GlobeSize)).IsInsideOrOn(Pixel))return false;
    const FVector2D Center=UI.GlobeOrigin+FVector2D(UI.GlobeSize*.5f,UI.GlobeSize*.5f);
    ETTitle::Geo Location;
    if(!ETTitle::Unproject((Pixel.X-Center.X)/Radius,(Center.Y-Pixel.Y)/Radius,UI.Camera,Location)) return false;
    if(Place) {
        if(PlaceFree(UI,Location,UI.DraftSlot)) {UI.DraftLocation=Location;UI.Notice=TEXT("Location selected.");}
        else UI.Notice=TEXT("Keep at least eight degrees between save locations.");
    }
    return true;
}
bool AETHUD::HandleTitleAction(AETCharacter& P,const FString& Id)
{
    auto& UI=TitleUI;auto* W=P.World;if(!W||!W->State) return false;
    if(!UI.Loaded) RefreshTitleSlots(P);
    const bool Archive=P.Panel==TEXT("title")||P.Panel==TEXT("slots");
    // These real game destinations retain their existing origin/back behavior.
    if(Id==TEXT("mods")||Id==TEXT("updates")||Id==TEXT("controls")||Id==TEXT("slots")||Id==TEXT("installed-play")||Id==TEXT("portable-play")) {
        UI.FocusHistory.Add(P.Panel,SpokenFocus);
        if(P.Panel.StartsWith(TEXT("title-"))) P.Panel=TEXT("title");
        return false;
    }
    if(P.Panel==TEXT("slots")&&Id.StartsWith(TEXT("slot-"))) {
        P.SlotAction(Id);UI.Loaded=false;return true;
    }
    if(Id==TEXT("title-back")) {
        if(P.Panel==TEXT("title-text")) {Panel(P,*this,TEXT("title-new"),TEXT("New world"));return true;}
        if(P.Panel==TEXT("slots")) {P.SlotAction(TEXT("slot-back"));return true;}
        if(P.Panel==TEXT("title")) {Panel(P,*this,TEXT("title-exit"),TEXT("Exit EARTHtotaled?"));return true;}
        P.ArchiveDraftReady=false;
        Panel(P,*this,TEXT("title"),TEXT("EARTHtotaled"));return true;
    }
    if((Id.StartsWith(TEXT("title-pick-"))||Id.StartsWith(TEXT("title-pin-")))&&Archive&&P.PendingSlotAction.IsEmpty()) {
        const int32 Number=FMath::Clamp(FCString::Atoi(*Id.Mid(Id.StartsWith(TEXT("title-pin-"))?10:11)),1,10);
        UI.Selected=P.SelectedSlot=Number;UI.Page=(Number-1)/5;UI.Notice.Empty();
        SpokenFocus=FName(*FString::Printf(TEXT("title-pick-%d"),Number));
        Frame(UI,UI.Slots[Number-1].Location);return true;
    }
    if(Id==TEXT("title-page")){UI.Page=1-UI.Page;SpokenFocus=NAME_None;return true;}
    if(Id==TEXT("title-spin")){UI.Rotate=!UI.Rotate;UI.HasTarget=false;SaveOptions(UI);return true;}
    if(Id==TEXT("title-frame")){TitleSelectCenter();return true;}
    if(Id==TEXT("title-music")||Id==TEXT("title-music-footer")){UI.MusicMuted=!UI.MusicMuted;SaveOptions(UI);return true;}
    if(Id==TEXT("title-volume-up")||Id==TEXT("title-volume-down")) {
        UI.Volume=FMath::Clamp(UI.Volume+(Id.EndsWith(TEXT("up"))?10:-10),0,100);SaveOptions(UI);return true;
    }
    if(Id==TEXT("title-motion")){UI.ReduceMotion=!UI.ReduceMotion;SaveOptions(UI);return true;}
    if(Id==TEXT("title-controller")) {
        UI.FocusHistory.Add(P.Panel,SpokenFocus);
        if(auto* PC=Cast<AETPlayerController>(P.GetController())) PC->OpenControllerSettings();return true;
    }
    if(Id==TEXT("title-settings")){Panel(P,*this,TEXT("title-settings"),TEXT("Settings"));return true;}
    if(Id==TEXT("title-market")){Panel(P,*this,TEXT("title-market"),TEXT("Materials Exchange"));return true;}
    if(Id==TEXT("title-credits")){Panel(P,*this,TEXT("title-credits"),TEXT("EARTHtotaled"));return true;}
    if(Id==TEXT("title-more")){Panel(P,*this,TEXT("title-more"),TEXT("More options"));return true;}
    if(Id==TEXT("title-files")) {
        const int32 Selected=UI.Selected;P.ArchiveDraftReady=false;P.Panel=TEXT("title");P.Slots();
        P.SelectedSlot=Selected;UI.Loaded=false;return true;
    }
    if(Id==TEXT("quit")){Panel(P,*this,TEXT("title-exit"),TEXT("Exit EARTHtotaled?"));return true;}
    if(Id==TEXT("title-quit-confirm")&&P.Panel==TEXT("title-exit")) {
        if(auto* PC=Cast<APlayerController>(P.GetController())) PC->ConsoleCommand(TEXT("quit"));return true;
    }
    if(Id==TEXT("title-continue")&&Archive) {
        if(UI.Slots.IsValidIndex(UI.Selected-1)&&UI.Slots[UI.Selected-1].Readable) {
            if(TitleMusic) TitleMusic->FadeOut(.35f,0);
            P.TravelSlot(UI.Selected,true);
        } else UI.Notice=TEXT("Choose a readable save, or begin a new world in this slot.");
        return true;
    }
    if(Id==TEXT("title-new")&&Archive) {
        UI.DraftSlot=UI.Selected;
        if(UI.Slots[UI.DraftSlot-1].Occupied) for(const auto& Slot:UI.Slots) if(!Slot.Occupied) {UI.DraftSlot=Slot.Number;break;}
        UI.DraftName=DisplayName(TEXT(""),UI.DraftSlot);UI.DraftSeed=FMath::RandRange(1,999999999);
        UI.DraftExplore=false;UI.DraftLocation=ETTitle::LegacyLocation(UI.DraftSlot);UI.Notice.Empty();
        for(int Try=0;Try<200&&!PlaceFree(UI,UI.DraftLocation,UI.DraftSlot);++Try)
            UI.DraftLocation={FMath::FRandRange(-66.f,66.f),FMath::FRandRange(-180.f,180.f)};
        Frame(UI,UI.DraftLocation);Panel(P,*this,TEXT("title-new"),TEXT("New world"));return true;
    }
    if(P.Panel==TEXT("title-new")) {
        if(Id==TEXT("title-random")) {
            for(int Try=0;Try<200;++Try) {
                ETTitle::Geo At{FMath::FRandRange(-66.f,66.f),FMath::FRandRange(-180.f,180.f)};
                if(PlaceFree(UI,At,UI.DraftSlot)){UI.DraftLocation=At;Frame(UI,At);break;}
            }
            return true;
        }
        if(Id==TEXT("title-seed-random")){UI.DraftSeed=FMath::RandRange(1,999999999);return true;}
        if(Id==TEXT("title-guide")){UI.DraftExplore=!UI.DraftExplore;return true;}
        if(Id==TEXT("title-edit-name")||Id==TEXT("title-edit-seed")) {
            UI.TextKind=Id.EndsWith(TEXT("name"))?TEXT("name"):TEXT("seed");
            UI.TextEdit=UI.TextKind==TEXT("name")?UI.DraftName:FString::FromInt(UI.DraftSeed);
            Panel(P,*this,TEXT("title-text"),UI.TextKind==TEXT("name")?TEXT("Name your world"):TEXT("World seed"));return true;
        }
        if(Id==TEXT("title-create")) {
            if(!PlaceFree(UI,UI.DraftLocation,UI.DraftSlot)){UI.Notice=TEXT("Move this location farther from another save.");return true;}
            P.ArchiveDraftReady=true;P.ArchiveDraftName=DisplayName(UI.DraftName,UI.DraftSlot);P.ArchiveDraftSeed=UI.DraftSeed;
            P.ArchiveDraftExplore=UI.DraftExplore;P.ArchiveDraftLocation={UI.DraftLocation.Lat,UI.DraftLocation.Lon};
            // Reuse the existing backed-up replacement and native level travel path.
            P.Panel=TEXT("title");P.Slots();P.SelectedSlot=UI.DraftSlot;UI.Selected=UI.DraftSlot;
            P.SlotAction(TEXT("slot-new"));UI.Loaded=false;return true;
        }
    }
    if(P.Panel==TEXT("title-text")) {
        if(Id.StartsWith(TEXT("title-char-"))) {
            const FString Character=Id.Mid(11);
            const int Limit=UI.TextKind==TEXT("seed")?9:36;
            if(Character.Len()==1&&UI.TextEdit.Len()<Limit&&
                (UI.TextKind!=TEXT("seed")||FChar::IsDigit(Character[0]))) UI.TextEdit+=Character;
            return true;
        }
        if(Id==TEXT("title-erase")){if(!UI.TextEdit.IsEmpty())UI.TextEdit.LeftChopInline(1);return true;}
        if(Id==TEXT("title-clear")){UI.TextEdit.Empty();return true;}
        if(Id==TEXT("title-space")){if(UI.TextKind==TEXT("name")&&UI.TextEdit.Len()<36) UI.TextEdit+=TEXT(" ");return true;}
        if(Id==TEXT("title-text-done")) {
            if(UI.TextKind==TEXT("name")) UI.DraftName=DisplayName(UI.TextEdit,UI.DraftSlot);
            else UI.DraftSeed=FMath::Clamp(FCString::Atoi(*UI.TextEdit),1,999999999);
            Panel(P,*this,TEXT("title-new"),TEXT("New world"));return true;
        }
    }
    if(Id==TEXT("title-remove")&&Archive&&UI.Slots[UI.Selected-1].Occupied) {
        Panel(P,*this,TEXT("title-remove"),TEXT("Remove selected save?"));return true;
    }
    if(Id==TEXT("title-remove-confirm")&&P.Panel==TEXT("title-remove")) {
        const FString Slot=W->SlotName(UI.Selected);
        // Preserve exact original bytes before deleting, including unreadable future-version saves.
        const FString Backup=Slot+TEXT("-removed-")+FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"))+TEXT("-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        TArray<uint8> Bytes;
        if(UGameplayStatics::LoadDataFromSlot(Bytes,Slot,0)&&UGameplayStatics::SaveDataToSlot(Bytes,Backup,0)&&UGameplayStatics::DeleteGameInSlot(Slot,0)) {
            if(UI.Selected==W->ActiveSlot) W->HadSave=false;
            UI.Notice=TEXT("Save removed. A recovery copy is preserved in SaveGames.");
        } else UI.Notice=TEXT("Could not back up and remove this save. It has been kept.");
        UI.Loaded=false;Panel(P,*this,TEXT("title"),TEXT("EARTHtotaled"));return true;
    }
    return false;
}

void AETHUD::NotifyHitBoxBeginCursorOver(FName Name)
{
    Super::NotifyHitBoxBeginCursorOver(Name);
    if(auto* P=Cast<AETCharacter>(GetOwningPawn());P&&P->IsTitleScreen()&&!ETGamepad::UsingGamepad(*P)) SpokenFocus=Name;
}
void AETHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if(TitleMusic){
        // The mixer owns the short tail while the next world is loading.
        TitleMusic->bAutoDestroy=true;
        if(TitleMusic->IsPlaying())TitleMusic->FadeOut(.4f,0.f);
        else TitleMusic->DestroyComponent();
        TitleMusic=nullptr;
    }
    Super::EndPlay(Reason);
}

bool AETHUD::DrawTitleScreen(AETCharacter* P)
{
    auto& UI=TitleUI;
    if(!P||!P->World||!P->IsTitleContext()) {
        if(UI.MusicActive&&TitleMusic){TitleMusic->FadeOut(.45f,0);UI.MusicActive=false;}
        UI.Active=false;UI.Loaded=false;UI.LastFrame=0;UI.PointerDown=false;
        return false;
    }
    const bool Entered=!UI.Active;UI.Active=true;
    if(!UI.OptionsLoaded) {
        GConfig->GetInt(OptionsSection,TEXT("Volume"),UI.Volume,GGameUserSettingsIni);
        GConfig->GetBool(OptionsSection,TEXT("Muted"),UI.MusicMuted,GGameUserSettingsIni);
        GConfig->GetBool(OptionsSection,TEXT("ReduceMotion"),UI.ReduceMotion,GGameUserSettingsIni);
        GConfig->GetBool(OptionsSection,TEXT("Rotate"),UI.Rotate,GGameUserSettingsIni);
        UI.Volume=FMath::Clamp(UI.Volume,0,100);UI.OptionsLoaded=true;
    }
    if(Entered) {P->SelectedSlot=P->World->ActiveSlot;UI.Loaded=false;}
    if(!UI.Loaded) RefreshTitleSlots(*P);
    if(Entered&&UI.Slots.IsValidIndex(UI.Selected-1)) {
        // Ease toward the selected save, then honor the saved automatic rotation setting.
        UI.Target=UI.Slots[UI.Selected-1].Location;UI.HasTarget=true;
    }
    if(!UI.AssetsTried) {
        UI.AssetsTried=true;
        TitleWordmark=LoadObject<UTexture2D>(nullptr,TEXT("/Game/EARTHtotaled/Title/T_TitleWordmark.T_TitleWordmark"));
        if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/EARTHtotaled/Title/M_TitleGlobe.M_TitleGlobe"))) TitleGlobe=UMaterialInstanceDynamic::Create(Base,this);
        TitleSound=LoadObject<USoundBase>(nullptr,TEXT("/Game/EARTHtotaled/Title/S_TitleOpening.S_TitleOpening"));
        if(TitleSound) {
            TitleMusic=UGameplayStatics::CreateSound2D(this,TitleSound,1.f,1.f,0.f,nullptr,true,false);
            if(TitleMusic) TitleMusic->bIsUISound=true;
        }
    }
    const double Now=FPlatformTime::Seconds();
    const float Delta=UI.LastFrame>0?float(FMath::Clamp(Now-UI.LastFrame,0.,.1)):0;
    UI.LastFrame=Now;
    const float TargetVolume=UI.MusicMuted?0:float(UI.Volume)*.01f*ETMix::Gain(ETMix::Music);
    if(TitleMusic) {
        if(!UI.MusicActive) {TitleMusic->SetVolumeMultiplier(TargetVolume);TitleMusic->FadeIn(3.f,1.f);UI.MusicActive=true;}
        TitleMusic->SetVolumeMultiplier(FMath::FInterpTo(TitleMusic->VolumeMultiplier,TargetVolume,Delta,2.f));
    }
    // Legacy guides/workshops and controller settings share the title audio, but draw their own UI.
    if(!P->IsTitleScreen()) {UI.PointerDown=false;UI.Dragging=false;UI.LastPanel=P->Panel;return false;}
    if(UI.HasTarget) {
        UI.Camera=ETTitle::Approach(UI.Camera,UI.Target,Delta,UI.ReduceMotion);
        if(FMath::Abs(UI.Camera.Lat-UI.Target.Lat)+FMath::Abs(ETTitle::Wrap(UI.Camera.Lon-UI.Target.Lon))<.05) {UI.Camera=UI.Target;UI.HasTarget=false;}
    } else if(UI.Rotate&&!UI.ReduceMotion&&!UI.PointerDown) UI.Camera.Lon=ETTitle::Wrap(UI.Camera.Lon+4.*Delta);
    if(!UI.ReduceMotion) UI.AnimationTime+=Delta;

    const float SW=Canvas->SizeX,SH=Canvas->SizeY;
    // A readable 1280x800 layout, scaled as a unit for 720p, ultrawide and high-DPI displays.
    const float Scale=FMath::Min(SW/1280.f,SH/800.f),OX=(SW-1280*Scale)*.5f,OY=(SH-800*Scale)*.5f;
    const FLinearColor Ink(.78f,.74f,.64f),Muted(.30f,.39f,.37f),Teal(.24f,.66f,.56f),PanelColor(.006f,.014f,.017f,.98f),ButtonColor(.010f,.025f,.029f,.99f);
    auto Rect=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*Scale,OY+Y*Scale,W*Scale,H*Scale);};
    auto Label=[&](const FString& Value,float X,float Y,FLinearColor Color,float Size=1.f){Text(Value,OX+X*Scale,OY+Y*Scale,Color,Size*Scale);};
    auto Fit=[&](FString Value,float Width,float Size=1.f) {
        float TW=0,TH=0;GetTextSize(Value,TW,TH,GEngine->GetSmallFont(),Size);
        if(TW<=Width) return Value;
        while(Value.Len()>1) {Value.LeftChopInline(1);GetTextSize(Value+TEXT("..."),TW,TH,GEngine->GetSmallFont(),Size);if(TW<=Width)break;}
        return Value+TEXT("...");
    };
    auto Action=[&](const FString& Id,const FString& Value,float X,float Y,float Width=360.f,float Height=35.f,bool Enabled=true) {
        const bool Focused=SpokenFocus==FName(*Id);
        Rect(X,Y,Width,Height,Focused?FLinearColor(.020f,.065f,.059f):ButtonColor);
        Rect(X,Y,Focused?3.f:1.f,Height,Focused?Teal:Muted*.35f);
        Label(Fit(Value,Width-22,.98f),X+11,Y+(Height-16)*.5f,Enabled?Ink:Muted,.98f);
        if(Enabled) Choice({OX+X*Scale,OY+Y*Scale},{Width*Scale,Height*Scale},FName(*Id),Value);
    };
    auto Circle=[&](FVector2D Center,float Radius,FLinearColor Color,float Thickness=1.f) {
        for(int N=0;N<48;++N) {
            const float A=2*PI*N/48,B=2*PI*(N+1)/48;
            DrawLine(Center.X+Radius*FMath::Cos(A),Center.Y+Radius*FMath::Sin(A),Center.X+Radius*FMath::Cos(B),Center.Y+Radius*FMath::Sin(B),Color,Thickness);
        }
    };
    DrawRect(FLinearColor(.002f,.004f,.006f),0,0,SW,SH);
    Rect(0,0,1280,800,FLinearColor(.003f,.008f,.011f));
    Rect(24,47,1232,1,Muted*.2f);
    Label(TEXT("PLANETARY OBSERVATION / WORLD ARCHIVE"),30,25,Muted,.83f);
    Label(TEXT("SINGLE PLAYER"),1090,25,Teal,.83f);
    if(TitleWordmark) DrawTexture(TitleWordmark,OX+30*Scale,OY+64*Scale,560*Scale,103.3f*Scale,0,0,1,1,FLinearColor::White);
    else {Label(TEXT("EARTHtotaled"),30,64,Ink,3.5f);Rect(30,135,520,5,Teal);}
    Label(TEXT("THE WORLD IS STILL ALIVE."),36,173,Muted,.82f);

    UI.GlobeSize=558*Scale;UI.GlobeOrigin={OX+632*Scale,OY+137*Scale};
    const FVector2D GlobeCenter=UI.GlobeOrigin+FVector2D(UI.GlobeSize*.5f,UI.GlobeSize*.5f);
    const float Radius=UI.GlobeSize*ETTitle::GlobeRadius*UI.Zoom;
    const FBox2D VisibleGlobe(UI.GlobeOrigin,UI.GlobeOrigin+FVector2D(UI.GlobeSize));
    Circle(GlobeCenter,UI.GlobeSize*.49f,Muted*.33f);
    Circle(GlobeCenter,UI.GlobeSize*.515f,Muted*.16f);
    if(TitleGlobe) {
        TitleGlobe->SetScalarParameterValue(TEXT("CenterLongitude"),float(UI.Camera.Lon));
        TitleGlobe->SetScalarParameterValue(TEXT("CenterLatitude"),float(UI.Camera.Lat));
        TitleGlobe->SetScalarParameterValue(TEXT("AnimationTime"),float(UI.AnimationTime));
        TitleGlobe->SetScalarParameterValue(TEXT("AnimateConflict"),UI.ReduceMotion?0.f:1.f);
        DrawMaterial(TitleGlobe,UI.GlobeOrigin.X,UI.GlobeOrigin.Y,UI.GlobeSize,UI.GlobeSize,.5f-.5f/UI.Zoom,.5f-.5f/UI.Zoom,1.f/UI.Zoom,1.f/UI.Zoom);
    } else {
        Circle(GlobeCenter,Radius,Muted,2*Scale);
        Label(TEXT("Title artwork is not installed."),730,420,Ink,1.f);
    }
    static const FLinearColor ThreatColors[]={{.25f,.83f,.62f},{.95f,.67f,.21f},{.92f,.28f,.19f}};
    if(P->Panel==TEXT("title-new")){
        for(int Lat=-72;Lat<=72;Lat+=9)for(int Lon=-180;Lon<180;Lon+=12){
            const ETTitle::Geo Site{double(Lat),double(Lon)};const auto A=ETTitle::Project(Site,UI.Camera);
            const FVector2D Dot(GlobeCenter.X+Radius*A.X,GlobeCenter.Y-Radius*A.Y);
            if(A.Depth>.12&&VisibleGlobe.IsInsideOrOn(Dot))DrawRect(ThreatColors[ETTitle::Threat(Site)].CopyWithNewOpacity(.68f),Dot.X,Dot.Y,3*Scale,3*Scale);
        }
    }
    const bool Archive=P->Panel==TEXT("title")||P->Panel==TEXT("slots");
    for(const auto& Slot:UI.Slots) {
        if(!Slot.Occupied) continue;
        const auto At=ETTitle::Project(Slot.Location,UI.Camera);if(At.Depth<=.13) continue;
        const FVector2D Pixel(GlobeCenter.X+Radius*At.X,GlobeCenter.Y-Radius*At.Y);
        if(!VisibleGlobe.IsInsideOrOn(Pixel))continue;
        const bool Active=Slot.Number==UI.Selected;
        DrawRect(PanelColor,Pixel.X-13*Scale,Pixel.Y-13*Scale,26*Scale,26*Scale);
        Circle(Pixel,14*Scale,Active?FLinearColor(.61f,.98f,.80f):Teal,Active?3*Scale:Scale);
        Text(FString::FromInt(Slot.Number),Pixel.X-4*Scale,Pixel.Y-7*Scale,Ink,.85f*Scale);
        if(Active) Text(Fit(Slot.Name,180),Pixel.X-80*Scale,Pixel.Y+20*Scale,Ink,.9f*Scale);
        // Hitbox names are unique; globe pins route to the corresponding archive row.
        if(Archive&&P->PendingSlotAction.IsEmpty()) AddHitBox(Pixel-FVector2D(17*Scale,17*Scale),FVector2D(34*Scale,34*Scale),FName(*FString::Printf(TEXT("title-pin-%d"),Slot.Number)),true,10);
    }
    if(P->Panel==TEXT("title-new")) {
        const auto At=ETTitle::Project(UI.DraftLocation,UI.Camera);
        if(At.Depth>0&&VisibleGlobe.IsInsideOrOn({GlobeCenter.X+Radius*At.X,GlobeCenter.Y-Radius*At.Y})) Circle({GlobeCenter.X+Radius*At.X,GlobeCenter.Y-Radius*At.Y},10*Scale,FLinearColor(.96f,.70f,.31f),2*Scale);
        DrawLine(GlobeCenter.X-8*Scale,GlobeCenter.Y,GlobeCenter.X+8*Scale,GlobeCenter.Y,Teal,Scale);
        DrawLine(GlobeCenter.X,GlobeCenter.Y-8*Scale,GlobeCenter.X,GlobeCenter.Y+8*Scale,Teal,Scale);
    }
    const FETTitleSlot* Selected=UI.Slots.IsValidIndex(UI.Selected-1)?&UI.Slots[UI.Selected-1]:nullptr;
    Rect(590,703,650,55,PanelColor);
    Label(P->Panel==TEXT("title-new")?Fit(UI.DraftName,440,1.25f):Selected?Fit(Selected->Name,440,1.25f):TEXT("Select a world"),603,712,Ink,1.25f);
    const ETTitle::Geo DetailLocation=P->Panel==TEXT("title-new")?UI.DraftLocation:Selected?Selected->Location:UI.Camera;
    Label(Coordinate(DetailLocation),603,737,Teal,.82f);
    const int Threat=ETTitle::Threat(DetailLocation);
    const TCHAR* ThreatNames[]={TEXT("Low"),TEXT("Contested"),TEXT("Severe")};
    Label(FString::Printf(TEXT("%s threat   /   %.1fx   Wheel or LT/RT"),ThreatNames[Threat],UI.Zoom),838,737,ThreatColors[Threat],.80f);

    Label(TEXT("SUPERTECH"),635,680,FLinearColor(.22f,.62f,.91f),.8f);
    Label(TEXT("BUG HIVES"),765,680,FLinearColor(.83f,.37f,.14f),.8f);
    Label(TEXT("SAVE LOCATIONS"),897,680,Teal,.8f);

    if(UI.LastPanel!=P->Panel) {
        const FName* Previous=UI.FocusHistory.Find(P->Panel);
        const bool Confirm=P->Panel==TEXT("title-remove")||P->Panel==TEXT("title-exit");
        SpokenFocus=Confirm?FName(TEXT("title-back")):Previous?*Previous:NAME_None;UI.LastPanel=P->Panel;
    }
    const float X=30,Y=208,LW=500;
    Rect(X-10,Y-10,LW+20,536,PanelColor);
    if(P->Panel==TEXT("title")&&!P->InstalledChoice.IsEmpty()) {
        Label(TEXT("CHOOSE YOUR INSTALLED GAME"),X,Y,Teal,1.2f);
        Action(TEXT("installed-play"),TEXT("Play installed ")+P->InstalledChoice,X,Y+58,LW);
        Action(TEXT("portable-play"),TEXT("Play this portable copy"),X,Y+102,LW);
        Action(TEXT("quit"),TEXT("Exit to desktop"),X,Y+146,LW);
    } else if(Archive) {
        Label(P->Panel==TEXT("slots")?TEXT("SURVIVOR SAVES / IMPORT & EXPORT"):TEXT("WORLD ARCHIVE"),X,Y,Teal,1.25f);
        for(int I=UI.Page*5;I<UI.Page*5+5;++I) {
            const auto& S=UI.Slots[I];const float Row=Y+37+(I%5)*58;
            const FString Id=FString::Printf(TEXT("title-pick-%d"),S.Number);
            Rect(X,Row,LW,51,S.Number==UI.Selected?FLinearColor(.017f,.055f,.047f):ButtonColor);
            if(S.Number==UI.Selected)Rect(X,Row,3,51,Teal);
            Label(FString::Printf(TEXT("%02d"),S.Number),X+12,Row+16,Teal,1.f);
            Label(Fit(S.Name,LW-65,1.05f),X+52,Row+7,S.Occupied?Ink:Muted,1.05f);
            Label(Fit(S.Summary,LW-65,.95f),X+52,Row+28,Muted,.95f);
            if(P->PendingSlotAction.IsEmpty())Choice({OX+X*Scale,OY+Row*Scale},{LW*Scale,51*Scale},FName(*Id),S.Name+TEXT(". ")+S.Summary);
        }
        Action(TEXT("title-page"),UI.Page?TEXT("< Slots 01 - 05"):TEXT("Slots 06 - 10 >"),X,Y+333,LW,30);
        if(P->Panel==TEXT("slots")) {
            if(P->PendingSlotAction.IsEmpty()) {
                Action(TEXT("slot-play"),TEXT("Play selected"),X,Y+377,244,34,Selected&&Selected->Readable);
                Action(TEXT("title-new"),TEXT("New survivor"),X+256,Y+377,244);
                Action(TEXT("slot-import"),ETGamepad::UsingGamepad(*P)?TEXT("Import slot transfer"):TEXT("Import file"),X,Y+419,244);
                Action(TEXT("slot-export"),ETGamepad::UsingGamepad(*P)?TEXT("Export slot transfer"):TEXT("Export file"),X+256,Y+419,244,34,Selected&&Selected->Readable);
                Action(TEXT("slot-back"),TEXT("Back"),X,Y+461,LW);
            } else {
                Label(Fit(P->SlotMessage,LW,.92f),X,Y+375,Ink,.92f);
                // Cancel is first; a held confirm never silently replaces another survivor.
                Action(TEXT("slot-cancel"),TEXT("Keep existing survivor"),X,Y+410,LW);
                Action(TEXT("slot-confirm"),TEXT("Back up and replace selected save"),X,Y+454,LW);
            }
            if(!P->SlotMessage.IsEmpty()&&P->PendingSlotAction.IsEmpty())Label(Fit(P->SlotMessage,LW,.8f),X,Y+508,Teal,.8f);
        } else {
            Action(TEXT("title-new"),TEXT("+ New world"),X,Y+377,244);
            Action(TEXT("title-market"),TEXT("Materials Exchange"),X+256,Y+377,244);
            Action(TEXT("title-settings"),TEXT("Settings"),X,Y+420,244);
            Action(TEXT("title-more"),TEXT("More / saves / controls"),X+256,Y+420,244);
            Action(TEXT("title-remove"),TEXT("Remove selected save"),X,Y+463,244,35,Selected&&Selected->Occupied);
            Action(TEXT("quit"),TEXT("Exit"),X+256,Y+463,244);
        }
    } else if(P->Panel==TEXT("title-new")) {
        Label(FString::Printf(TEXT("NEW WORLD / SLOT %02d"),UI.DraftSlot),X,Y,Teal,1.2f);
        Label(TEXT("Click the globe, or rotate with RS and press X."),X,Y+35,Muted,.92f);
        Action(TEXT("title-edit-name"),TEXT("Name: ")+UI.DraftName,X,Y+75,LW,42);
        Action(TEXT("title-edit-seed"),FString::Printf(TEXT("Seed: %d"),UI.DraftSeed),X,Y+130,322,42);
        Action(TEXT("title-seed-random"),TEXT("Random seed"),X+334,Y+130,166,42);
        Label(Coordinate(UI.DraftLocation),X,Y+189,Teal,1.1f);
        Action(TEXT("title-frame"),TEXT("Use globe center / X"),X,Y+225,244);
        Action(TEXT("title-random"),TEXT("Random location"),X+256,Y+225,244);
        Action(TEXT("title-guide"),UI.DraftExplore?TEXT("Explore freely / guidance optional"):TEXT("Guided campaign / follow Kit's trail"),X,Y+275,LW,42);
        Label(TEXT("Choose your Shelter 09 landing. The seed shapes the wilderness."),X,Y+340,Muted,.9f);
        Action(TEXT("title-create"),TEXT("Create world"),X,Y+390,LW,42);
        Action(TEXT("title-back"),TEXT("Back"),X,Y+448,LW);
    } else if(P->Panel==TEXT("title-text")) {
        Label(UI.TextKind==TEXT("name")?TEXT("NAME YOUR WORLD"):TEXT("EDIT WORLD SEED"),X,Y,Teal,1.2f);
        Rect(X,Y+43,LW,42,ButtonColor);Label(Fit(UI.TextEdit+TEXT("_"),LW-20,1.15f),X+10,Y+54,Ink,1.15f);
        const FString Alphabet=UI.TextKind==TEXT("seed")?TEXT("1234567890"):TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_");
        for(int I=0;I<Alphabet.Len();++I) {
            const FString C=Alphabet.Mid(I,1);
            Action(TEXT("title-char-")+C,C,X+(I%10)*50,Y+111+(I/10)*43,44,37);
        }
        Action(TEXT("title-erase"),TEXT("Erase"),X,Y+310,158);
        Action(TEXT("title-clear"),TEXT("Clear"),X+170,Y+310,158);
        Action(TEXT("title-space"),TEXT("Space"),X+340,Y+310,160,35,UI.TextKind==TEXT("name"));
        Action(TEXT("title-text-done"),TEXT("Done"),X,Y+370,LW,42);
        Action(TEXT("title-back"),TEXT("Cancel edit"),X,Y+428,LW);
        Label(TEXT("Select characters with the controller, keyboard arrows or mouse."),X,Y+490,Muted,.82f);
    } else if(P->Panel==TEXT("title-settings")) {
        Label(TEXT("SETTINGS"),X,Y,Teal,1.2f);
        Label(FString::Printf(TEXT("Opening music / %d%%"),UI.Volume),X,Y+48,Ink,1.15f);
        Action(TEXT("title-volume-down"),TEXT("Volume -10%"),X,Y+86,244);
        Action(TEXT("title-volume-up"),TEXT("Volume +10%"),X+256,Y+86,244);
        Action(TEXT("title-music"),UI.MusicMuted?TEXT("Enable opening music"):TEXT("Mute opening music"),X,Y+133,LW);
        Action(TEXT("title-motion"),UI.ReduceMotion?TEXT("Reduced motion / on"):TEXT("Reduced motion / off"),X,Y+186,LW);
        Action(TEXT("title-controller"),TEXT("Xbox controller / sensitivity and controls"),X,Y+239,LW);
        Label(TitleSound?TEXT("Purchased soundtrack / local playback"):TEXT("Opening soundtrack has not been imported."),X,Y+304,TitleSound?Muted:Ink,.98f);
        Label(TEXT("Gameplay music keeps its existing separate settings."),X,Y+338,Muted,.86f);
        Action(TEXT("title-back"),TEXT("Back"),X,Y+402,LW);
    } else if(P->Panel==TEXT("title-more")) {
        Label(TEXT("MORE OPTIONS"),X,Y,Teal,1.2f);
        Action(TEXT("title-files"),TEXT("Survivor saves / import and export"),X,Y+56,LW);
        Action(TEXT("controls"),TEXT("Field guide and controls"),X,Y+104,LW);
        Action(TEXT("mods"),TEXT("Mod workshop"),X,Y+152,LW);
        Action(TEXT("updates"),TEXT("Game updates"),X,Y+200,LW);
        Action(TEXT("title-credits"),TEXT("Credits"),X,Y+248,LW);
        Action(TEXT("title-back"),TEXT("Back"),X,Y+320,LW);
    } else if(P->Panel==TEXT("title-market")) {
        Label(TEXT("MATERIALS EXCHANGE"),X,Y,Teal,1.2f);
        Label(TEXT("OFFLINE / SERVICE NOT CONNECTED"),X,Y+58,Ink,1.1f);
        Label(TEXT("Your worlds are single player."),X,Y+114,Ink,1.05f);
        Label(TEXT("The exchange is the only planned connection between players."),X,Y+152,Muted,.88f);
        Label(TEXT("The exchange will open in a future update."),X,Y+206,Muted,.98f);
        Label(TEXT("Return to your world to keep exploring and building."),X,Y+244,Muted,.9f);
        Action(TEXT("title-back"),TEXT("Back to world archive"),X,Y+334,LW);
    } else if(P->Panel==TEXT("title-credits")) {
        Label(TEXT("EARTHtotaled"),X,Y,Teal,1.55f);
        Label(TEXT("Survive the empty Earth. Build what comes next."),X,Y+52,Ink,1.05f);
        Label(TEXT("The World Archive"),X,Y+113,Muted,.98f);
        Label(TEXT("Earth relief: NOAA ETOPO1."),X,Y+153,Muted,.88f);
        Label(TEXT("Settlements and conflict effects are fictional."),X,Y+188,Muted,.98f);
        Label(TEXT("Opening music: the supplied purchased recording."),X,Y+238,Muted,.92f);
        Action(TEXT("title-back"),TEXT("Back"),X,Y+328,LW);
    } else if(P->Panel==TEXT("title-remove")) {
        Label(TEXT("REMOVE THIS SAVE?"),X,Y,Ink,1.3f);
        Label(Selected?Fit(Selected->Name,LW,1.2f):TEXT("Selected survivor"),X,Y+57,Teal,1.2f);
        Label(TEXT("A recovery copy will be written before removal."),X,Y+113,Muted,.98f);
        Action(TEXT("title-back"),TEXT("Keep my survivor"),X,Y+189,LW,42);
        Action(TEXT("title-remove-confirm"),TEXT("Back up and remove selected save"),X,Y+247,LW,42);
    } else if(P->Panel==TEXT("title-exit")) {
        Label(TEXT("EXIT EARTHtotaled?"),X,Y,Ink,1.3f);
        Action(TEXT("title-back"),TEXT("Keep playing"),X,Y+89,LW,42);
        Action(TEXT("title-quit-confirm"),TEXT("Exit to desktop"),X,Y+147,LW,42);
    }

    // Panel controls come first in controller navigation, before the globe's global controls.
    if(Archive&&P->PendingSlotAction.IsEmpty()&&P->InstalledChoice.IsEmpty())
        Action(TEXT("title-continue"),TEXT("Continue >"),1075,715,150,32,Selected&&Selected->Readable);
    Action(TEXT("title-spin"),UI.Rotate?TEXT("Stop rotation"):TEXT("Rotate globe"),1020,123,180,30);

    // Canvas menus remain live while the game is paused. Mouse motion uses real frame time.
    auto* PC=GetOwningPlayerController();float MouseX=0,MouseY=0;
    if(PC&&PC->GetMousePosition(MouseX,MouseY)) {
        const FVector2D Pointer(MouseX,MouseY);
        const bool Held=PC->IsInputKeyDown(EKeys::LeftMouseButton);
        if(Held&&!UI.PointerDown&&TitlePointer(Pointer,false)) {UI.Dragging=true;UI.PointerMoved=false;UI.PointerOrigin=UI.PointerLast=Pointer;}
        if(Held&&UI.Dragging) {
            if(FVector2D::Distance(Pointer,UI.PointerOrigin)>4*Scale)UI.PointerMoved=true;
            if(UI.PointerMoved) {const auto Move=Pointer-UI.PointerLast;TitleRotate(-Move.X/(Scale*UI.Zoom)*.32f,Move.Y/(Scale*UI.Zoom)*.27f);}
            UI.PointerLast=Pointer;
        }
        if(!Held&&UI.PointerDown&&UI.Dragging) {
            if(!UI.PointerMoved&&P->Panel==TEXT("title-new")) TitlePointer(Pointer,true);
            UI.Dragging=false;
        }
        UI.PointerDown=Held;
    } else {UI.Dragging=false;UI.PointerDown=false;}
    Rect(24,766,1232,1,Muted*.25f);
    Label(ETGamepad::UsingGamepad(*P)?(P->Panel==TEXT("title")&&P->InstalledChoice.IsEmpty()?TEXT("D-pad  Choose     A  Select     B  Back     RS  Globe     LB / RB  Save     Menu  Play / New"):TEXT("D-pad / LS  Choose     A  Select     B  Back     RS  Globe     X  Location")):
        TEXT("Arrows  Choose     Enter  Select     Esc  Back     Drag  Rotate globe     F3  Read aloud"),30,777,Muted,.93f);
    Action(TEXT("title-music-footer"),UI.MusicMuted?TEXT("Play soundtrack"):TEXT("Mute soundtrack"),1090,772,150,22,TitleSound!=nullptr);
    if(!UI.Notice.IsEmpty()) Label(Fit(UI.Notice,1030,.83f),35,749,Teal,.83f);
    if(!TitleWordmark||!TitleGlobe) Label(TEXT("Title art unavailable / run the project's title asset import."),593,93,Ink,.83f);
    if(SpokenFocus.IsNone()||!SpokenChoices.ContainsByPredicate([&](const auto& C){return C.Key==SpokenFocus;})) {
        const FName SelectedId(*FString::Printf(TEXT("title-pick-%d"),UI.Selected));
        SpokenFocus=!P->PendingSlotAction.IsEmpty()?FName(TEXT("slot-cancel")):
            Archive&&SpokenChoices.ContainsByPredicate([&](const auto& C){return C.Key==SelectedId;})?SelectedId:
            SpokenChoices.IsEmpty()?NAME_None:SpokenChoices[0].Key;
    }
    // Keep the existing opt-in packaged startup screenshot check functional.
    static const bool Probe=FParse::Param(FCommandLine::Get(),TEXT("ETTitleProbe"))&&
        (FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir="))||FCString::Strifind(FCommandLine::Get(),TEXT("-saveddirsuffix=ETStartup")));
    if(P->Panel==TEXT("title")&&Probe) {
        static int Frames=0;++Frames;const FString Image=FPaths::ProjectSavedDir()/TEXT("startup-title.png");
        if(Frames==4)FScreenshotRequest::RequestScreenshot(Image,false,false);
        if(Frames>4&&FPaths::FileExists(Image)) {
            FFileHelper::SaveStringToFile(P->InstalledChoice.IsEmpty()?TEXT("title"):P->InstalledChoice,*(FPaths::ProjectSavedDir()/TEXT("startup-title.txt")));
            FPlatformMisc::RequestExit(false);
        }
    }
    return true;
}
