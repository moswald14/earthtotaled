#include "ETPlayerController.h"
#include "ETGame.h"
#include "ETWake.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformTime.h"
#include "Input/Events.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const FKey PadKeys[]={
        EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Top,
        EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,
        EKeys::Gamepad_LeftTrigger,EKeys::Gamepad_RightTrigger,
        EKeys::Gamepad_Special_Left,EKeys::Gamepad_Special_Right,
        EKeys::Gamepad_LeftThumbstick,EKeys::Gamepad_RightThumbstick,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,
        EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right
    };
    const TCHAR* const PadNames[]={TEXT("A"),TEXT("B"),TEXT("X"),TEXT("Y"),TEXT("LB"),TEXT("RB"),TEXT("LT"),TEXT("RT"),TEXT("View"),TEXT("Menu"),TEXT("L3"),TEXT("R3"),TEXT("D-Up"),TEXT("D-Down"),TEXT("D-Left"),TEXT("D-Right")};
    const TCHAR* const ActionNames[]={TEXT("Jump / brake / climb"),TEXT("Crouch / descend"),TEXT("Interact / exit vehicle"),TEXT("Next weapon / piece"),TEXT("Field tools"),TEXT("Reload / rotate / engine"),TEXT("Aim / survey"),TEXT("Fire / use tool"),TEXT("Inventory"),TEXT("Pause"),TEXT("Sprint"),TEXT("Flashlight"),TEXT("Map"),TEXT("Journal"),TEXT("Medkit"),TEXT("Water")};
    int KeyIndex(FKey Key)
    {
        for(int I=0;I<UE_ARRAY_COUNT(PadKeys);++I)if(PadKeys[I]==Key)return I;
        return INDEX_NONE;
    }
    bool AxisKey(FKey Key)
    {
        return Key==EKeys::Gamepad_LeftX||Key==EKeys::Gamepad_LeftY||
            Key==EKeys::Gamepad_RightX||Key==EKeys::Gamepad_RightY;
    }
}

// Observe device changes without consuming any input. Mouse/keyboard and the
// focused map widget keep their existing handling. Raw axes are also observed
// because Slate may consume stick-navigation events before the input component.
class FETInputObserver final : public IInputProcessor
{
public:
    explicit FETInputObserver(AETPlayerController* InOwner):Owner(InOwner){}
    virtual void Tick(const float,FSlateApplication&,TSharedRef<ICursor>) override {}
    virtual const TCHAR* GetDebugName() const override {return TEXT("EARTHtotaled input hints");}
    virtual bool HandleKeyDownEvent(FSlateApplication&,const FKeyEvent& E) override
    {
        if(auto* PC=Owner.Get()){
            if(PC->RoutePadEvent(E.GetKey(),true,E.IsRepeat(),E.GetInputDeviceId()))return true;
            if(!E.IsRepeat())PC->NoteInput(E.GetKey(),E.GetInputDeviceId());
        }
        return false;
    }
    virtual bool HandleKeyUpEvent(FSlateApplication&,const FKeyEvent& E) override
    {
        auto* PC=Owner.Get();
        return PC&&PC->RoutePadEvent(E.GetKey(),false,false,E.GetInputDeviceId());
    }
    virtual bool HandleAnalogInputEvent(FSlateApplication&,const FAnalogInputEvent& E) override
    {
        if(auto* PC=Owner.Get())PC->NoteInput(E.GetKey(),E.GetInputDeviceId(),E.GetAnalogValue());
        return false;
    }
    virtual bool HandleMouseButtonDownEvent(FSlateApplication&,const FPointerEvent& E) override
    {
        if(auto* PC=Owner.Get())PC->NoteInput(E.GetEffectingButton(),E.GetInputDeviceId());
        return false;
    }
    virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&,const FPointerEvent& E,const FPointerEvent*) override {
        auto* PC=Owner.Get();auto* P=PC?Cast<AETCharacter>(PC->GetPawn()):nullptr;
        if(!P||!P->IsTitleScreen()||P->Panel.StartsWith(TEXT("title-text")))return false;
        if(auto* H=Cast<AETHUD>(PC->GetHUD())){H->TitleZoom(E.GetWheelDelta());PC->NoteInput(EKeys::MouseWheelAxis,E.GetInputDeviceId());return true;}
        return false;
    }
    virtual bool HandleMouseMoveEvent(FSlateApplication&,const FPointerEvent& E) override
    {
        if(E.GetCursorDelta().SizeSquared()>4.)
            if(auto* PC=Owner.Get())PC->NoteInput(EKeys::MouseX,E.GetInputDeviceId());
        return false;
    }
private:
    TWeakObjectPtr<AETPlayerController> Owner;
};

AETPlayerController::AETPlayerController()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bTickEvenWhenPaused=true;
    bShouldPerformFullTickWhenPaused=true;
}

