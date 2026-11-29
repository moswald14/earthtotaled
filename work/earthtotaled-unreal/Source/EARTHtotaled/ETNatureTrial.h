#pragma once
#include "CoreMinimal.h"

class AETWorld;
class AETCharacter;
namespace ETNature {
    void CheckWorld(AETWorld& W,bool Resume,bool Legacy,TFunctionRef<void(bool,FString)> Check);
    void CheckNewGames(AETWorld& W,AETCharacter& Player);
}
