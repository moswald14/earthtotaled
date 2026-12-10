#include "ETWatershedRoad.h"

namespace ETWatershed
{
    void TieRoadEnds(FPlan& Plan,double ShelterElevation,double QuayElevation)
    {
        if(!Plan.Active())return;
        for(int I=0;I<Plan.Sections.Num();++I){
            const double S=I*Plan.Step;
            double& Grade=Plan.Sections[I].RoadZ;
            Grade=FMath::Lerp(ShelterElevation,Grade,FMath::SmoothStep(0.,48500.,S));
            Grade=FMath::Lerp(Grade,QuayElevation,FMath::SmoothStep(117000.,150000.,S));
        }
        const double Limit=Plan.Step*.115;
        for(int I=1;I<Plan.Sections.Num();++I){
            double& Z=Plan.Sections[I].RoadZ;const double Previous=Plan.Sections[I-1].RoadZ;
            Z=FMath::Clamp(Z,Previous-Limit,Previous+Limit);
        }
        for(int I=Plan.Sections.Num()-2;I>=0;--I){
            double& Z=Plan.Sections[I].RoadZ;const double Next=Plan.Sections[I+1].RoadZ;
            Z=FMath::Clamp(Z,Next-Limit,Next+Limit);
        }
    }

    // Beyond the surveyed chainage, short access roads tie directly into city streets.
    static double Approach(FVector2D P,FVector2D A,FVector2D B,double Z,double Terrain)
    {
        const auto AB=B-A;const double Along=FMath::Clamp(((P-A)|AB)/AB.SizeSquared(),0.,1.);
        const double D2=(P-(A+AB*Along)).SizeSquared();
        if(D2>=2300.*2300.)return Terrain;
        return FMath::Lerp(Z,Terrain,FMath::SmoothStep(630.,2300.,FMath::Sqrt(D2)));
    }
    double RoadGround(const FPlan& Plan,FVector2D P,double Terrain)
    {
        if(!Plan.Active())return Terrain;
        const auto L=Plan.Local(P);
        if(FMath::Abs(L.Y)>44000.||L.X< -29000.||L.X>201000.)return Terrain;
        if(L.X<2500.)Terrain=Approach(P,{2600.,-10800.},Plan.Road(0.),Plan.Section(0.).RoadZ,Terrain);
        if(L.X>170900.)Terrain=Approach(P,Plan.Road(173400.),{143200.,-161700.},Plan.Section(173400.).RoadZ,Terrain);
        if(L.X<0.||L.X>173400.)return Terrain;
        const auto V=Plan.Section(L.X);const double Edge=FMath::Abs(L.Y-V.Road);
        if(Edge>=3000.)return Terrain;
        const double Gorge=FMath::SmoothStep(88800.,92400.,L.X)*(1.-FMath::SmoothStep(102500.,106600.,L.X));
        const double Shoulder=1.-FMath::SmoothStep(760.,3000.,Edge);
        return FMath::Lerp(Terrain,V.RoadZ,Shoulder*(1.-Gorge));
    }
    double DeckHeight(const FPlan& Plan,FVector2D P,double Terrain)
    {
        if(!Plan.Active())return Terrain;
        const auto L=Plan.Local(P);
        if(L.X<-.01||L.X>173400.01||FMath::Abs(L.Y)>44000.)return Terrain;
        const auto V=Plan.Section(L.X);
        return FMath::Abs(L.Y-V.Road)<430.?V.RoadZ:Terrain;
    }
}