void StartArchiveTrial();
void ETStartLivingRun();

void AETPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    if(const TCHAR* Pad=GetWorld()->URL.GetOption(TEXT("ETPad="),nullptr)){
        ActiveGamepad=FInputDeviceId::CreateFromInternalId(FCString::Atoi(Pad));
        bUsingGamepad=true;LastDeviceChange=FPlatformTime::Seconds();
    }
    StartArchiveTrial();ETStartLivingRun();
    bool ValidLayout=GameplayLayout.Num()==UE_ARRAY_COUNT(PadKeys);
    for(int32 Action=0;ValidLayout&&Action<UE_ARRAY_COUNT(PadKeys);++Action)
        ValidLayout=GameplayLayout.Contains(Action);
    if(!ValidLayout){GameplayLayout.Reset();for(int32 Action=0;Action<UE_ARRAY_COUNT(PadKeys);++Action)GameplayLayout.Add(Action);}
    GamepadLookSpeed=FMath::Clamp(GamepadLookSpeed,40.f,240.f);
    GamepadDeadZone=FMath::Clamp(GamepadDeadZone,.08f,.4f);
    ConnectionHandle=IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(
        this,&AETPlayerController::DeviceConnectionChanged);
    if(FSlateApplication::IsInitialized()){
        InputObserver=MakeShared<FETInputObserver>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(InputObserver);
    }
    LastUITick=FPlatformTime::Seconds();
}

void AETPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseHeldInput(true);
    if(ConnectionHandle.IsValid())
        IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(ConnectionHandle);
    ConnectionHandle.Reset();
    if(InputObserver.IsValid()&&FSlateApplication::IsInitialized())
        FSlateApplication::Get().UnregisterInputPreProcessor(InputObserver);
    InputObserver.Reset();
    Super::EndPlay(Reason);
}

void AETPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if(!InputComponent)return;
    if(PlayerInput){
        FInputAxisProperties Axis;
        Axis.DeadZone=0;Axis.Sensitivity=1;Axis.Exponent=1;Axis.bInvert=false;
        for(const FKey Key:{EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY,EKeys::Gamepad_RightX,EKeys::Gamepad_RightY})
            PlayerInput->SetAxisProperties(Key,Axis);
    }
    for(const FKey Key:PadKeys){
        InputComponent->BindKey(Key,IE_Pressed,this,&AETPlayerController::PadPressed).bExecuteWhenPaused=true;
        InputComponent->BindKey(Key,IE_Released,this,&AETPlayerController::PadReleased).bExecuteWhenPaused=true;
    }
    InputComponent->BindAxisKey(EKeys::Gamepad_LeftX,this,&AETPlayerController::MoveX).bExecuteWhenPaused=true;
    InputComponent->BindAxisKey(EKeys::Gamepad_LeftY,this,&AETPlayerController::MoveY).bExecuteWhenPaused=true;
    InputComponent->BindAxisKey(EKeys::Gamepad_RightX,this,&AETPlayerController::LookX).bExecuteWhenPaused=true;
    InputComponent->BindAxisKey(EKeys::Gamepad_RightY,this,&AETPlayerController::LookY).bExecuteWhenPaused=true;
}

AETCharacter* AETPlayerController::Survivor() const {return Cast<AETCharacter>(GetPawn());}
FVector2D AETPlayerController::ViewportSize() const
{
    int32 Width=1280,Height=720;GetViewportSize(Width,Height);
    return FVector2D(FMath::Max(1,Width),FMath::Max(1,Height));
}
void AETPlayerController::MoveX(float Value){if(auto* P=Survivor();!P||P->Panel!=TEXT("map"))MoveStick.X=Value;}
void AETPlayerController::MoveY(float Value){if(auto* P=Survivor();!P||P->Panel!=TEXT("map"))MoveStick.Y=Value;}
void AETPlayerController::LookX(float Value){if(auto* P=Survivor();!P||P->Panel!=TEXT("map"))LookStick.X=Value;}
void AETPlayerController::LookY(float Value){if(auto* P=Survivor();!P||P->Panel!=TEXT("map"))LookStick.Y=Value;}

