#pragma once
#include "ETField.h"
#include "ETTerrainMath.h"

namespace ETNature {
    struct FGroundFinish {FVector2D UV;FLinearColor Color;};
    inline FGroundFinish GroundFinish(const AETWorld& World,double X,double Y) {
        const auto& S=*World.State;const uint32 Seed=S.Seed;
        const double Broad=ETMath::Noise(X/4220.,Y/3810.,Seed+547u),Fine=ETMath::Noise(X/1070.,Y/1390.,Seed+557u);
        const double Depth=World.DryDepth(X,Y);
        double Rim=3.,Bank;
        if(Depth>16.) ETField::Basin({X,Y},S.Seed,Bank,Rim,S.NaturalWorld);
        const auto Valley=World.Watershed.Ground({X,Y},0.);
        const float Clay=FMath::Max(float(Valley.Clay),float(FMath::SmoothStep(16.,130.,Depth)));
        const double Main=FMath::Max(0.,1.-FMath::Abs(Rim-.86-.027*Fine)/.105);
        const double Strand=FMath::Max(0.,1.-FMath::Abs(Rim-.65-.035*Broad)/.072);
        const float Salt=FMath::Max(float(Valley.Salt),float(Clay*(.69+.19*Fine)*FMath::Max(Main,.54*Strand)));
        return {FVector2D(X/400.+.42*Broad+.13*Fine,Y/400.-.35*Broad+.09*Fine),FLinearColor(Clay,Salt,.5+.32*Broad+.18*Fine,1)};
    }
}
