#include "ETRing.h"
#include "ETWatershedGrade.h"
#include "ETGame.h"
#include "ETRingLine.h"

namespace ETRing
{
    // Render meshes, motion, signals, map and dig protection all query the same surveyed alignment.
    struct FAlignment {
        int32 Seed=0;
        TArray<FVector2D> Line[Services];
        TMap<FIntPoint,TArray<TPair<int,int>>> Tiles;
    };
    static FAlignment& Survey(int32 Seed)
    {
        static FAlignment A;if(A.Seed==Seed)return A;
        A.Seed=Seed;A.Tiles.Reset();
        for(int L=0;L<Services;++L){
            const int N=SpanCount(L);auto& Points=A.Line[L];Points.SetNumUninitialized(N+1);FBox2D Bounds(ForceInit);
            for(int I=0;I<=N;++I){
                const double Angle=I*StepSize(L);auto P=Track(L,Angle,Seed);
                if(!Shuttle(L)){
                    const auto& Timetable=Schedule();const double Start=Timetable.Angles[0];
                    const double At=Angle-UE_TWO_PI*FMath::FloorToDouble((Angle-Start)/UE_TWO_PI);
                    int Leg=0;while(Leg+1<Stops&&At>Timetable.Angles[Leg+1])++Leg;
                    const double Begin=Timetable.Angles[Leg],Span=Timetable.Angles[Leg+1]-Begin,T=(At-Begin)/Span;
                    if(T>.16&&T<.71){
                        const auto Entry=Track(L,Begin+.16*Span,Seed),Exit=Track(L,Begin+.71*Span,Seed);
                        const double Ease=FMath::Min(FMath::SmoothStep(.16,.29,T),1.-FMath::SmoothStep(.59,.71,T));
                        P=FMath::Lerp(P,FMath::Lerp(Entry,Exit,(T-.16)/.55),Ease);
                    }
                }
                Points[I]=P;Bounds+=P;
            }
            ETNav::Sites(Bounds.ExpandBy(32000.),[&](const ETNav::FSite& Site){
                int Near=0;double Best=TNumericLimits<double>::Max();
                for(int I=0;I<=N;++I){const double D=(Points[I]-Site.Center).SizeSquared();if(D<Best){Best=D;Near=I;}}
                if(Best>FMath::Square(26000.))return;
                const FVector2D T=Points[FMath::Min(N,Near+1)]-Points[FMath::Max(0,Near-1)];
                const int Long=FMath::Abs(T.X)>=FMath::Abs(T.Y)?0:1,Cross=1-Long;
                const FVector2D Half=Site.Along.GetAbs()*10400.+Site.Inward.GetAbs()*9000.;
                const double Side=Points[Near][Cross]>=Site.Center[Cross]?1.:-1.;
                for(auto& P:Points){
                    const auto D=P-Site.Center;const double Along=FMath::Abs(D[Long]);
                    if(Along>Half[Long]+22000.||FMath::Abs(D[Cross])>39000.)continue;
                    const double Offset=Half[Cross]+2500.-Side*D[Cross];
                    if(Offset>0)P[Cross]+=Side*Offset*(1.-FMath::SmoothStep(Half[Long]+3200.,Half[Long]+22000.,Along));
                }
            });
            if(!Shuttle(L))Points[N]=Points[0];
            for(int I=0;I<N;++I){
                const auto Box=FBox2D(Points[I].ComponentMin(Points[I+1])-FVector2D(2400),Points[I].ComponentMax(Points[I+1])+FVector2D(2400));
                for(int Y=FMath::FloorToInt(Box.Min.Y/16000.);Y<=FMath::FloorToInt(Box.Max.Y/16000.);++Y)
                    for(int X=FMath::FloorToInt(Box.Min.X/16000.);X<=FMath::FloorToInt(Box.Max.X/16000.);++X)A.Tiles.FindOrAdd({X,Y}).Emplace(L,I);
            }
        }
        return A;
    }
    FVector2D WatershedTrack(int L,double P,int32 Seed)
    {
        const auto& Shape=Survey(Seed).Line[L];const int N=SpanCount(L);
        double F=P/StepSize(L);
        if(Shuttle(L))F=FMath::Clamp(F,0.,double(N));else F-=N*FMath::FloorToDouble(F/N);
        const int I=FMath::Clamp(FMath::FloorToInt(F),0,N-1);return FMath::Lerp(Shape[I],Shape[I+1],F-I);
    }
    double CutRailApproach(const AETWorld& W,FVector2D P,double Original)
    {
        if(!W.RingTrain||!W.Watershed.Active())return Original;
        auto& A=Survey(-W.State->RailSeed());
        const auto* Segments=A.Tiles.Find({FMath::FloorToInt32(P.X/16000.),FMath::FloorToInt32(P.Y/16000.)});
        if(!Segments)return Original;
        double Ground=Original;
        for(const auto& Segment:*Segments){
            const auto& XY=A.Line[Segment.Key];
            const auto Start=XY[Segment.Value],Delta=XY[Segment.Value+1]-Start;
            const double T=FMath::Clamp(((P-Start)|Delta)/FMath::Max(1.,Delta.SizeSquared()),0.,1.);
            const double D2=(P-Start-T*Delta).SizeSquared();if(D2>=2100.*2100.)continue;
            const auto* Line=W.RailLines[Segment.Key];
            const double Ceiling=Line->RoutePoint((Segment.Value+T)*StepSize(Segment.Key)).Z-320.;
            if(Ceiling>=Ground)continue;
            const double Shoulder=FMath::SmoothStep(660.,2100.,FMath::Sqrt(D2));
            Ground=FMath::Min(Ground,FMath::Lerp(Ceiling,Original,Shoulder));
        }
        return Ground;
    }
    bool NearWatershedTrack(FVector2D P,double M,int32 Seed)
    {
        if(Seed>=0)return false;
        auto& A=Survey(-Seed);const auto* Candidates=A.Tiles.Find({FMath::FloorToInt32(P.X/16000.),FMath::FloorToInt32(P.Y/16000.)});
        if(!Candidates)return false;
        for(const auto& S:*Candidates){
            const auto& Line=A.Line[S.Key];const auto Start=Line[S.Value],D=Line[S.Value+1]-Start;
            if((P-Start-D*FMath::Clamp(((P-Start)|D)/FMath::Max(1.,D.SizeSquared()),0.,1.)).SizeSquared()<M*M)return true;
        }
        return false;
    }
}
