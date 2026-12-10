#include "../Source/EARTHtotaled/ETControllerMath.h"
#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{
    int Checks=0;
    void Check(bool Condition,const char* Message)
    {
        ++Checks;if(!Condition){std::cerr<<"FAIL: "<<Message<<'\n';std::exit(1);}
    }
    bool Near(float A,float B,float Epsilon=.001f){return std::abs(A-B)<Epsilon;}
}

int main()
{
    using namespace ETControllerMath;
    auto S=Radial(.1f,.1f,.18f);
    Check(S.X==0&&S.Y==0,"diagonal resting drift stays inside the radial dead zone");
    S=Radial(.6f,0,.2f);
    Check(Near(S.X,.5f)&&S.Y==0,"remaining stick travel is rescaled after the dead zone");
    S=Radial(1,1,.18f);
    Check(Near(std::sqrt(S.X*S.X+S.Y*S.Y),1),"diagonal movement cannot exceed full speed");
    Check(Near(S.X,S.Y),"radial correction preserves direction");
    S=Radial(-.6f,0,.2f);
    Check(Near(S.X,-.5f),"negative movement is symmetric");
    S=Radial(std::numeric_limits<float>::quiet_NaN(),1,.2f);
    Check(S.X==0&&S.Y==0,"invalid input cannot corrupt movement");
    S=Radial(4,-4,.2f);
    Check(Near(std::sqrt(S.X*S.X+S.Y*S.Y),1),"out-of-range hardware values remain bounded");
    for(const int FPS:{30,60,120,144}){
        float Turn=0;for(int I=0;I<FPS;++I)Turn+=LookDegrees(1,120,1.f/FPS);
        Check(Near(Turn,120,.003f),"a full-stick one-second turn is independent of frame rate");
    }
    Check(LookDegrees(1,120,-1)==0,"negative frame time cannot reverse view input");
    Check(Near(LookDegrees(1,120,10),12),"a long stall cannot cause an unbounded view jump");

    Repeat R;
    Check(R.Step(1,0)==1,"navigation responds on first tilt");
    Check(R.Step(1,.1)==0,"navigation does not repeat before initial delay");
    Check(R.Step(1,.36)==1,"navigation repeats at the initial deadline");
    Check(R.Step(1,.4)==0,"navigation respects the repeat interval");
    Check(R.Step(1,.5)==1,"navigation repeats after its interval");
    Check(R.Step(-1,.51)==-1,"opposite direction responds immediately");
    Check(R.Step(0,.52)==0&&R.Step(1,.53)==1,"release rearms immediate navigation");
    Check(R.Step(1,100)==1&&R.Step(1,100)==0,"returning after a stall emits one step, not a backlog");

    ButtonGate B;
    Check(B.Press(0),"initial confirm button is accepted");
    B.Transition();
    Check(!B.Press(0),"held confirm cannot become jump after closing the menu");
    Check(B.Press(3),"an unrelated new button remains usable after a transition");
    B.Release(0);
    Check(B.Press(0),"released and repressed confirm is accepted");
    B.Transition();B.Transition();
    Check(!B.Press(3),"nested transitions preserve blocking until release");
    B.Release(3);Check(B.Press(3),"nested menus do not permanently lock a button");
    Check(!B.Press(99),"invalid button indices are rejected safely");
    B.Reset();Check(B.Held==0&&B.Blocked==0,"disconnect cleanup clears stale digital state");
    bool Waiting=true;
    Check(!NeutralReady(Waiting,1,0,.18f),"held movement is blocked across menu transitions");
    Check(NeutralReady(Waiting,.05f,0,.18f),"recentering rearms movement");
    Check(NeutralReady(Waiting,1,0,.18f),"intentional movement works after rearming");
    std::cout<<"Controller input rules: "<<Checks<<" checks passed\n";
}
