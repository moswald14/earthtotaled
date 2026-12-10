#pragma once

#include "CoreMinimal.h"

class AETCharacter;
class AETHUD;

namespace ETCommandUI
{
    void Open(AETCharacter& Player);
    bool Action(AETCharacter& Player,const FString& Id);
    FString Summary(const AETCharacter& Player);
    bool FieldDirection(AETCharacter& Player);
    bool FieldHUD(AETHUD& HUD,AETCharacter& Player);
    bool WatchPosition(const AETCharacter& Player,FVector& Focus);
    bool BeginWatch(AETCharacter& Player);
    bool WatchingRelief(const AETCharacter& Player);
    void SwitchWatch(AETCharacter& Player);
    void UpdateWatch(AETCharacter& Player,float Delta);
    void LeaveWatch(AETCharacter& Player);
    void Draw(AETHUD& HUD,AETCharacter& Player,FVector2D Viewport);
    void Victory(AETCharacter& Player);
    void Acknowledge(AETCharacter& Player);
}