void AETPlayerController::NoteInput(FKey Key,FInputDeviceId Device,float Amount)
{
    if(!IsLocalController()||(FSlateApplication::IsInitialized()&&!FSlateApplication::Get().IsActive()))return;
    if(Device.IsValid()){
        const auto User=IPlatformInputDeviceMapper::Get().GetUserForInputDevice(Device);
        if(User.IsValid()&&User!=GetPlatformUserId())return;
    }
    if(Key.IsGamepadKey()){
        if(Key==EKeys::Gamepad_LeftX)MoveStick.X=Amount;
        else if(Key==EKeys::Gamepad_LeftY)MoveStick.Y=Amount;
        else if(Key==EKeys::Gamepad_RightX)LookStick.X=Amount;
        else if(Key==EKeys::Gamepad_RightY)LookStick.Y=Amount;
        else if(Key==EKeys::Gamepad_LeftTriggerAxis)LeftTriggerValue=Amount;
        else if(Key==EKeys::Gamepad_RightTriggerAxis)RightTriggerValue=Amount;
        if(AxisKey(Key)&&FMath::Abs(Amount)<=GamepadDeadZone+.025f)return;
        if((Key==EKeys::Gamepad_LeftTriggerAxis||Key==EKeys::Gamepad_RightTriggerAxis)&&Amount<.15f)return;
        if(Device.IsValid())ActiveGamepad=Device;
    }
    const bool Pad=Key.IsGamepadKey();
    const double Now=FPlatformTime::Seconds();
    // A mouse reposition generated while changing capture must not immediately
    // undo a real gamepad action. Actual keys/clicks always take precedence.
    if(!Pad&&Key==EKeys::MouseX&&Now-LastDeviceChange<.25)return;
    bControllerDisconnected=false;
    if(Pad==bUsingGamepad)return;
    bUsingGamepad=Pad;LastDeviceChange=Now;
    if(auto* P=Survivor())bShowMouseCursor=!P->Panel.IsEmpty()&&!Pad;
}

bool AETPlayerController::RoutePadEvent(FKey Key,bool Pressed,bool Repeat,FInputDeviceId Device)
{
    auto* P=Survivor();
    if(!IsLocalController()||!P||!P->World||P->Panel.IsEmpty()||KeyIndex(Key)==INDEX_NONE)return false;
    if(!FSlateApplication::Get().IsActive()||!GEngine||!GEngine->GameViewport)return false;
    auto GameWindow=GEngine->GameViewport->GetWindow();
    if(GameWindow.IsValid()&&FSlateApplication::Get().GetActiveTopLevelWindow()!=GameWindow)return false;
    if(Device.IsValid()){
        const auto User=IPlatformInputDeviceMapper::Get().GetUserForInputDevice(Device);
        if(User.IsValid()&&User!=GetPlatformUserId())return false;
    }
    if(!Repeat){NoteInput(Key,Device);if(Pressed)PadPressed(Key);else PadReleased(Key);}
    return true;
}

FString AETPlayerController::ControllerTravelOption() const
{
    if(!bUsingGamepad)return {};
    const auto Device=ActiveGamepad.IsValid()?ActiveGamepad:IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
    return FString::Printf(TEXT("?ETPad=%d"),Device.GetId());
}

FString AETPlayerController::BindingLabel(int32 Action) const
{
    const int32 Physical=GameplayLayout.Find(Action);
    return Physical!=INDEX_NONE ? FString::Printf(TEXT("%s   /   %s"),PadNames[Physical],ActionNames[Action]) : FString();
}
FString AETPlayerController::GameplayHint(const FString& Message) const
{
    FString Out;
    for(int32 Start=0;Start<Message.Len();){
        if(!FChar::IsAlnum(Message[Start])){Out.AppendChar(Message[Start++]);continue;}
        int32 End=Start+1;
        while(End<Message.Len()&&(FChar::IsAlnum(Message[End])||Message[End]==TEXT('-')))++End;
        FString Word=Message.Mid(Start,End-Start);
        for(int32 I=0;I<UE_ARRAY_COUNT(PadNames);++I)if(Word.Equals(PadNames[I],ESearchCase::CaseSensitive)){
            const int32 Physical=GameplayLayout.Find(I);
            if(Physical!=INDEX_NONE)Word=PadNames[Physical];
            break;
        }
        Out+=Word;Start=End;
    }
    return Out;
}

void AETPlayerController::ReleaseHeldInput(bool ResetButtons)
{
    if(auto* P=Survivor()){
        P->Firing=P->Aiming=P->Sprinting=false;
        P->JumpRelease();P->ReleaseLoot();
        P->DriveAxis=P->SteerAxis=0;
        P->GetCharacterMovement()->StopMovementImmediately();
    }
    if(ResetButtons){Buttons.Reset();MoveStick=LookStick=FVector2D::ZeroVector;LeftTriggerValue=RightTriggerValue=0;bRequirePadNeutral=true;}
    else Buttons.Transition();
    bMoveNeedsNeutral=bLookNeedsNeutral=true;
    NavigationRepeat.Reset();
}

void AETPlayerController::NotifyPanelChanged()
{
    auto* P=Survivor();if(!P||P->Panel==LastPanel)return;
    if(P->Panel!=TEXT("gamepad-settings")){EditingLayout=false;AwaitingBinding=INDEX_NONE;}
    LastPanel=P->Panel;
    ReleaseHeldInput();
    bShowMouseCursor=!P->Panel.IsEmpty()&&!bUsingGamepad;
    LastUITick=FPlatformTime::Seconds();
}

