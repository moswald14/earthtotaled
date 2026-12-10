#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ETCityBattle.generated.h"

class AETWorld;
class AETCharacter;
class AETAgent;
class UStaticMeshComponent;

// A friendly actor is deliberately outside the hostile pawn/aim-assist roster.
UCLASS()
class EARTHTOTALED_API AETCitySoldier : public AActor
{
    GENERATED_BODY()
public:
    AETCitySoldier();
    void Enlist(AETWorld& InWorld,int InSite,int Slot,bool InColumn);
    void Step(float Delta);
    void Hit(float Damage,FVector Impact);
    UPROPERTY() AETWorld* Field=nullptr;
    UPROPERTY() UStaticMeshComponent* Body;
    UPROPERTY() UStaticMeshComponent* Rifle;
    int SiteId=INDEX_NONE,File=0;
    bool Column=false,Relief=false;
    FVector Post=FVector::ZeroVector,MarchGoal=FVector::ZeroVector;
    float FireDelay=0,ScanDelay=0,Stride=0,Flinch=0;
    int PatrolLeg=0;
    TWeakObjectPtr<AETAgent> Contact;
private:
    void Walk(FVector Direction,float Speed,float Delta,AActor* Target=nullptr);
    void Animate(float Distance,float Delta);
    void Patrol(float Delta);
};

namespace ETWatch
{
    FVector2D Focus(const AETWorld& World);
    FVector2D EngagementHeading(const AETWorld& World);
    bool ObservesBattle(const AETWorld& World,int Site,const AETCharacter& Player);
    bool HuntsTownPlayer(const AETAgent& Walker,const AETCharacter& Player);
    FVector AlongStreet(FIntPoint Town,FVector From,FVector To);
    AETCitySoldier* BlockingSoldier(const AETAgent& Walker,const AETCharacter& Player);
    void FitWalkerArmor(AETAgent& Walker,int Protection);
    void TestPhysical(AETWorld& W,AETCharacter& P,TFunctionRef<void(bool,const FString&)> Check);
}
