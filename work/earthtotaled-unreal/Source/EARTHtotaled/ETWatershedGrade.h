#pragma once
#include "CoreMinimal.h"
class AETWorld;
namespace ETRing
{
    void SurveyElevations(const AETWorld& World,int Service,int32 RouteSeed,const TArray<double>& Ground,TArray<double>& Heights);
    double CutRailApproach(const AETWorld& World,FVector2D XY,double Original);
}
