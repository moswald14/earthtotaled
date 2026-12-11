#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ETRing.h"
#include "ETRingLine.generated.h"

class UBoxComponent;
class UHierarchicalInstancedStaticMeshComponent;
class AETWorld;
class AETCharacter;

UCLASS()
class AETRingLine : public AActor
{
    GENERATED_BODY()
public:
    AETRingLine();
    void Initialize(AETWorld* World,int Line);
    virtual void Tick(float Delta) override;
    FVector RoutePoint(double Angle) const;
    FTransform Platform(int Stop) const;
    FVector StreetLift(int Stop) const;
    bool Riding(const AETCharacter& P) const;
    static AETRingLine* PassengerLine(const AETCharacter& P);
    FString Prompt(const AETCharacter& P) const;
    bool UseStation(AETCharacter& P);
    double& Clock() const;
    FVector2D TravelDirection() const;
    int Service=ETRing::West;
    int32 RouteSeed=0;
    TArray<FVector2D> AtlasPath;
    void PositionCar(double Clock,float Delta=0);
    void MatchViewDistance(int Metres);
    void Capture(AETCharacter& P);
    FVector SavedPosition() const;
    void Restore(AETCharacter& P);
    void TestRide(AETCharacter& P);
    void TestInterchange(AETCharacter& P);
    ETRing::FPhase Phase{};
    UPROPERTY() UBoxComponent* Deck;
private:
    int BoardingArea(const AETCharacter& P,bool& Street) const;
    UPROPERTY() AETWorld* Zone;
    UPROPERTY() UStaticMeshComponent* Sled;
    UPROPERTY() UHierarchicalInstancedStaticMeshComponent* Guide;
    UPROPERTY() UHierarchicalInstancedStaticMeshComponent* Piers;
    UPROPERTY() UHierarchicalInstancedStaticMeshComponent* Walkway;
    UPROPERTY() TArray<UStaticMeshComponent*> Gates;
    UPROPERTY() TArray<UStaticMeshComponent*> Lamps;
    TArray<FVector> Crossings;
    void BuildAccess(int Stop, const FTransform& Pose, bool LowPlatform);
    void UpdateWarnings(FVector Previous, float Delta);
    float WarningTick=0, BellTime=0, HornTime=0, ContactTime=0;
    TArray<double> Heights;
    int LastDistance=0;
};
