#include "ETWake.h"
#include "ETGame.h"
#include "ETLandfall.h"
#include "ETGeology.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

void AETCharacter::ApplyFieldDisplay()
{
    auto* Pass=World->Material(TEXT("FieldDisplay"));
    if(!Pass) return;
    if(!FieldDisplayInstance) FieldDisplayInstance=UMaterialInstanceDynamic::Create(Pass,this);
    if(!FieldDisplayInstance) return;
    FieldDisplayInstance->SetScalarParameterValue(TEXT("Dither"),World->State->RetroDisplay?1.f:0.f);
    Camera->AddOrUpdateBlendable(FieldDisplayInstance);
}
void AETCharacter::ToggleBorer()
{
    if(!World||!Panel.IsEmpty()||Climbing) return;
    if(Ride())return;
    FurrowStart.Reset();
    if(ETWake::BugPack(*this)){if(Borer){Borer=false;Firing=false;World->Say(TEXT("Living claws ready"));}else WakeBurrow();return;}
    if(!World->State->OwnsBorer){World->Say(TEXT("Borer needed / take the Shelter survey or build one at a workbench for 4 scrap"));return;}
    StopBuilding();
    if(Borer) {EquipFrame(World->State->Weapon); return;}
    LampBeforeBorer=Flashlight->IsVisible();
    Borer=true; Firing=Aiming=false; ReloadTime=0; ShotTime=.15f;
    Gun->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/EARTHtotaled/Art/SM_SurveyBorer.SM_SurveyBorer")));
    World->DressMesh(Gun,TEXT("Steel"));
    Flashlight->SetVisibility(true); World->Sound(TEXT("Switch"),.32f,.72f);
    World->Say(TEXT("Survey borer / R cycles round, square and irrigation heads / hold right mouse to find ore"));
}
void AETCharacter::FireBorer()
{
    if(!Borer||!Panel.IsEmpty()||Climbing) return;
    ShotTime=.64f;
    const FVector Eye=Camera->GetComponentLocation(),Forward=Camera->GetForwardVector();
    FHitResult Hit; FCollisionQueryParams Params(SCENE_QUERY_STAT(ETBorePulse),false,this);
    const bool HitSurface=GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Forward*ETRock::ToolRange,ECC_Visibility,Params);
    if(World->State->FurrowHead){
        Firing=false;
        if(HitSurface){
            if(!Cast<AETRegion>(Hit.GetActor())||!World->Geology->CanBore(Hit)||Hit.ImpactNormal.Z<.55||
               FMath::Abs(Hit.ImpactPoint.Z-World->SurfaceHeight(Hit.ImpactPoint.X,Hit.ImpactPoint.Y))>150){
                World->Say(TEXT("Aim at exposed surface soil"));return;
            }
            AimFurrow(Hit.ImpactPoint);return;
        }
        // Pick the same procedural surface while a freshly rebuilt patch's physics shape is being registered.
        if(Eye.Z>World->SurfaceHeight(Eye.X,Eye.Y)&&Forward.Z<-.08){
            double Last=0;
            for(double D=50;D<=ETRock::ToolRange;D+=50){
                FVector V=Eye+Forward*D;
                if(V.Z<=World->SurfaceHeight(V.X,V.Y)){
                    double Low=Last,High=D;
                    for(int I=0;I<9;++I){const double Mid=(Low+High)*.5;V=Eye+Forward*Mid;
                        if(V.Z>World->SurfaceHeight(V.X,V.Y))Low=Mid;else High=Mid;}
                    V=Eye+Forward*High;
                    const FIntPoint Cell(FMath::FloorToInt32(V.X/AETWorld::RegionSize),FMath::FloorToInt32(V.Y/AETWorld::RegionSize));
                    if(World->Regions.Contains(Cell)&&!World->Geology->IsOpen(V-FVector(0,0,200))){AimFurrow(V);return;}
                    break;
                }
                Last=D;
            }
        }
    }
    if(!HitSurface){World->Say(TEXT("No surface in range / move within 27 m"));return;}
    FString Reward;
    if(!World->Geology->Blast(Hit,Reward,World->State->SquareBorer)) {World->Say(Reward.IsEmpty()?TEXT("Aim at fresh earth or a rock face in the wilderness"):Reward); return;}
    MuzzleTime=.09f; Muzzle->SetVisibility(true);
    World->Sound(TEXT("BorerPulse"),.66f,FMath::FRandRange(.93f,1.05f));
    if(auto* Burst=GetWorld()->SpawnActor<AETBoreBurst>(Hit.ImpactPoint+Hit.ImpactNormal*18,FRotator::ZeroRotator))
        Burst->Ignite(World,Hit.ImpactNormal,!Reward.IsEmpty());
    if(Reward.IsEmpty())AddXP(2);else FieldExperience(12);
    if(!Reward.IsEmpty()) {World->Sound(TEXT("OreChime"),.45f); Reward+=TEXT("   /   ");}
    World->State->Inventory.FindOrAdd(TEXT("stone"))+=2;
    World->Say(Reward+TEXT("+2 stone"));
    World->Save();
}
void AETCharacter::Winch()
{
    if(!Borer||!World||!Panel.IsEmpty()||Climbing) return;
    const FVector Here=GetActorLocation();
    if(Here.Z>World->SurfaceHeight(Here.X,Here.Y)+15) {World->Say(TEXT("Surface winch is for underground use")); return;}
    // Work from the current overhead ground if the original anchor has streamed out.
    FVector Anchor=World->State->WinchAnchor;
    if(FVector::Dist2D(Anchor,Here)>9000) Anchor=Here;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ETWinch),false,this);
    for(int32 Ring=0;Ring<=8;++Ring) for(int32 Side=0;Side<(Ring?12:1);++Side) {
        const double Angle=Side*2*PI/12;
        FVector Spot=Anchor+FVector(FMath::Cos(Angle)*Ring*330,FMath::Sin(Angle)*Ring*330,0);
        Spot.Z=World->SurfaceHeight(Spot.X,Spot.Y);
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByChannel(Floor,Spot+FVector(0,0,1200),Spot-FVector(0,0,32),ECC_Visibility,Params)||Floor.ImpactNormal.Z<.72) continue;
        const FVector Exit=Floor.ImpactPoint+FVector(0,0,100);
        if(GetWorld()->OverlapBlockingTestByChannel(Exit,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,92),Params)) continue;
        if(!TeleportTo(Exit,GetActorRotation())) continue;
        GetCharacterMovement()->StopMovementImmediately(); FallSpeed=0; Firing=false;
        World->State->WinchAnchor=Exit; World->Say(TEXT("Winch retrieved / back on the surface")); World->Save(); return;
    }
    World->Say(TEXT("No clear anchor overhead / move along the tunnel and try again"));
}

