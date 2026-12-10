#pragma once

#include "CoreMinimal.h"

class AETWorld;
class AETRegion;

namespace ETWatershed
{
    enum EPlace { Head, Mill, Lake, Dam, Ferry, Port, Gallery, Reserve, Count };
    const TCHAR* Name(EPlace Place);

    // A longitudinal survey of the pre-collapse valley. Heights and distances are centimetres.
    struct FSection { double Bed=0, Center=0, Width=0, Road=0, RoadZ=0; };
    struct FGround { double Height=0, Clay=0, Salt=0; bool Open=false; };
    struct FPlan
    {
        static constexpr int Intervals=160;
        static constexpr double Step=1200.;
        TArray<FSection> Sections;
        FVector2D Origin{17000.,-28800.}, Forward{.69,-.72}, Right{.72,.69};
        double Mountain=0, Exposure=0;
        uint32 Signature=0;
        void Generate(int32 Edition,int32 Seed,double Latitude,double Longitude);
        bool Active() const { return !Sections.IsEmpty(); }
        FVector2D XY(double Along,double Across) const {return Origin+Along*Forward+Across*Right;}
        FVector2D Local(FVector2D P) const {P-=Origin;return {P|Forward,P|Right};}
        FSection Section(double Along) const;
        FGround Ground(FVector2D P,double Original) const;
        FVector2D Place(EPlace Key) const;
        FVector Pocket(int Index) const;
        bool Underground(FVector2D P) const;
        bool Hot(FVector2D P,double Depth) const;
        FVector2D Road(double Along) const {return XY(Along,Section(Along).Road);}
        bool Clear(FVector2D P,double Margin=0) const;
        bool StructureAt(FVector2D P,double Margin) const;
    };
    void Dress(AETRegion& Region);
    void DistantView(AETWorld& World,FVector Camera);
    void UpdateOpening(AETWorld& World);
    bool RepairRail(AETWorld& World);
    bool WatchTarget(const AETWorld& World,FVector From,FVector& Position,FString& Label);
}
