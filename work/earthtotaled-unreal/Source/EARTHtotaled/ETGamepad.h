#pragma once

#include "CoreMinimal.h"

class AETHUD;
class AETCharacter;

namespace ETGamepad
{
    bool UsingGamepad(const AETCharacter& Player);
    FString Hint(const AETCharacter& Player,const TCHAR* Keyboard,const TCHAR* Pad);
    bool DrawUtilities(AETHUD& HUD,AETCharacter& Player);
    void DrawHints(AETHUD& HUD,AETCharacter& Player);
}
