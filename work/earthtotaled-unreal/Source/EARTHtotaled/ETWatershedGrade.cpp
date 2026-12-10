#include "ETWatershedGrade.h"
#include "ETGame.h"
#include "ETRing.h"

void ETRing::SurveyElevations(const AETWorld& World,int Service,int32 RouteSeed,const TArray<double>& Ground,TArray<double>& Heights)
{
    const bool Straight=Shuttle(Service);
    const int SpanTotal=SpanCount(Service),N=Ground.Num();
    const double Step=StepSize(Service);
    constexpr double MaxGrade=.125,PlatformRise=320.,PlatformThroat=2400.;
    TArray<FVector2D> XY;XY.Reserve(N);
    TArray<double> Limits;Limits.SetNumUninitialized(SpanTotal);
    for(int I=0;I<N;++I)XY.Add(Track(Service,I*Step,RouteSeed));
    for(int I=0;I<N;++I){
        const double CityDistance=(XY[I]-FVector2D(World.CityCenter(XY[I].X,XY[I].Y))).Size();
        const double Freeboard=FMath::Lerp(2600.,520.,FMath::SmoothStep(22000.,39000.,CityDistance));
        Heights[I]=Ground[I]+Freeboard;
    }
    for(int I=0;I<SpanTotal;++I){
        const int Next=Straight?I+1:(I+1)%N;
        Limits[I]=FVector2D::Distance(XY[I],XY[Next])*MaxGrade;
        for(double T:{.25,.5,.75}){
            const auto At=FMath::Lerp(XY[I],XY[Next],T);
            const double Crest=World.Height(At.X,At.Y)+405.;
            Heights[I]=FMath::Max(Heights[I],Crest);Heights[Next]=FMath::Max(Heights[Next],Crest);
        }
    }
    // Propagate crest elevations in both directions by metres travelled. A second pass handles the loop seam.
    for(int Pass=0;Pass<(Straight?1:2);++Pass){
        for(int I=0;I<SpanTotal;++I){const int J=Straight?I+1:(I+1)%N;Heights[J]=FMath::Max(Heights[J],Heights[I]-Limits[I]);}
        for(int I=SpanTotal-1;I>=0;--I){const int J=Straight?I+1:(I+1)%N;Heights[I]=FMath::Max(Heights[I],Heights[J]-Limits[I]);}
    }
    // Low platforms have level throats. Cut a hillside on the approach when climbing over it would exceed the grade.
    for(int Station=0;Station<StopCount(Service);++Station){
        const auto Stop=Dock(Service,Station);const double Z=World.Height(Stop.X,Stop.Y)+PlatformRise;
        for(int I=0;I<N;++I){
            const double Run=FMath::Max(0.,FVector2D::Distance(XY[I],Stop)-PlatformThroat);
            Heights[I]=FMath::Min(Heights[I],Z+MaxGrade*Run);
        }
    }
}
