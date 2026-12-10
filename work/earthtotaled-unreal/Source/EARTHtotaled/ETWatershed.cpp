#include "ETWatershed.h"
#include "ETTerrainMath.h"

namespace ETWatershed
{
    static constexpr double Sites[Count]={7000.,41500.,77200.,97500.,125000.,177000.,55000.,144000.};
    const TCHAR* Name(EPlace P)
    {
        static const TCHAR* Names[]={TEXT("Rook Headwaters"),TEXT("Switchback Mill"),TEXT("Pale Sound Reservoir"),
            TEXT("Nine Gates Dam"),TEXT("Ferry Steps"),TEXT("Cinder Quay Tidelands"),TEXT("Survey Gallery"),TEXT("Continental Shelf")};
        return Names[P];
    }
    static double Bell(double T,double Middle,double Radius)
    {
        return 1.-FMath::SmoothStep(0.,1.,FMath::Abs((T-Middle)/Radius));
    }
    void FPlan::Generate(int32 Edition,int32 Seed,double Lat,double Lon)
    {
        Sections.Reset(); if(Edition!=1) return;
        Forward=FVector2D(.69,-.72).GetSafeNormal(); Right={-Forward.Y,Forward.X};
        const uint32 Geo=ETMath::Mix(uint32(FMath::RoundToInt((Lat+90.)*1000.)))^ETMath::Mix(uint32(FMath::RoundToInt((Lon+180.)*1000.)));
        Signature=ETMath::Mix(Geo^uint32(Seed));
        FRandomStream R(int32(Signature & 0x7fffffff));
        const double A=R.FRandRange(-3.14f,3.14f), B=R.FRandRange(-3.14f,3.14f);
        Mountain=FMath::Lerp(4800.,9400.,FMath::Abs(Lat)/90.)*R.FRandRange(.9f,1.1f);
        Exposure=.7+.3*FMath::Cos(FMath::DegreesToRadians(Lon));
        Sections.SetNumUninitialized(Intervals+1);
        for(int I=0;I<=Intervals;++I) {
            const double S=I*Step, Basin=Bell(S,75400.,28500.),Coast=FMath::SmoothStep(131000.,172000.,S);
            FSection& V=Sections[I];
            V.Center=2850.*FMath::Sin(S/17400.+A)+1250.*FMath::Sin(S/8200.+B)+480.*FMath::Sin(S/4300.+A);
            V.Width=1300.+460.*FMath::Sin(S/7100.+B)+18500.*Basin*(.77+.23*Exposure)+16300.*Coast;
            V.Bed=2450.-.026*S-970.*FMath::SmoothStep(27000.,85000.,S)-350.*FMath::SmoothStep(94500.,98000.,S);
            // The county road follows the high bank and crosses the gorge on the dam crest.
            const double Side=1.-2.*FMath::SmoothStep(90000.,105000.,S);
            V.Road=V.Center+(V.Width+3800.)*Side;
            V.RoadZ=V.Bed+1690.+145.*FMath::Sin(S/15800.+A);
        }
    }
    FSection FPlan::Section(double S) const
    {
        if(!Active()) return {};
        const double Sample=FMath::Clamp(S/Step,0.,double(Intervals));
        const int I=FMath::Min(Intervals-1,FMath::FloorToInt(Sample));
        const double T=Sample-I; const auto& A=Sections[I];const auto& B=Sections[I+1];
        return {FMath::Lerp(A.Bed,B.Bed,T),FMath::Lerp(A.Center,B.Center,T),FMath::Lerp(A.Width,B.Width,T),
            FMath::Lerp(A.Road,B.Road,T),FMath::Lerp(A.RoadZ,B.RoadZ,T)};
    }
    FGround FPlan::Ground(FVector2D P,double Original) const
    {
        FGround G;G.Height=Original;if(!Active())return G;
        const auto L=Local(P);
        if(L.X<0||L.X>Intervals*Step||FMath::Abs(L.Y)>56000.)return G;
        const auto V=Section(L.X); const double D=FMath::Abs(L.Y-V.Center), Bank=D-V.Width;
        const double Weight=FMath::SmoothStep(0.,10500.,L.X)*(1.-FMath::SmoothStep(173000.,192000.,L.X))*(1.-FMath::SmoothStep(20500.,33000.,Bank));
        if(Weight<=0) return G;
        const double Terrace=420.*FMath::SmoothStep(-.7*V.Width,-.35*V.Width,Bank)+470.*FMath::SmoothStep(-780.,200.,Bank)+545.*FMath::SmoothStep(350.,2050.,Bank);
        const double Ripple=85.*FMath::Sin(L.X/3200.+L.Y/1800.)+45.*FMath::Sin(L.Y/790.+L.X/3700.);
        const double Spur=(.54+.46*FMath::Sin(L.X/6600.+L.Y/11900.))*Mountain*Bell(Bank,14300.,12000.)*(1.-FMath::SmoothStep(70000.,150000.,L.X));
        double Z=V.Bed+Terrace+Ripple+Spur+FMath::Clamp(Bank*.065,0.,1600.);
        // A hanging lake drains into the main valley above the reservoir; a second dry wash
        // enters the estuary. The thalwegs meet at equal height at their confluences.
        double WashClay=0.,WashSalt=0.;
        for(int Branch=0;Branch<2;++Branch){
            const double Join=Branch?135000.:60400.,Reach=Branch?42900.:36800.,Up=Join-L.X;
            if(Up<0.||Up>Reach)continue;
            const double T=Up/Reach,Side=Branch?-1.:1.;
            const double Trace=V.Center+Side*(Up*(Branch?.43:.55)+1450.*T*FMath::Sin(Up/4200.+Exposure*3.));
            const double Wide=540.+(Branch?0.:3300.*Bell(T,.73,.20));
            const double Edge=FMath::Abs(L.Y-Trace)-Wide;
            if(Edge>=3500.)continue;
            const double Amount=FMath::SmoothStep(0.,.11,T)*(1.-FMath::SmoothStep(.87,1.,T))*(1.-FMath::SmoothStep(0.,3500.,Edge));
            const double Shelf=V.Bed+210.+Up*.050+365.*FMath::SmoothStep(-Wide*.66,80.,Edge)+Ripple*.43;
            Z=FMath::Lerp(Z,FMath::Min(Z,Shelf+FMath::Max(0.,Edge)*.21),Amount);
            WashClay=FMath::Max(WashClay,Amount*(1.-FMath::SmoothStep(0.,515.,Edge)));
            WashSalt=FMath::Max(WashSalt,Amount*(1.-FMath::SmoothStep(50.,310.,FMath::Abs(Edge+175.))));
        }
        const double RoadEdge=FMath::Abs(L.Y-V.Road);
        // Across the gorge only the viaduct (not the valley floor) takes the road grade.
        if(L.X<90800.||L.X>104200.) Z=FMath::Lerp(V.RoadZ,Z,FMath::SmoothStep(520.,2150.,RoadEdge));
        for(EPlace K:{Mill,Ferry}) {
            const double D2=(P-Place(K)).SizeSquared();
            if(D2<6800.*6800.) Z=FMath::Lerp(Section(Sites[K]).RoadZ,Z,FMath::SmoothStep(4500.,6800.,FMath::Sqrt(D2)));
        }
        G.Height=FMath::Lerp(Original,Z,Weight);
        G.Clay=Weight*FMath::Max(WashClay,1.-FMath::SmoothStep(-250.,1150.,Bank));
        const double Shore=FMath::Min(FMath::Abs(Bank+350.),FMath::Abs(Bank+.44*V.Width));
        G.Salt=G.Clay*FMath::Max(WashSalt,1.-FMath::SmoothStep(80.,490.,Shore))*(.65+.22*FMath::Sin(L.X/2500.));
        G.Open=Bank<650.;return G;
    }
    FVector2D FPlan::Place(EPlace K) const
    {
        const double S=Sites[K];const auto V=Section(S);
        switch(K){
        case Mill:return XY(S,V.Road+2580.);
        case Ferry:return XY(S,V.Road-2580.);
        case Dam:return Road(S);
        case Gallery:return XY(S,V.Road+8800.);
        case Reserve:return XY(S,V.Center-V.Width-11500.);
        case Head:return Road(S);
        default:return XY(S,V.Center);
        }
    }

