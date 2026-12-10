#pragma once
#include "ETConquest.h"

class AETAgent;
class AETCharacter;

namespace ETRoadWatch
{
    constexpr float ExchangeSeconds=4.5f;
    FETRoadContact& Contact(FETConquestState& Campaign,bool Relief);
    const TCHAR* Faction(const FETRoadContact& Road);
    bool Hold(AETWorld& W,bool Relief,float Delta);
    bool Valid(const UETSave& Save);
    void Stream(AETWorld& W,FVector Viewer);
    void Fight(AETAgent& Raider,AETCharacter& Mara,float Delta);
    bool ReliefIsNearest(const AETCharacter& Mara);
    bool Call(AETWorld& W,AETCharacter& Mara);
    FString Directions(const AETCharacter& Mara,bool Relief);
}
