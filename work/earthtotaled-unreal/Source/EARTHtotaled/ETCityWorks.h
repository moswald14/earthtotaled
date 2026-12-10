#pragma once

#include "ETConquest.h"
class AETItem;

namespace ETCityWorks
{
    struct FJob {
        const TCHAR* Name;
        const TCHAR* Output;
        int Batch;
        int Limit;
        float Period;
    };
    const FJob& Job(EETCityWork Role);
    const FETCityWorkshop& At(const UETSave& Save,int Site);
    bool Assign(UETSave& Save,int Site,EETCityWork Role);
    int Produce(FETCityWorkshop& Works,double Seconds);
    bool Collect(UETSave& Save,int Site,int PlayerCity);
    bool Valid(const UETSave& Save);
    void DressBoard(AETWorld& World,AETItem& Board,int Site);
    void RefreshBoard(AETWorld& World,int Site);
}
