#pragma once

// Engine-independent globe math, also used by the native title-screen checks.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ETTitle
{
    constexpr double Pi=3.14159265358979323846, Rad=Pi/180., GlobeRadius=.467;
    struct Geo { double Lat=0, Lon=0; };
    struct Projection { double X=0, Y=0, Depth=0; };
    inline double Wrap(double Longitude) {
        if(!std::isfinite(Longitude)) return 0;
        double Value=std::fmod(Longitude+180.,360.);
        return (Value<0?Value+360.:Value)-180.;
    }
    inline int Threat(Geo P){
        const double Signal=std::sin(2.*P.Lat*Rad+.4)*std::cos(P.Lon*2.*Rad)+.38*std::cos((3.*P.Lon-P.Lat)*Rad);
        return Signal>.54?2:Signal>-.32?1:0;
    }
    inline bool Valid(Geo P) {return std::isfinite(P.Lat)&&std::isfinite(P.Lon)&&P.Lat>=-80&&P.Lat<=80&&P.Lon>=-180&&P.Lon<=180;}
    inline Projection Project(Geo P,Geo Camera) {
        const double L=Wrap(P.Lon-Camera.Lon)*Rad,A=P.Lat*Rad,C=Camera.Lat*Rad;
        return {std::cos(A)*std::sin(L),std::sin(A)*std::cos(C)-std::cos(A)*std::cos(L)*std::sin(C),
            std::sin(A)*std::sin(C)+std::cos(A)*std::cos(L)*std::cos(C)};
    }
    inline bool Unproject(double X,double Y,Geo Camera,Geo& Result) {
    // Validate before Wrap can sanitize a nonfinite camera longitude into zero.
    if(!Valid(Camera)) return false;
        const double R=X*X+Y*Y;
    if(!std::isfinite(R)||R>1.+1.e-12) return false;
        const double Z=std::sqrt(std::max(0.,1-R)),C=Camera.Lat*Rad;
    Geo Candidate{std::asin(std::clamp(Y*std::cos(C)+Z*std::sin(C),-1.,1.))/Rad,
            Wrap(Camera.Lon+std::atan2(X,Z*std::cos(C)-Y*std::sin(C))/Rad)};
    // Roundtripping the inclusive +/-80-degree boundary can add a few ulps.
    // Only absorb numerical error; genuinely inaccessible polar caps stay invalid.
    if(!std::isfinite(Candidate.Lat)||std::abs(Candidate.Lat)>80.+1.e-9) return false;
    Candidate.Lat=std::clamp(Candidate.Lat,-80.,80.);
    if(!Valid(Candidate)) return false;
    Result=Candidate;
    return true;
    }
    inline double Distance(Geo A,Geo B) {
        const double C=std::sin(A.Lat*Rad)*std::sin(B.Lat*Rad)+std::cos(A.Lat*Rad)*std::cos(B.Lat*Rad)*std::cos(Wrap(A.Lon-B.Lon)*Rad);
        return std::acos(std::clamp(C,-1.,1.))/Rad;
    }
    inline Geo Approach(Geo Camera,Geo Target,double Seconds,bool ReduceMotion) {
        if(ReduceMotion) return Target;
        const double Blend=1.-std::exp(-6.*std::clamp(Seconds,0.,.1));
        return {Camera.Lat+(Target.Lat-Camera.Lat)*Blend,Wrap(Camera.Lon+Wrap(Target.Lon-Camera.Lon)*Blend)};
    }
    inline Geo LegacyLocation(int Slot) {
        // Stable and well separated; reading an old survivor never rewrites its terrain or checkpoint.
        constexpr Geo Places[]={{43,-85},{15,-34},{-6,36},{8,147},{-27,118},{40,19},{-24,-67},{56,90},{-38,12},{30,-143}};
        return Places[std::clamp(Slot,1,10)-1];
    }
}
