#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "ETControllerMath.h"
#include "ETPlayerController.generated.h"

class AETCharacter;
class FETInputObserver;

// The shipped game uses Canvas hitboxes and legacy action bindings. Keep one
// controller route for those menus and gameplay; no second UI framework needed.
UCLASS(Config=Game)
class EARTHTOTALED_API AETPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    AETPlayerController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float DeltaTime) override;

    bool IsUsingGamepad() const {return bUsingGamepad;}
    bool IsControllerDisconnected() const {return bControllerDisconnected;}
    void NotifyPanelChanged();
    void ReleaseHeldInput(bool ResetButtons=false);
    void OpenUtilities();
    bool RoutePadEvent(FKey Key,bool Pressed,bool Repeat,FInputDeviceId Device);
    FString GameplayHint(const FString& Text) const;
    FString ControllerTravelOption() const;
    FString BindingLabel(int32 Action) const;
    bool EditingLayout=false;
    int32 AwaitingBinding=INDEX_NONE;
    UPROPERTY(Config) TArray<int32> GameplayLayout;
    void OpenControllerSettings();
    void OpenControllerHelp();
    bool HandleMenuAction(const FString& Id);
    void NoteInput(FKey Key,FInputDeviceId Device,float Amount=1.f);
    void RouteMapGamepadKey(FKey Key,bool Pressed);

    UPROPERTY(Config) float GamepadLookSpeed=120.f;
    UPROPERTY(Config) float GamepadDeadZone=.18f;
    UPROPERTY(Config) bool bInvertGamepadY=false;
    UPROPERTY(Config) bool bToggleGamepadAim=false;

private:
    AETCharacter* Survivor() const;
    void PadPressed(FKey Key);
    void PadReleased(FKey Key);
    void MoveX(float Value); void MoveY(float Value);
    void LookX(float Value); void LookY(float Value);
    void Navigate(int Step);
    void EnsureMenuFocus();
    void MapButton(FKey Key);
    void DeviceConnectionChanged(EInputDeviceConnectionState State,FPlatformUserId User,FInputDeviceId Device);
    FVector2D ViewportSize() const;

    TSharedPtr<FETInputObserver> InputObserver;
    FDelegateHandle ConnectionHandle;
    FInputDeviceId ActiveGamepad;
    ETControllerMath::ButtonGate Buttons;
    ETControllerMath::Repeat NavigationRepeat;
    FVector2D MoveStick=FVector2D::ZeroVector,LookStick=FVector2D::ZeroVector;
    FString LastPanel,UtilityOrigin,SettingsOrigin,HelpOrigin;
    double LastUITick=0,LastDeviceChange=0;
    float LeftTriggerValue=0,RightTriggerValue=0;
    bool bUsingGamepad=false,bControllerDisconnected=false,bWindowWasActive=true;
    bool bMoveNeedsNeutral=true,bLookNeedsNeutral=true,bRequirePadNeutral=true;
};