void AETPlayerController::EnsureMenuFocus()
{
    auto* P=Survivor();auto* H=Cast<AETHUD>(GetHUD());
    if(!P||!H||P->Panel.IsEmpty()||H->SpokenPanel!=P->Panel||H->SpokenChoices.IsEmpty())return;
    if(!H->SpokenChoices.ContainsByPredicate([&](const auto& Choice){return Choice.Key==H->SpokenFocus;}))
        H->SpokenFocus=H->SpokenChoices[0].Key;
}

void AETPlayerController::Navigate(int Step)
{
    auto* P=Survivor();if(!P||P->Panel.IsEmpty()||P->Panel==TEXT("map"))return;
    EnsureMenuFocus();
    auto* H=Cast<AETHUD>(GetHUD());
    if(!H)return;
    const auto* Origin=H->ChoiceCenters.Find(H->SpokenFocus);
    const bool Horizontal=FMath::Abs(Step)==2;
    const FVector2D Axis=Horizontal?FVector2D(FMath::Sign(Step),0):FVector2D(0,FMath::Sign(Step));
    const TPair<FName,FString>* Best=nullptr;
    double Score=TNumericLimits<double>::Max();
    if(Origin)for(const auto& Choice:H->SpokenChoices){
        const auto* Point=H->ChoiceCenters.Find(Choice.Key);if(!Point)continue;
        const FVector2D D=*Point-*Origin;
        const double Forward=FVector2D::DotProduct(D,Axis);
        if(Forward<1.)continue;
        const double Across=FMath::Abs(Horizontal?D.Y:D.X);
        const double Cost=Forward+Across*2.5+Across*Across/Forward;
        if(Cost<Score){Score=Cost;Best=&Choice;}
    }
    if(Best){H->SpokenFocus=Best->Key;P->World->StopDialogue();P->World->QueueWords(TEXT("Suit"),Best->Value);}
    else if(Step<0)P->PreviousChoice();else P->NextChoice();
}

