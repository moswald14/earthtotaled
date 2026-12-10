#pragma once
#include "CoreMinimal.h"

class AETCharacter;
class AETRegion;
class AETWorld;
class UETSave;

namespace ETCampaignField
{
    void AddApex(AETRegion& Region);
    bool LiveDesk(const AETCharacter& Player);
    void StartIfReady(AETWorld& World);
    const TCHAR* StoryCue(const UETSave& Save);
    FString StoryReport(const AETWorld& World);
    void Tick(AETWorld& World,AETCharacter& Player,float Delta);
}
