#include "ETField.h"
#include "ETGeology.h"
#include "ETWake.h"
#include "ETTerrainMath.h"

namespace {
    constexpr double BasinSpacing=84000.;
    FIntPoint PreserveCell(FVector P){return {FMath::FloorToInt32(P.X/6400.),FMath::FloorToInt32(P.Y/6400.)};}
    double Wrapped(double X,double Span){return X-Span*FMath::FloorToDouble(X/Span+.5);}
    double ChannelY(double X,int32 Row,uint32 Seed){
        const double Y=double(Row)*BasinSpacing;
        const double Bend=ETMath::Noise(X/34700.,Row+.37,Seed+167u)*11100.;
        return Y+14500.+Bend+ETMath::Noise((X+Bend*.6)/11600.,Row+.19,Seed+193u)*2780.;
    }
    int32 ChannelRow(FVector2D P){return FMath::FloorToInt32((P.Y-14500.)/BasinSpacing+.5);}
}
void ETField::Basin(FVector2D P,int Seed,double& Stream,double& Lake,bool Natural){
    if(Natural){
        const int32 Row=ChannelRow(P),Col=FMath::FloorToInt32((P.X-47700.)/BasinSpacing+.5);
        const uint32 S=uint32(Seed);
        const double Side=P.Y-ChannelY(P.X,Row,S);
        // Outside the widest reach of either bank there is no sediment or relief to sample.
        if(FMath::Abs(Side)>15700.) {Stream=FMath::Abs(Side); Lake=3.;return;}
        const double BankWidth=1.+.39*ETMath::Noise(P.X/4070.,Row+.61,S+211u)+.17*ETMath::Noise(P.X/1410.,Row+.12,S+277u);
        Stream=FMath::Abs(Side)/BankWidth;
        // Short washouts meet the main bed at an angle and feather out uphill.
        constexpr double Reach=28000.;
        const int32 ReachIndex=FMath::FloorToInt32(P.X/Reach);
        const uint32 Wash=ETMath::Mix(uint32(ReachIndex)*97531u^uint32(Row)*7349u^S);
        const double Upstream=(Wash&1?Side:-Side),Length=6700.+double((Wash>>8)&255)*20.;
        if(Upstream>0.&&Upstream<Length) {
            const double U=Upstream/Length,Turn=(Wash&2?1.:-1.);
            const double Mouth=(ReachIndex+.31+((Wash>>16)&255)*.0012)*Reach;
            const double Path=Mouth+Turn*(Upstream*.45+1740.*FMath::Sin(U*4.1));
            const double Rill=FMath::Abs(P.X-Path)/(.55-.30*U)+150.+1600.*FMath::SmoothStep(.64,1.,U);
            Stream=FMath::Min(Stream,Rill);
        }
        const uint32 Cell=ETMath::Mix(uint32(Col)*73856093u^uint32(Row)*19349663u^S);
        auto Unit=[&](uint32 K){return double(ETMath::Mix(Cell+K))/4294967295.;};
        const double CX=Col*BasinSpacing+47700.+(Unit(1)-.5)*21000.;
        const double DX=(P.X-CX)/(4900.+3400.*Unit(2));
        const double DY=(Side-(Unit(3)-.5)*3600.)/(2900.+2250.*Unit(4));
        const double Shear=DX*(Unit(5)-.5)*.89;
        const double Rim=1.+.17*ETMath::Noise(P.X/3070.,P.Y/2890.,S+229u)+.065*ETMath::Noise(P.X/1240.,P.Y/1490.,S+235u);
        Lake=FMath::Sqrt(DX*DX+(DY+Shear)*(DY+Shear))/Rim;
        return;
    }
    const double Phase=(uint32(Seed)%4093)*.00153;
    const double RiverY=14500+5200*FMath::Sin(P.X/18000.+Phase)+2650*FMath::Sin(P.X/7950.-Phase);
    Stream=FMath::Abs(Wrapped(P.Y-RiverY,BasinSpacing));
    const double X=Wrapped(P.X-47700,BasinSpacing)/6400.;
    const double Y=Wrapped(P.Y-RiverY,BasinSpacing)/3800.;
    Lake=FMath::Sqrt(X*X+Y*Y);
}
bool ETField::Mineral(FVector2D XY,int Seed,bool Natural){double Stream,Lake;Basin(XY,Seed,Stream,Lake,Natural);return Lake<1.06;}
void AETWorld::DrySeasonMigration(){
    if(State->DrySeason)return;
    // A legacy survivor's machinery, mine coordinates and dropped supplies retain their surface datum.
    if(HadSave){
        auto Keep=[&](FVector P){State->DryPreserves.Add(PreserveCell(P));};
        Keep(State->Position);Keep(State->WinchAnchor);
        if(State->Wake.HasCar())Keep(State->Wake.Roadster.Position);
        if(State->Wake.HasPlane())Keep(State->Wake.Aircraft.Position);
        if(!State->Wake.EscortPosition.IsNearlyZero())Keep(State->Wake.EscortPosition);
        for(const auto& B:State->Builds)Keep(B.Value.Anchor);
        for(const auto& Cut:State->BoreCuts)Keep(FVector(Cut)*UETGeology::CutQuantum);
        for(const auto& Cut:State->SquareCuts)Keep(FVector(Cut)*ETRock::Step);
        for(const auto& It:State->DropPositions)Keep(It.Value);
        for(const auto& K:State->MinedVeins)Keep(FVector((K.X+.5)*1150,(K.Y+.5)*1150,0));
    }
    State->DrySeason=true;
}
double AETWorld::DryDepth(double X,double Y) const {
    const auto District=ETNav::District({X,Y});
    const FVector2D Town(District.X*ETNav::DistrictSpacing,District.Y*ETNav::DistrictSpacing);
    const double Bounds=FVector2D::DistSquared({X,Y},Town);
    if(Bounds<31000.*31000.)return 0;
    double Stream,Lake;ETField::Basin({X,Y},State->Seed,Stream,Lake,State->NaturalWorld);
    double Cut=FMath::Max(335.*(1.-FMath::SmoothStep(.53,1.17,Lake)),180.*(1.-FMath::SmoothStep(240.,1750.,Stream)));
    if(Cut<=0)return 0;
    if(!State->DryPreserves.IsEmpty()){
        const auto Cell=PreserveCell(FVector(X,Y,0));
        for(int J=-1;J<=1;++J)for(int I=-1;I<=1;++I){
            const auto K=Cell+FIntPoint(I,J);if(!State->DryPreserves.Contains(K))continue;
            const double DX=FMath::Max(0.,FMath::Abs(X-(K.X+.5)*6400)-3200);
            const double DY=FMath::Max(0.,FMath::Abs(Y-(K.Y+.5)*6400)-3200);
            Cut*=FMath::SmoothStep(700.,2400.,FMath::Sqrt(DX*DX+DY*DY));
        }
    }
    return Cut*FMath::SmoothStep(31000.,39000.,FMath::Sqrt(Bounds));
}
void AETWorld::DrawDryBed(AETRegion& R){
    const auto Origin=R.GetActorLocation();
    FRandomStream Rand(SeedFor(R.Coord,22531));
    for(int N=0;N<75;++N){
        FVector At=Origin+FVector(Rand.FRandRange(500,RegionSize-500),Rand.FRandRange(500,RegionSize-500),0);
        const FVector2D XY(At);
        if(DryDepth(At.X,At.Y)<122||R.OnHighway(XY,550)||R.InHighwayGrounds(XY,500)||ETWake::Reserved(State->Wake,XY,360))continue;
        double S,L;ETField::Basin(XY,State->Seed,S,L,State->NaturalWorld);At.Z=SurfaceHeight(At.X,At.Y);
        const bool Dock=L<1.08;
        double Yaw=Dock?Rand.FRandRange(0,360):85;
        if(State->NaturalWorld&&!Dock){
            auto BedDistance=[&](FVector2D P){double Bank,Rim;ETField::Basin(P,State->Seed,Bank,Rim,true);return Bank;};
            const FVector2D Normal(BedDistance(XY+FVector2D(90,0))-BedDistance(XY-FVector2D(90,0)),
                                   BedDistance(XY+FVector2D(0,90))-BedDistance(XY-FVector2D(0,90)));
            if(!Normal.IsNearlyZero())Yaw=FMath::RadiansToDegrees(FMath::Atan2(Normal.Y,Normal.X));
        }
        const FRotator Turn(0,Yaw,0);
        auto* Prop=Static(Dock?TEXT("SM_StrandedDock"):TEXT("SM_DryCulvert"),TEXT("Rust"),At,FVector(1.6),Turn);
        if(Prop){Prop->SetOwner(&R);R.Residents.Add(Prop);}
        if(!Dock){
            const auto Side=Turn.RotateVector(FVector(160,0,0));FVector Hatch=At+Side;Hatch.Z=SurfaceHeight(Hatch.X,Hatch.Y)+6;
            if(auto* Cache=Item(FString::Printf(TEXT("waterservice/%d/%d"),R.Coord.X,R.Coord.Y),TEXT("siltcache"),TEXT("Open buried irrigation service hatch"),Hatch)){
                Cache->SetOwner(&R);R.Residents.Add(Cache);
            }
        }
        break;
    }
}