void AETPlayerController::PadPressed(FKey Key)
{
    auto* P=Survivor();if(!P||!P->World||!P->World->State||!IsLocalController())return;
    NotifyPanelChanged();
    const int Index=KeyIndex(Key);
    if(Index==INDEX_NONE||!Buttons.Press(unsigned(Index)))return;
    NoteInput(Key,ActiveGamepad);
    if(bRequirePadNeutral)return;
    if(P->Panel==TEXT("gamepad-settings")&&AwaitingBinding!=INDEX_NONE){
        const int32 Old=GameplayLayout.Find(AwaitingBinding);
        if(GameplayLayout.IsValidIndex(Old)){GameplayLayout.Swap(Old,Index);SaveConfig();}
        AwaitingBinding=INDEX_NONE;Buttons.Transition();return;
    }
    EnsureMenuFocus();
    if(P->Panel==TEXT("map")){MapButton(Key);return;}
    if(!P->Panel.IsEmpty()){
        if(P->IsTitleScreen()&&(Key==EKeys::Gamepad_LeftTrigger||Key==EKeys::Gamepad_RightTrigger)){
            if(auto* H=Cast<AETHUD>(GetHUD()))H->TitleZoom(Key==EKeys::Gamepad_RightTrigger?1.f:-1.f);return;
        }
        if(Key==EKeys::Gamepad_Special_Right&&P->Panel==TEXT("title")&&P->InstalledChoice.IsEmpty()){
            if(auto* H=Cast<AETHUD>(GetHUD());H&&H->TitleUI.Slots.IsValidIndex(H->TitleUI.Selected-1)){
                P->Action(H->TitleUI.Slots[H->TitleUI.Selected-1].Occupied?TEXT("title-continue"):TEXT("title-new"));
                return;
            }
        }
        if(Key==EKeys::Gamepad_FaceButton_Bottom)P->UseChoice();
        else if(Key==EKeys::Gamepad_FaceButton_Right||Key==EKeys::Gamepad_Special_Right)P->Pause();
        else if(Key==EKeys::Gamepad_FaceButton_Top)P->HearContext();
        else if(Key==EKeys::Gamepad_Special_Left){if(!P->IsTitleScreen())P->ClosePanel();}
        else if(Key==EKeys::Gamepad_FaceButton_Left){
            if(P->Panel==TEXT("inventory"))HandleMenuAction(TEXT("pad-favorite-focus"));
            else if(P->IsTitleScreen())if(auto* H=Cast<AETHUD>(GetHUD()))H->TitleSelectCenter();
        }
        else if(Key==EKeys::Gamepad_LeftShoulder||Key==EKeys::Gamepad_RightShoulder){
            const int Step=Key==EKeys::Gamepad_LeftShoulder?-1:1;
            if(P->IsTitleScreen()) {if(auto* H=Cast<AETHUD>(GetHUD()))H->TitleSelectAdjacent(Step);}
            else if(Step<0)P->PreviousChoice();else P->NextChoice();
        }
        else if(Key==EKeys::Gamepad_DPad_Up||Key==EKeys::Gamepad_DPad_Left||
                Key==EKeys::Gamepad_DPad_Down||Key==EKeys::Gamepad_DPad_Right){
            const int Step=Key==EKeys::Gamepad_DPad_Left?-2:Key==EKeys::Gamepad_DPad_Right?2:Key==EKeys::Gamepad_DPad_Up?-1:1;
            if(NavigationRepeat.Step(Step,FPlatformTime::Seconds()))Navigate(Step);
        }
        return;
    }
    if(P->World->State->Health<=0||UGameplayStatics::IsGamePaused(this))return;
    if(!GameplayLayout.IsValidIndex(Index))return;
    Key=PadKeys[GameplayLayout[Index]];
    if(Key==EKeys::Gamepad_FaceButton_Bottom)P->JumpPress();
    else if(Key==EKeys::Gamepad_FaceButton_Right){if(P->Building)P->StopBuilding();else P->CrouchLoot();}
    else if(Key==EKeys::Gamepad_FaceButton_Left)P->Interact();
    else if(Key==EKeys::Gamepad_FaceButton_Top)P->NextWeapon();
    else if(Key==EKeys::Gamepad_RightTrigger)P->FireStart();
    else if(Key==EKeys::Gamepad_LeftTrigger){
        if(P->Ride()||(ETWake::BugPack(*P)&&!P->Building))return;
        if(P->Building||P->Borer)P->AimStart();
        else {const bool Previous=P->Aiming;P->AimStart();if(!bToggleGamepadAim)P->Aiming=true;else P->Aiming=!Previous;}
    }
    else if(P->Scoped()&&P->Aiming&&(Key==EKeys::Gamepad_RightShoulder||Key==EKeys::Gamepad_LeftShoulder))P->CycleWeapon(Key==EKeys::Gamepad_RightShoulder?1:-1);
    else if(Key==EKeys::Gamepad_RightShoulder)P->TurnTool();
    else if(Key==EKeys::Gamepad_LeftShoulder)OpenUtilities();
    else if(Key==EKeys::Gamepad_Special_Left)P->Inventory();
    else if(Key==EKeys::Gamepad_Special_Right)P->Pause();
    else if(Key==EKeys::Gamepad_LeftThumbstick)P->Sprinting=!P->Sprinting;
    else if(Key==EKeys::Gamepad_RightThumbstick)P->ToggleLight();
    else if(Key==EKeys::Gamepad_DPad_Up)P->ToggleMap();
    else if(Key==EKeys::Gamepad_DPad_Down)P->Journal();
    else if(Key==EKeys::Gamepad_DPad_Left)P->Heal();
    else if(Key==EKeys::Gamepad_DPad_Right)P->Drink();
}

void AETPlayerController::RouteMapGamepadKey(FKey Key,bool Pressed)
{
    // The focused Slate atlas consumes its own events, so route exactly once.
    if(Pressed)PadPressed(Key);else PadReleased(Key);
}

void AETPlayerController::PadReleased(FKey Key)
{
    const int Index=KeyIndex(Key);if(Index!=INDEX_NONE)Buttons.Release(unsigned(Index));
    auto* P=Survivor();if(!P||!P->Panel.IsEmpty()||!GameplayLayout.IsValidIndex(Index))return;
    Key=PadKeys[GameplayLayout[Index]];
    if(Key==EKeys::Gamepad_FaceButton_Bottom)P->JumpRelease();
    else if(Key==EKeys::Gamepad_FaceButton_Right)P->ReleaseLoot();
    else if(Key==EKeys::Gamepad_RightTrigger)P->FireStop();
    else if(Key==EKeys::Gamepad_LeftTrigger){if(!bToggleGamepadAim||P->Borer)P->Aiming=false;}
}

void AETPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if(!IsLocalController())return;
    auto* P=Survivor();if(!P||!P->World||!P->World->State)return;
    const bool Active=!FSlateApplication::IsInitialized()||FSlateApplication::Get().IsActive();
    if(!Active){if(bWindowWasActive)ReleaseHeldInput(true);bWindowWasActive=false;return;}
    bWindowWasActive=true;
    NotifyPanelChanged();
    const double Now=FPlatformTime::Seconds();
    const float UIDelta=FMath::Clamp(float(Now-LastUITick),0.f,.1f);LastUITick=Now;
    if(bRequirePadNeutral){
        if(Buttons.Held||MoveStick.SizeSquared()>FMath::Square(GamepadDeadZone)||
            LookStick.SizeSquared()>FMath::Square(GamepadDeadZone)||
            LeftTriggerValue>.1f||RightTriggerValue>.1f)return;
        bRequirePadNeutral=false;
    }
    auto Move=ETControllerMath::Radial(float(MoveStick.X),float(MoveStick.Y),GamepadDeadZone);
    auto Look=ETControllerMath::Radial(float(LookStick.X),float(LookStick.Y),GamepadDeadZone);
    if(!ETControllerMath::NeutralReady(bMoveNeedsNeutral,float(MoveStick.X),float(MoveStick.Y),GamepadDeadZone))Move={};
    if(!ETControllerMath::NeutralReady(bLookNeedsNeutral,float(LookStick.X),float(LookStick.Y),GamepadDeadZone))Look={};
    if(!P->Panel.IsEmpty()){
        EnsureMenuFocus();
        if(P->Panel==TEXT("map")){
            const auto Chart=ETNav::Atlas(ViewportSize(),P->MapCenter,P->MapSpan);
            P->PanMap(FVector2D(-Move.X,Move.Y)*Chart.Size.Y*.75*UIDelta,Chart);
            return;
        }
        int Direction=FMath::Abs(Move.Y)>.5f?(Move.Y>0?-1:1):FMath::Abs(Move.X)>.5f?(Move.X>0?2:-2):0;
        const auto Held=Buttons.Held&~Buttons.Blocked;
        if(Held&(1u<<12))Direction=-1;
        else if(Held&(1u<<13))Direction=1;
        else if(Held&(1u<<14))Direction=-2;
        else if(Held&(1u<<15))Direction=2;
        if(const int Step=NavigationRepeat.Step(Direction,Now))Navigate(Step);
        if(P->IsTitleScreen()&&(Look.X||Look.Y))if(auto* H=Cast<AETHUD>(GetHUD()))
            H->TitleRotate(ETControllerMath::LookDegrees(Look.X,65,UIDelta)/H->TitleUI.Zoom,ETControllerMath::LookDegrees(Look.Y,45,UIDelta)/H->TitleUI.Zoom);
        return;
    }
    NavigationRepeat.Reset();
    if(P->World->State->Health<=0||UGameplayStatics::IsGamePaused(this))return;
    // Vehicles retain these axes. Centering the active stick must release throttle and steering.
    const bool PadDriving=bUsingGamepad&&(P->Ride()||P->Cycling());
    if(PadDriving||!FMath::IsNearlyZero(Move.Y))P->Forward(Move.Y);
    if(PadDriving||!FMath::IsNearlyZero(Move.X))P->Right(Move.X);
    if(!IsLookInputIgnored()&&(Look.X||Look.Y)){
        const float SightGain=FMath::Lerp(1.f,P->World->State->SightSensitivity*.01f,P->SightBlend);
        auto Rotation=GetControlRotation();
        Rotation.Yaw+=ETControllerMath::LookDegrees(Look.X,GamepadLookSpeed*SightGain,DeltaTime);
        Rotation.Pitch=FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch)+
            ETControllerMath::LookDegrees(Look.Y,GamepadLookSpeed*.75f*SightGain*(bInvertGamepadY?-1.f:1.f),DeltaTime),-85.f,85.f);
        SetControlRotation(Rotation);
    }
}

void AETPlayerController::MapButton(FKey Key)
{
    auto* P=Survivor();if(!P)return;
    const auto Size=ViewportSize();const auto Chart=ETNav::Atlas(Size,P->MapCenter,P->MapSpan);
    if(Key==EKeys::Gamepad_FaceButton_Right||Key==EKeys::Gamepad_Special_Left||Key==EKeys::Gamepad_Special_Right){P->ClosePanel();return;}
    if(Key==EKeys::Gamepad_FaceButton_Bottom)P->UseMapPoint(Chart.Position+Chart.Size*.5,Chart,true);
    else if(Key==EKeys::Gamepad_FaceButton_Left)P->MapCommand(EKeys::Delete,Size);
    else if(Key==EKeys::Gamepad_FaceButton_Top)P->MapCommand(EKeys::Home,Size);
    else if(Key==EKeys::Gamepad_LeftShoulder||Key==EKeys::Gamepad_LeftTrigger)P->MapCommand(EKeys::Subtract,Size);
    else if(Key==EKeys::Gamepad_RightShoulder||Key==EKeys::Gamepad_RightTrigger)P->MapCommand(EKeys::Add,Size);
    else if(Key==EKeys::Gamepad_DPad_Left)P->MapCommand(EKeys::C,Size);
    else if(Key==EKeys::Gamepad_DPad_Right)P->MapCommand(EKeys::R,Size);
    else if(Key==EKeys::Gamepad_DPad_Up)P->MapCommand(EKeys::L,Size);
    else if(Key==EKeys::Gamepad_RightThumbstick)P->MapCommand(EKeys::H,Size);
    else if(Key==EKeys::Gamepad_DPad_Down)P->HearContext();
}

