#include "ETGame.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace {
    UStaticMesh* Prop(const FString& Name){return LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/EARTHtotaled/Art/")+Name+TEXT(".")+Name));}
}
float AETCharacter::MouseGain() const
{
    if(!World||!World->State)return .7f;
    const auto& S=*World->State;
    return .7f*(S.LookSensitivity*.01f)*FMath::Lerp(1.f,S.SightSensitivity*.01f,SightBlend);
}
void AETCharacter::StartLoadPose()
{
    const int GunId=World->State->Weapon;
    if(!LoadHand->GetStaticMesh()){LoadHand->SetStaticMesh(Prop(TEXT("SM_FieldLoadGlove")));World->DressMesh(LoadHand,TEXT("Hide"));}
    LoadProp->SetStaticMesh(Prop(GunId==6?TEXT("SM_FieldSpeedloader"):GunId==1||GunId==9?TEXT("SM_FieldShell"):TEXT("SM_FieldMagazine")));
    World->DressMesh(LoadProp,TEXT("Steel"));PoseWeapon(0);
}
void AETCharacter::PoseWeapon(float Delta)
{
    if(!World||!World->State||!Gun)return;
    const bool Armed=!Borer&&!Building&&!Ride()&&World->State->Wake.Body!=ETWake::Bug;
    const bool Loading=Armed&&ReloadTime>0&&ReloadDuration>0;
    const float Goal=(Aiming&&Armed&&!Loading)?1.f:0.f;
    SightBlend=FMath::Lerp(Goal,SightBlend,FMath::Exp(-15.f*Delta));
    if(FMath::Abs(SightBlend-Goal)<.003f)SightBlend=Goal;
    const float J=SuitFlinch/.24f, Kick=Armed&&!Loading?FMath::Clamp(MuzzleTime/.045f,0.f,1.f):0;
    // Tall solid optics must also leave a clear view of the aim point.
    const UStaticMesh* Model=Gun->GetStaticMesh();
    const double SightHeight=Model?FMath::Max(16.7,Model->GetBoundingBox().Max.Z+2.):16.7;
    FVector Offset=FMath::Lerp(FVector(78,19,-22),FVector(65,0,-SightHeight),SightBlend)+FVector(-3*J-2.8*Kick,SuitLean.Y*1.5*J,-J);
    FRotator Attitude(-5*J+1.4*Kick,1.5*SuitLean.Y*J,5*SuitLean.Y*J);
    LoadHand->SetVisibility(Loading);LoadProp->SetVisibility(false);
    if(Loading){
        const float T=FMath::Clamp(1-ReloadTime/ReloadDuration,0.f,1.f);
        const float Raise=FMath::SmoothStep(0.f,.25f,T)*(1-FMath::SmoothStep(.75f,1.f,T));
        const float Seat=FMath::SmoothStep(.56f,.68f,T)*(1-FMath::SmoothStep(.68f,.78f,T));
        const bool Cylinder=World->State->Weapon==6,Shell=World->State->Weapon==1||World->State->Weapon==9;
        Offset+=FVector(-9,-3,19)*Raise+FVector(2,0,1.8)*Seat;Attitude+=FRotator(12,-13,Cylinder?-43:-31)*Raise;
        const FVector Socket=Cylinder?FVector(-9,-13,3):Shell?FVector(-5,-8,-4):FVector(1,-4,-14);
        const FVector Pocket(-26,-20,-31);
        const float Reach=T<.4f?FMath::SmoothStep(.07f,.22f,T)*(1-FMath::SmoothStep(.24f,.40f,T)):
            FMath::SmoothStep(.41f,.67f,T)*(1-FMath::SmoothStep(.76f,.95f,T));
        LoadHand->SetRelativeLocation(FMath::Lerp(Pocket,Socket,Reach));
        LoadHand->SetRelativeRotation(FRotator(18*(1-Reach),-8,8+9*Reach));
        LoadProp->SetRelativeLocation(Cylinder?FVector(6,3,2):FVector(6,3,5));
        LoadProp->SetVisibility(T>.15f&&T<.72f);
    }
    Gun->SetRelativeLocationAndRotation(Offset,Attitude);Muzzle->SetRelativeLocation(Offset+FVector(32,0,5));
}

void AETCharacter::AimMenu()
{
    OpenPanel(TEXT("aim-controls"),TEXT("Aim controls"),TEXT("Right mouse brings up the sights. Change how far Mara turns with your mouse, and how slowly she moves while sighted. Up and down read each setting. Enter changes it."));
}
void AETCharacter::AimOption(const FString& Id)
{
    if(Id==TEXT("aim-back")||Id==TEXT("resume")){ClosePanel();return;}
    auto& S=*World->State;FString Spoken;
    if(Id==TEXT("look-down")||Id==TEXT("look-up")){
        S.LookSensitivity=FMath::Clamp(S.LookSensitivity+(Id=="look-up"?5:-5),25,200);
        Spoken=FString::Printf(TEXT("Mouse speed %d percent."),S.LookSensitivity);
    }else if(Id==TEXT("sights-down")||Id==TEXT("sights-up")){
        S.SightSensitivity=FMath::Clamp(S.SightSensitivity+(Id=="sights-up"?5:-5),25,150);
        Spoken=FString::Printf(TEXT("Sighted speed %d percent of normal."),S.SightSensitivity);
    }else if(Id==TEXT("aim-mode")){
        S.ToggleSights=!S.ToggleSights;Aiming=false;Spoken=S.ToggleSights?TEXT("Click right mouse to toggle sights."):TEXT("Hold right mouse to aim.");
    }else if(Id==TEXT("aim-assist")){
        S.LightAimAssist=!S.LightAimAssist;Spoken=S.LightAimAssist?TEXT("Light aim assist on."):TEXT("Aim assist off.");
    }else if(Id==TEXT("aim-invert")){
        S.InvertLook=!S.InvertLook;Spoken=S.InvertLook?TEXT("Vertical mouse look inverted."):TEXT("Standard vertical mouse look.");
    }else return;
    World->StopDialogue();World->QueueWords(TEXT("Suit"),Spoken);World->Save();
}
