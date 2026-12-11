#pragma once
#include "CoreMinimal.h"
namespace ETMix {
    enum Bus { Master, Music, Combat, Environment, Vehicles, Dialogue, Menu, Narration, Count };
    const TCHAR* Name(int Index);
    int Value(int Index);
    void Adjust(int Index,int Step);
    float Gain(Bus Group);
    Bus ForCue(const FString& Name);
    bool MenuContext(const FString& Panel);
}
