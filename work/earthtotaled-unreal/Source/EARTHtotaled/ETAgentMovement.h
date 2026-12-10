#pragma once
#include "CoreMinimal.h"
class AETAgent;
class AActor;
class AETWorld;

namespace ETAgentMovement {
    bool FindGroundSpawn(AETWorld& World,FVector& Position);
    void Face(AActor& Agent,FVector Direction,float Delta);
    FVector GroundStep(AActor& Actor,AETWorld& World,FVector Direction,float Speed,float Delta,AActor* Target,bool Bug,float Hand);
    void Walk(AETAgent& Agent,FVector Direction,float Speed,float Delta,AActor* Target);
    void FlyTo(AETAgent& Agent,FVector Goal,float Speed,float Delta);
    void Patrol(AETAgent& Agent,float Delta);
}