    FVector FPlan::Pocket(int I) const
    {
        const auto Mouth=Place(Gallery);
        if(I==0)return FVector(Mouth+Forward*2900.+Right*650.,-840.);
        const double S=I==1?70000.:141000.;
        const auto V=Section(S);return FVector(XY(S,V.Center+V.Width*(I==1?.45:-.69)),-(I==1?1150.:2200.));
    }
    bool FPlan::Underground(FVector2D P) const
    {
        if(!Active())return false;const auto L=Local(P);return L.X>8000.&&L.X<176000.&&FMath::Abs(L.Y)<28500.;
    }
    bool FPlan::Hot(FVector2D P,double Depth) const
    {
        if(!Underground(P)||Depth<9300.)return false;
        const auto L=Local(P);return FMath::Abs(L.Y-3700.*FMath::Sin(L.X/15800.+Exposure))<4900.;
    }
    bool FPlan::StructureAt(FVector2D P,double M) const
    {
        if(!Active())return false;
        const auto L=Local(P); if(L.X<4000.||L.X>176000.||FMath::Abs(L.Y)>45000.)return false;
        if(FMath::Abs(L.Y-Section(L.X).Road)<490.+M)return true;
        return (P-Place(Mill)).SizeSquared()<FMath::Square(4900.+M)||(P-Place(Ferry)).SizeSquared()<FMath::Square(4900.+M);
    }
    bool FPlan::Clear(FVector2D P,double M) const
    {
        if(!Active())return false;
        const auto L=Local(P);if(L.X<4000.||L.X>180000.||FMath::Abs(L.Y)>46000.)return false;
        const auto V=Section(L.X);
        if(FMath::Abs(L.Y-V.Center)<V.Width+450.+M||StructureAt(P,M)||(P-Place(Gallery)).SizeSquared()<FMath::Square(900.+M))return true;
        // Keep the former shelf logistics yard open for the future accelerator approach.
        const auto Shelf=Local(Place(Reserve));
        if(FMath::Square((L.X-Shelf.X)/(9700.+M))+FMath::Square((L.Y-Shelf.Y)/(4900.+M))<1.)return true;
        for(int B=0;B<2;++B){
            const double Up=(B?135000.:60400.)-L.X,Reach=B?42900.:36800.;if(Up<0.||Up>Reach)continue;
            const double T=Up/Reach,Trace=V.Center+(B?-1.:1.)*(Up*(B?.43:.55)+1450.*T*FMath::Sin(Up/4200.+Exposure*3.));
            if(FMath::Abs(L.Y-Trace)<495.+M+(B?0.:3200.*Bell(T,.73,.2)))return true;
        }
        return false;
    }
}
