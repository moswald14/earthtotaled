#pragma once
#include "ETGame.h"
namespace ETMuster {
    inline FVector2D Bell(const AETWorld& World,FIntPoint Cell){
        if(Cell.Y==-100000&&Cell.X>=100000&&Cell.X<100000+ETWatershed::Count)
            return World.Watershed.Place(ETWatershed::EPlace(Cell.X-100000))+World.Watershed.Forward*210.;
        return ETNav::Refuge(Cell)+FVector2D(425,325);
    }
    // Both the live street encounter and a distant Rail Command volley refer to these same defender IDs and places.
    inline FVector Position(const AETWorld& W,FIntPoint Cell,int Wave,int I){
        FRandomStream R(W.SeedFor(Cell,9830+I+Wave*17));
        const double X=I%2?3200.:-3200.;
        const double Y=I<4?R.FRandRange(3500.f,6600.f):R.FRandRange(-5000.f,3200.f);
        const auto Center=ETNav::TownOrigin(Cell);
        auto Spot=Center+FVector2D(X+R.FRandRange(-200.f,200.f),Y);
        if(Wave)Spot=ETNav::Refuge(Cell)+FVector2D(X,Y*.45);
        if(W.State->InfestedEdition&&I>=3){
            static const FVector2D Corners[]={{-6200,8250},{5400,4400},{-4200,-4100},{6950,-2000},{-850,6600},{780,-3500}};
            Spot=Center+Corners[(I-3)%6]+FVector2D(R.FRandRange(-450,450),R.FRandRange(-900,900));
        }
        return FVector(Spot,0);
    }
}
