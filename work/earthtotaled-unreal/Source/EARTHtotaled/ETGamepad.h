#pragma once

#include "CoreMinimal.h"

class AETHUD;
class AETCharacter;

namespace ETGamepad
{
    bool UsingGamepad(const AETCharacter& Player);
    bool DrawUtilities(AETHUD& HUD,AETCharacter& Player);
    void DrawHints(AETHUD& HUD,AETCharacter& Player);
}
