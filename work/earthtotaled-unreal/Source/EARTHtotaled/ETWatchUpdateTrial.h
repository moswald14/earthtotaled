#pragma once
#include "CoreMinimal.h"
class AETWorld;
class AETCharacter;
namespace ETWatchUpdateTrial
{
    bool Run(AETWorld& World,AETCharacter& Player,const FString& Route,TFunctionRef<void(bool,const FString&)> Check);
}
