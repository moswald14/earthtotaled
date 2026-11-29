#pragma once
#include "ETTerrainMath.h"

namespace ETNature {
// World-space fields cross streaming boundaries. Canopy and understory share gaps,
// while the finer field makes grasses collect along the fringes of a grove.
inline double Grove(double X,double Y,uint32_t Seed) {
    const double Bend=ETMath::Noise(X/12600.,Y/14800.,Seed+319u)*1740.;
    return .69*ETMath::Noise((X+Bend)/4360.,(Y-.6*Bend)/3060.,Seed+373u)
          +.31*ETMath::Noise((X-Bend*.4)/1850.,(Y+Bend)/1630.,Seed+379u);
}
inline double Cover(double X,double Y,uint32_t Seed) {
    return .50*Grove(X,Y,Seed)+.50*ETMath::Noise(X/847.,Y/663.,Seed+443u);
}
}
