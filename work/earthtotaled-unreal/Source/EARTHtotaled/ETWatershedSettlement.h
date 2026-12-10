#pragma once

#include "ETRing.h"
#include "ETWatershed.h"

namespace ETWatershed
{
    inline FVector2D VillageParcel(const FPlan& Plan,EPlace Village,FIntPoint Lot)
    {
        const double Setback=Lot.X==0?0.:160.*FMath::Sin(1.7*Lot.X+Lot.Y+Plan.Exposure);
        return Plan.Place(Village)+Plan.Forward*(Lot.X*1710.+Setback)+Plan.Right*(Lot.Y*(2980.+Setback));
    }

    inline bool VillageParcelOpen(const FPlan& Plan,EPlace Village,FIntPoint Lot,int32 RailSeed)
    {
        return !ETRing::NearWatershedTrack(VillageParcel(Plan,Village,Lot),1800.,RailSeed);
    }

    inline FIntPoint VillageLandmark(const FPlan& Plan,EPlace Village,int32 RailSeed)
    {
        for(int32 Column:{0,-1,1,-2,2})
            for(int32 Side:{1,-1})
                if(VillageParcelOpen(Plan,Village,{Column,Side},RailSeed))return {Column,Side};
        return FIntPoint::ZeroValue;
    }
}