AETBoreBurst::AETBoreBurst()
{
    PrimaryActorTick.bCanEverTick=true;
    Chips=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Chips")); SetRootComponent(Chips);
    Chips->SetCollisionEnabled(ECollisionEnabled::NoCollision); Chips->SetCastShadow(false);
    Flash=CreateDefaultSubobject<UPointLightComponent>(TEXT("Impact")); Flash->SetupAttachment(Chips);
    Flash->SetCastShadows(false); Flash->SetAttenuationRadius(950);
}
void AETBoreBurst::Ignite(AETWorld* W,FVector Normal,bool Ore,const TCHAR* ContactMaterial)
{
    Chips->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/EARTHtotaled/Art/SM_Rock.SM_Rock")));
    Contact=ContactMaterial!=nullptr;
    Chips->SetMaterial(0,W->Material(Contact?ContactMaterial:Ore?TEXT("FaultGold"):TEXT("FaultShale")));
    Flash->SetLightColor(Ore||(Contact&&FCString::Strcmp(ContactMaterial,TEXT("ResinLight"))==0)?FLinearColor(1,.65f,.25f):FLinearColor(.58f,.84f,1));
    Flash->SetIntensity(Contact?1100:9500);
    for(int32 I=0;I<(Contact?6:14);++I) {
        Velocities.Add((Normal*.65+FMath::VRand())*FMath::FRandRange(160.f,450.f));
        Chips->AddInstance(FTransform(FRotator::ZeroRotator,FVector::ZeroVector,FVector(.035)));
    }
    SetLifeSpan(Contact?.22f:.48f);
}
void AETBoreBurst::Tick(float D)
{
    Super::Tick(D); Age+=D;
    Flash->SetIntensity((Contact?1100:9500)*FMath::Max(0.f,1-Age/(Contact?.07f:.16f)));
    for(int32 I=0;I<Velocities.Num();++I) {
        FVector P=Velocities[I]*Age-FVector(0,0,490*Age*Age);
        Chips->UpdateInstanceTransform(I,FTransform(FRotator(Age*(I+1)*65,I*32,0),P,FVector(.048f*FMath::Max(.05f,1-Age/.48f))),false,I==Velocities.Num()-1,true);
    }
}
