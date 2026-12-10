#pragma once
#include "ETWatershed.h"

namespace ETWatershed
{
    // One surveyed grade for the embankments, meshes and tyre contact.
    void TieRoadEnds(FPlan& Plan,double ShelterElevation,double QuayElevation);
    double RoadGround(const FPlan& Plan,FVector2D P,double Terrain);
    double DeckHeight(const FPlan& Plan,FVector2D P,double Terrain);
}