void AETPlayerController::DeviceConnectionChanged(EInputDeviceConnectionState State,FPlatformUserId User,FInputDeviceId Device)
{
    if(!IsLocalController()||User!=GetPlatformUserId()||!ActiveGamepad.IsValid()||Device!=ActiveGamepad)return;
    if(State!=EInputDeviceConnectionState::Disconnected)return; // Reconnection never resumes the game.
    const bool WasActive=bUsingGamepad;
    ReleaseHeldInput(true);
    bControllerDisconnected=WasActive;
    if(auto* P=Survivor())if(WasActive&&P->World&&P->Panel.IsEmpty()){
        if(GetNetMode()==NM_Standalone)P->Pause();
        P->World->Say(TEXT("Controller disconnected. Reconnect, then resume, or use keyboard and mouse."));
    }
}

void AETPlayerController::OpenUtilities()
{
    auto* P=Survivor();if(!P||!P->World)return;
    if(P->Panel==TEXT("gamepad")){P->ClosePanel();return;}
    if(!P->Panel.IsEmpty()&&P->Panel!=TEXT("pause"))return;
    UtilityOrigin=P->Panel;
    P->OpenPanel(TEXT("gamepad"),TEXT("FIELD TOOLS"),TEXT("Choose an action. D-pad or left stick selects. A uses it. B returns."));
}

void AETPlayerController::OpenControllerSettings()
{
    auto* P=Survivor();if(!P||!P->World)return;
    EditingLayout=false;AwaitingBinding=INDEX_NONE;SettingsOrigin=P->Panel;
    P->OpenPanel(TEXT("gamepad-settings"),TEXT("XBOX CONTROLLER"),TEXT("Adjust stick speed, drift filtering and aiming. Settings are saved on this PC."));
}

void AETPlayerController::OpenControllerHelp()
{
    auto* P=Survivor();if(!P||!P->World)return;
    HelpOrigin=P->Panel;
    P->OpenPanel(TEXT("gamepad-help"),TEXT("XBOX CONTROLS"),
        TEXT("Left stick moves; click to toggle sprint. Right stick looks; click for flashlight. "
             "Right trigger fires or uses your tool. Left trigger aims or surveys. "
             "A jumps; hold again in the air for jet thrust. B crouches and gathers loose loot; hold to widen the sweep. "
             "X interacts. Y changes weapon or building piece. Right bumper reloads, rotates a building, or changes cutter. "
             "Left bumper opens field tools. View opens your pack. Menu pauses. "
             "D-pad up opens the map; down opens your journal; left heals; right drinks. "
             "Menus use D-pad or left stick to choose, A to select, B to return, and Y to read. "
             "On the globe, right stick rotates Earth, bumpers change pins, and X selects or frames the center. "
             "On the map, left stick pans, bumpers zoom, A places a pin, X removes it, Y centers the map, and clicking the right stick opens rail command. "
             "In vehicles, left stick drives or controls throttle and steering; right bumper starts the engine. "
             "In a car, A brakes; hold B and pull left stick back to reverse. In a plane, A climbs and B descends. "
             "X exits when stopped and on the ground."));
}

