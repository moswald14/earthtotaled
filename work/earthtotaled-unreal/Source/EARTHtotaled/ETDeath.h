#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ETDeath.generated.h"

// Presentation only. The combat actor settles loot, saves and targeting at the lethal hit.
UCLASS()
class EARTHTOTALED_API AETFall : public AActor
{
    GENERATED_BODY()
public:
    AETFall();
    void Capture(AActor& Source,const FString& Kind,FVector Impact);
    virtual void Tick(float Delta) override;
private:
    FVector Start=FVector::ZeroVector;
    FBox Shape=FBox(ForceInit);
    float Age=0,Floor=0,Sign=1,Tip=83,Twist=0,Duration=.93f;
    float Kneel=.26f,Slide=22,Pitch=0,Heading=0;
    bool Airborne=false;
    UPROPERTY() class UStaticMeshComponent* BracingWalker=nullptr;
};

namespace ETDeath
{
    AETFall* Fall(AActor& Source,const FString& Kind,FVector Impact=FVector::ZeroVector);
}
