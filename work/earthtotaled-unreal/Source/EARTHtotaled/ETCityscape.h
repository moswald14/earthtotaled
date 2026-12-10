#pragma once

#include "CoreMinimal.h"

class AETRegion;
class AETWorld;
class AETCharacter;

namespace ETCityscape
{
    enum class EForm : uint8 { Lowland, Timber, Port, Mill, Spires, OldTown, Civic };
    enum class EVenue : uint8 { None, Atom, Bowl, Capitol, Records, Market };
    struct FPlan { EForm Form; FIntPoint Core; int Radius; EVenue Venue; };
    struct FVenue { const TCHAR* Title; const TCHAR* Mesh; const TCHAR* Stock; const TCHAR* Contents; double CacheY; };
    FPlan Plan(FIntPoint Cell,int32 Seed);
    const FVenue& Venue(EVenue Kind);
    const TCHAR* Name(FIntPoint Cell,EVenue Kind);
    FVector2D Address(FIntPoint Cell,int32 RailSeed);
    bool OnCivicGround(FVector2D XY,int32 Seed,int32 RailSeed,double Margin=0.);
    FString CacheId(FIntPoint Cell);
    double TrackClearance(FVector2D XY,int32 RailSeed);
    FString PinLabel(FVector2D XY,int Index,int32 Seed,int32 RailSeed);
    bool BuildLot(AETRegion& Region,const FPlan& Plan,FIntPoint Block,int Side,FVector Base,bool LegacyTall,uint32 Roll);
    void BuildVenue(AETRegion& Region);
    void Trial(AETWorld& World,AETCharacter& Player,const FString& Route);
}