bool AETPlayerController::HandleMenuAction(const FString& Id)
{
    auto* P=Survivor();if(!P||!P->World)return false;
    if(Id==TEXT("pad-settings")){OpenControllerSettings();return true;}
    if(Id==TEXT("pad-guide")){OpenControllerHelp();return true;}
    if(P->Panel==TEXT("gamepad-help")){
        if(Id==TEXT("pad-back")||Id==TEXT("resume")){
            const FString Origin=HelpOrigin;HelpOrigin.Empty();P->Panel.Empty();
            if(Origin==TEXT("gamepad-settings"))
                P->OpenPanel(TEXT("gamepad-settings"),TEXT("XBOX CONTROLLER"),TEXT("Adjust stick speed, drift filtering and aiming. Settings are saved on this PC."));
            else if(Origin==TEXT("gamepad"))
                P->OpenPanel(TEXT("gamepad"),TEXT("FIELD TOOLS"),TEXT("Choose an action. D-pad or left stick selects. A uses it. B returns."));
            else if(Origin.StartsWith(TEXT("title")))P->OpenPanel(Origin,TEXT("EARTHtotaled"),TEXT(""));else P->Pause();
            return true;
        }
        return false;
    }
    if(P->Panel==TEXT("gamepad-settings")){
        if(Id==TEXT("pad-remap")){EditingLayout=true;return true;}
        if(Id.StartsWith(TEXT("pad-bind-"))&&EditingLayout){
            const int32 Action=FCString::Atoi(*Id.Mid(9));
            if(GameplayLayout.Contains(Action))AwaitingBinding=Action;
            return true;
        }
        if(EditingLayout&&(Id==TEXT("pad-back")||Id==TEXT("resume"))){
            EditingLayout=false;AwaitingBinding=INDEX_NONE;return true;
        }
        if(Id==TEXT("pad-back")||Id==TEXT("resume")){
            const FString Origin=SettingsOrigin;SettingsOrigin.Empty();P->Panel.Empty();
            if(Origin==TEXT("gamepad"))P->OpenPanel(TEXT("gamepad"),TEXT("FIELD TOOLS"),TEXT("Choose an action. D-pad or left stick selects. A uses it. B returns."));
            else if(Origin.StartsWith(TEXT("title")))P->OpenPanel(Origin,TEXT("EARTHtotaled"),TEXT(""));
            else P->Pause();
            return true;
        }
        if(Id==TEXT("pad-look-down"))GamepadLookSpeed=FMath::Max(40.f,GamepadLookSpeed-10);
        else if(Id==TEXT("pad-look-up"))GamepadLookSpeed=FMath::Min(240.f,GamepadLookSpeed+10);
        else if(Id==TEXT("pad-dead-down"))GamepadDeadZone=FMath::Max(.08f,GamepadDeadZone-.02f);
        else if(Id==TEXT("pad-dead-up"))GamepadDeadZone=FMath::Min(.4f,GamepadDeadZone+.02f);
        else if(Id==TEXT("pad-invert"))bInvertGamepadY=!bInvertGamepadY;
        else if(Id==TEXT("pad-aim")){bToggleGamepadAim=!bToggleGamepadAim;P->Aiming=false;}
        else if(Id==TEXT("pad-reset")){GamepadLookSpeed=120;GamepadDeadZone=.18f;bInvertGamepadY=bToggleGamepadAim=false;for(int32 I=0;I<GameplayLayout.Num();++I)GameplayLayout[I]=I;}
        else return false;
        SaveConfig();return true;
    }
    if(P->Panel==TEXT("inventory")&&Id==TEXT("pad-favorite-focus")){
        auto* H=Cast<AETHUD>(GetHUD());if(!H)return true;
        const FString Action=H->SpokenFocus.ToString();
        if(!Action.StartsWith(TEXT("equip:"))&&!Action.StartsWith(TEXT("use:")))return true;
        auto& List=P->World->State->FavoriteKit;
        if(List.Contains(Action))List.Remove(Action);else if(List.Num()<32)List.Add(Action);
        P->World->Save();return true;
    }
    if(P->Panel==TEXT("gamepad-favorites")&&Id.StartsWith(TEXT("kit-"))){
        const FString Use=Id.Mid(4);if(!P->World->State->FavoriteKit.Contains(Use))return true;
        P->Panel=TEXT("gamepad-return");P->ClosePanel();P->Inventory();
        if(P->Panel==TEXT("inventory"))P->Action(Use);
        return true;
    }
    if(P->Panel==TEXT("gamepad-favorites")&&(Id==TEXT("pad-back")||Id==TEXT("resume"))){
        P->Panel=TEXT("gamepad-return");P->ClosePanel();OpenUtilities();return true;
    }
    if(P->Panel!=TEXT("gamepad"))return false;
    if(Id==TEXT("pad-back")||Id==TEXT("resume")){
        const FString Origin=UtilityOrigin;UtilityOrigin.Empty();
        if(Origin==TEXT("pause")){P->Panel.Empty();P->Pause();}
        else {P->Panel=TEXT("gamepad-return");P->ClosePanel();}
        return true;
    }
    if(!Id.StartsWith(TEXT("pad-")))return false;
    // Return through the normal lifecycle before invoking a gameplay action.
    UtilityOrigin.Empty();P->Panel=TEXT("gamepad-return");P->ClosePanel();
    if(Id==TEXT("pad-favorites"))P->OpenPanel(TEXT("gamepad-favorites"),TEXT("FAVORITE KIT"),TEXT("In Inventory, highlight an owned gun or usable supply and press X to star it."));
    else if(Id==TEXT("pad-pack"))P->Inventory();
    else if(Id==TEXT("pad-map"))P->ToggleMap();
    else if(Id==TEXT("pad-journal"))P->Journal();
    else if(Id==TEXT("pad-skills"))P->Skills();
    else if(Id==TEXT("pad-heal"))P->Heal();
    else if(Id==TEXT("pad-drink"))P->Drink();
    else if(Id==TEXT("pad-light"))P->ToggleLight();
    else if(Id==TEXT("pad-borer"))P->ToggleBorer();
    else if(Id==TEXT("pad-build"))P->ToggleBuild();
    else if(Id==TEXT("pad-winch"))P->Winch();
    else if(Id==TEXT("pad-material"))P->CycleMaterial();
    else if(Id==TEXT("pad-upgrade"))P->UpgradeFrame();
    else if(Id==TEXT("pad-controls"))P->Controls();
    else if(Id==TEXT("pad-hear"))P->HearContext();
    return true;
}
