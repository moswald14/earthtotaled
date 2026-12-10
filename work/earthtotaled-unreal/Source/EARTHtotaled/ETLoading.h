#pragma once
#include "CoreMinimal.h"

class UETSave;
namespace ETLoading
{
    enum EStage { Open, Geography, Geology, Railway, Terrain, Quests, Survivor, Ready };
    void Destination(FString Name,const UETSave* Save,bool ReturnToShelter);
    void Stage(EStage Value,int Done=0,int Total=0);
    void Install();
    void Remove();
}
