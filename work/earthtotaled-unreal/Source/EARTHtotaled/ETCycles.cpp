#include "ETGame.h"
#include "ETTownPlacement.h"
#include "ETRing.h"
#include "ETWake.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"

bool AETCharacter::Cycling() const {return World&&World->State&&!World->State->MountedCycle.IsEmpty();}
void AETRegion::AddCycles()
{
    const auto Tile=[](FVector At){return FIntPoint(FMath::FloorToInt(At.X/AETWorld::RegionSize),FMath::FloorToInt(At.Y/AETWorld::RegionSize));};
    auto Place=[&](const FString& Key,FVector At,bool Moved=false){
        if(Tile(At)!=Coord||World->State->MountedCycle==Key||(!Moved&&World->State->ParkedCycles.Contains(Key)))return;
        At.Z=World->SurfaceHeight(At.X,At.Y)+5;
        if(auto* B=World->Item(Key,TEXT("bicycle"),TEXT("Ride field bicycle"),At)){B->SetOwner(this);Residents.Add(B);}
    };
    for(const auto& It:World->State->ParkedCycles)Place(It.Key,It.Value,true);
    if(World->State->InfestedEdition&&World->Watershed.Active()){
        const auto& Plan=World->Watershed;
        for(const auto Village:{ETWatershed::Mill,ETWatershed::Ferry}){
            const auto YardGate=Plan.Place(Village)+Plan.Forward*3900.+Plan.Right*1420.;
            Place(FString::Printf(TEXT("bike/works/%d"),int(Village)),FVector(YardGate,0));
        }
    }
    const auto H=World->SeedFor(Coord,1927);
    if(H%3==0)Place(FString::Printf(TEXT("bike/house/%d,%d"),Coord.X,Coord.Y),World->HouseAnchor(Coord,H%2)+FVector(740,-675,0));
    for(int I=0;I<16;++I)Place(FString::Printf(TEXT("bike/station/%d"),I),FVector(ETRing::LiftPoint(I/8,I%8)+FVector2D(-310,120),0));
    const auto Cell=ETNav::District(FVector2D(GetActorLocation())+FVector2D(World->RegionSize*.5));
    if(!ETNav::TownSize(Cell))return;
    Place(FString::Printf(TEXT("bike/refuge/%d,%d"),Cell.X,Cell.Y),FVector(ETNav::Refuge(Cell)+FVector2D(380,-275),0));
}
void AETCharacter::ChangeCycle(AETItem* B)
{
    auto& S=*World->State;
    if(B){
        if(!S.MountedCycle.IsEmpty()||B->Kind!=TEXT("bicycle")||Ride())return;
        S.MountedCycle=B->Id;S.ParkedCycles.Remove(B->Id);S.CycleHeading=GetControlRotation().Yaw;
        Focus=nullptr;B->Destroy();StopBuilding();Firing=Aiming=false;JumpRelease();
        World->Say(TEXT("Field bicycle / forward to pedal, left or right to steer, sprint for speed, interact to dismount"));
    }else{
        if(S.MountedCycle.IsEmpty())return;
        FVector At=GetActorLocation()+GetActorRightVector()*100.;At.Z=World->SurfaceHeight(At.X,At.Y)+5;
        const FString Id=S.MountedCycle;S.MountedCycle.Empty();S.ParkedCycles.Add(Id,At);
        if(auto* Parked=World->Item(Id,TEXT("bicycle"),TEXT("Ride field bicycle"),At)){
            const FIntPoint Tile(FMath::FloorToInt(At.X/World->RegionSize),FMath::FloorToInt(At.Y/World->RegionSize));
            if(auto* R=World->Regions.FindRef(Tile)){Parked->SetOwner(R);R->Residents.Add(Parked);}
        }
        if(CycleFrame)CycleFrame->SetVisibility(false);
        GetCharacterMovement()->MaxAcceleration=GetDefault<UCharacterMovementComponent>()->MaxAcceleration;
        GetCharacterMovement()->BrakingDecelerationWalking=GetDefault<UCharacterMovementComponent>()->BrakingDecelerationWalking;
    }
    World->Save();
}
void AETCharacter::TickActivity(float D)
{
    auto& S=*World->State;auto* Movement=GetCharacterMovement();
    if(Ride())return;
    const bool Bike=Cycling(),Ground=Movement->IsMovingOnGround();
    const float Distance=Ground?Movement->Velocity.Size2D()*D*.01f:0;
    const bool Boost=Sprinting&&!StaminaRecovery&&Ground&&Distance>.01f;
    if(Bike){
        if(!CycleFrame){
            CycleFrame=NewObject<UStaticMeshComponent>(this);CycleFrame->SetupAttachment(GetCapsuleComponent());
            CycleFrame->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/EARTHtotaled/Art/SM_FieldBicycle")));
            CycleFrame->SetCollisionEnabled(ECollisionEnabled::NoCollision);CycleFrame->SetRelativeLocation({0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()});CycleFrame->RegisterComponent();
        }
        const int Before=FMath::Clamp(int(S.CycleMetres/500.f),0,5);
        if(DriveAxis>.08f)S.CycleMetres+=Distance;
        const int Rank=FMath::Clamp(int(S.CycleMetres/500.f),0,5);
        if(Rank>Before){AddXP(35);World->Say(FString::Printf(TEXT("Cycling rank %d / faster starts and easier climbs"),Rank+1));}
        S.CycleHeading=FMath::UnwindDegrees(S.CycleHeading+SteerAxis*(75.f+6.f*Rank)*D);
        CycleFrame->SetWorldRotation(FRotator(0,S.CycleHeading,-SteerAxis*7.f));CycleFrame->SetVisibility(true);
        Movement->MaxAcceleration=410+Rank*48;Movement->BrakingDecelerationWalking=DriveAxis<0?1400.f:235.f;
        Movement->MaxWalkSpeed=(Boost?1510.f:930.f)+Rank*(Boost?80.f:48.f);
        if(DriveAxis>0)AddMovementInput(FRotator(0,S.CycleHeading,0).Vector(),DriveAxis);
    }else{
        if(Boost)S.RunMetres+=Distance;
        if(StaminaRecovery&&Sprinting)Movement->MaxWalkSpeed*=.65f;
        if(Boost)Movement->MaxWalkSpeed*=1.f+.015f*FMath::Min(5,int(S.RunMetres/750.f));
    }
    const int Rank=FMath::Clamp(int((Bike?S.CycleMetres:S.RunMetres)/(Bike?500.f:750.f)),0,5);
    S.Exertion=FMath::Clamp(S.Exertion+D*(Boost?-(Bike?7.f:4.7f)*(1.f-.065f*Rank):5.5f),0.f,100.f);
    if(S.Exertion<=.01f)StaminaRecovery=true;
    if(S.Exertion>=24.f)StaminaRecovery=false;
}
