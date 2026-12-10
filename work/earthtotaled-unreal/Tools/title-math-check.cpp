// Standalone checks of the production title math. No Unreal runtime required.
// g++ -std=c++17 -O2 Tools/title-math-check.cpp -o /tmp/et-title-math-check
// /tmp/et-title-math-check
#include "../Source/EARTHtotaled/ETTitleMath.h"
#include <array>
#include <iostream>
#include <limits>
#include <string>

namespace {
    int Checks=0, Failures=0;
    void Check(bool Pass,const std::string& Message) {
        ++Checks;
        if(!Pass) {++Failures;std::cerr<<"FAIL: "<<Message<<'\n';}
    }
    bool Near(double A,double B,double Epsilon=1.e-8) {
        return std::isfinite(A)&&std::isfinite(B)&&std::abs(A-B)<=Epsilon;
    }
    bool SamePlace(ETTitle::Geo A,ETTitle::Geo B,double Epsilon=1.e-8) {
        return Near(A.Lat,B.Lat,Epsilon)&&Near(ETTitle::Wrap(A.Lon-B.Lon),0.,Epsilon);
    }
}

int main() {
    using namespace ETTitle;
    const double NaN=std::numeric_limits<double>::quiet_NaN();
    const double Infinity=std::numeric_limits<double>::infinity();

    Check(Near(Wrap(180),-180)&&Near(Wrap(-180),-180),"dateline has one canonical representation");
    Check(Near(Wrap(540),-180)&&Near(Wrap(-541),179),"multiple positive/negative rotations wrap");
    Check(Near(Wrap(NaN),0)&&Near(Wrap(Infinity),0),"invalid longitude sanitization is finite");
    Check(Near(Wrap(-179-179),2)&&Near(Wrap(179-(-179)),-2),"shortest path crosses the dateline by two degrees");
    Check(Valid({80,180})&&Valid({-80,-180}),"allowed latitude and longitude boundary coordinates");
    Check(!Valid({80.001,0})&&!Valid({-80.001,0})&&!Valid({0,180.001}),"archive location limits");
    Check(!Valid({NaN,0})&&!Valid({0,NaN})&&!Valid({Infinity,0})&&!Valid({0,-Infinity}),"nonfinite metadata is invalid");

    const std::array<Geo,8> Cameras={Geo{0,0},Geo{10,-35},Geo{43,-85},Geo{-6,36},
        Geo{8,147},Geo{80,179},Geo{-80,-179},Geo{0,180}};
    int RoundTrips=0;
    for(const auto Camera:Cameras) {
        const auto Center=Project(Camera,Camera);
        Check(Near(Center.X,0)&&Near(Center.Y,0)&&Near(Center.Depth,1),"selected save projects to globe center");
        Geo CenterBack;
        Check(Unproject(0,0,Camera,CenterBack)&&SamePlace(CenterBack,Camera),"center reticle returns camera location");
        for(int Latitude=-80;Latitude<=80;Latitude+=10) {
            for(int Longitude=-180;Longitude<180;Longitude+=15) {
                const Geo Point{double(Latitude),double(Longitude)};
                const auto Projected=Project(Point,Camera);
                Check(Near(Projected.X*Projected.X+Projected.Y*Projected.Y+Projected.Depth*Projected.Depth,1.,1.e-10),
                    "projection stays on the unit sphere");
                if(Projected.Depth<=1.e-5)continue;
                Geo Back;
                const bool Accepted=Unproject(Projected.X,Projected.Y,Camera,Back);
                ++RoundTrips;
                Check(Accepted&&SamePlace(Back,Point,1.e-6),
                    "visible save roundtrip at lat="+std::to_string(Latitude)+" lon="+std::to_string(Longitude)+
                    " camera="+std::to_string(Camera.Lat)+","+std::to_string(Camera.Lon));
            }
        }
    }
    Check(Project({0,180},{0,0}).Depth<-.99999,"opposite-side pins are hidden by backface depth");
    Check(Near(Project({0,90},{0,0}).Depth,0),"horizon has zero depth");
    Check(Project({0,80},{0,0}).Depth>.13&&Project({0,85},{0,0}).Depth<.13,"pin visibility margin excludes the thin limb");
    Geo Output{12,34};
    Check(!Unproject(1.01,0,{0,0},Output)&&SamePlace(Output,{12,34}),"outside-disk clicks cannot change location");
    Check(!Unproject(NaN,0,{0,0},Output)&&!Unproject(0,Infinity,{0,0},Output),"nonfinite screen positions are rejected");
    Check(!Unproject(0,1,{0,0},Output)&&!Unproject(0,-1,{0,0},Output),"new-save placement rejects inaccessible polar caps");
    Check(!Unproject(0,0,{NaN,0},Output),"nonfinite camera latitude is rejected");
    Check(!Unproject(0,0,{0,NaN},Output),"nonfinite camera longitude is rejected");
    Check(!Unproject(0,0,{0,Infinity},Output),"infinite camera longitude is rejected");
    Check(!Unproject(0,0,{80.001,0},Output)&&!Unproject(0,0,{0,180.001},Output),"out-of-bounds camera metadata is rejected");
    Check(SamePlace(Output,{12,34}),"rejected coordinates leave the previous selection intact");
    const double AboveAllowedCap=std::sin(80.001*Rad);
    Check(!Unproject(0,AboveAllowedCap,{0,0},Output),"numeric pole tolerance cannot admit an inaccessible cap");
    Check(Unproject(1.,0,{0,0},Output)&&SamePlace(Output,{0,90}),"finite horizon position remains selectable");

    Check(Near(Distance({0,0},{0,90}),90)&&Near(Distance({0,0},{0,180}),180),"known quarter/half globe distances");
    Check(Near(Distance({0,179},{0,-179}),2,1.e-6),"distance respects longitude seam");
    Check(Near(Distance({43,-85},{8,147}),Distance({8,147},{43,-85})),"distance is symmetric");
    Check(Distance({10,20},{10,20})<1.e-5,"same place has effectively zero distance");

    Geo Moving{0,179};
    const Geo Destination{0,-179};
    const auto First=Approach(Moving,Destination,1./60.,false);
    Check(Wrap(First.Lon-Moving.Lon)>0&&Wrap(First.Lon-Moving.Lon)<2,"selection eases over the short dateline route");
    Check(SamePlace(Approach(Moving,Destination,0,false),Moving),"zero delta does not move camera");
    Check(SamePlace(Approach(Moving,Destination,-1,false),Moving),"negative delta does not reverse motion");
    Check(SamePlace(Approach(Moving,Destination,20,false),Approach(Moving,Destination,.1,false)),"long frame is bounded");
    Check(SamePlace(Approach(Moving,Destination,.01,true),Destination),"reduced motion snaps directly to target");
    Geo Sixty{10,-35},Thirty=Sixty;
    for(int I=0;I<60;++I)Sixty=Approach(Sixty,{43,-85},1./60.,false);
    for(int I=0;I<30;++I)Thirty=Approach(Thirty,{43,-85},1./30.,false);
    Check(SamePlace(Sixty,Thirty,1.e-8),"selection easing is independent of normal frame rate");
    for(const double Pole:{-80.,80.}) {
        Moving={-Pole,179};
        for(int I=0;I<300;++I) {
            Moving=Approach(Moving,{Pole,-179},1./60.,false);
            Check(Valid(Moving),"camera stays within allowed pole clamp throughout selection");
        }
        Check(SamePlace(Moving,{Pole,-179},1.e-6),"camera converges at allowed pole limit");
    }

    for(int Slot=1;Slot<=10;++Slot) {
        const auto Place=LegacyLocation(Slot);
        Check(Valid(Place)&&SamePlace(Place,LegacyLocation(Slot)),"legacy location is deterministic and valid");
        for(int Previous=1;Previous<Slot;++Previous)
            Check(Distance(Place,LegacyLocation(Previous))>=8.,"legacy saves have distinct selectable locations");
    }
    Check(SamePlace(LegacyLocation(0),LegacyLocation(1))&&SamePlace(LegacyLocation(-100),LegacyLocation(1)),"low slot indices clamp safely");
    Check(SamePlace(LegacyLocation(11),LegacyLocation(10))&&SamePlace(LegacyLocation(999999),LegacyLocation(10)),"high slot indices clamp safely");

    std::cout<<"ET title math: "<<Checks<<" checks, "<<RoundTrips<<" visible roundtrips, "<<Failures<<" failures\n";
    return Failures?1:0;
}
