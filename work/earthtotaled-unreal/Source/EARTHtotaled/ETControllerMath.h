#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Engine-independent input rules. These are shared by the native controller
// and the executable controller regression tests.
namespace ETControllerMath
{
    struct Stick { float X=0, Y=0; };

    inline Stick Radial(float X,float Y,float DeadZone)
    {
        if(!std::isfinite(X)||!std::isfinite(Y)) return {};
        X=std::clamp(X,-1.f,1.f); Y=std::clamp(Y,-1.f,1.f);
        DeadZone=std::clamp(DeadZone,0.f,.95f);
        const float Length=std::sqrt(X*X+Y*Y);
        if(Length<=DeadZone||Length<=0) return {};
        const float Scale=std::clamp((Length-DeadZone)/(1.f-DeadZone),0.f,1.f)/Length;
        return {X*Scale,Y*Scale};
    }

    inline float LookDegrees(float Axis,float DegreesPerSecond,float Delta)
    {
        if(!std::isfinite(Axis)||!std::isfinite(Delta)) return 0;
        return Axis*DegreesPerSecond*std::clamp(Delta,0.f,.1f);
    }

    struct Repeat
    {
        int Direction=0;
        double Next=0;
        void Reset() {Direction=0;Next=0;}
        int Step(int Requested,double Now)
        {
            if(!Requested){Reset();return 0;}
            if(Requested!=Direction){Direction=Requested;Next=Now+.36;return Requested;}
            if(Now+1e-8<Next)return 0;
            // No burst of queued repeats after alt-tab or a long frame.
            Next=Now+.14;return Requested;
        }
    };

    struct ButtonGate
    {
        std::uint32_t Held=0,Blocked=0;
        bool Press(unsigned Index)
        {
            if(Index>=32)return false;
            const auto Bit=std::uint32_t(1)<<Index;
            if(Held&Bit)return false;
            Held|=Bit;
            return (Blocked&Bit)==0;
        }
        void Release(unsigned Index)
        {
            if(Index>=32)return;
            const auto Bit=std::uint32_t(1)<<Index;
            Held&=~Bit;Blocked&=~Bit;
        }
        void Transition(){Blocked|=Held;}
        void Reset(){Held=Blocked=0;}
    };

    inline bool NeutralReady(bool& Waiting,float X,float Y,float DeadZone)
    {
        if(Waiting&&X*X+Y*Y<=DeadZone*DeadZone)Waiting=false;
        return !Waiting;
    }
}
