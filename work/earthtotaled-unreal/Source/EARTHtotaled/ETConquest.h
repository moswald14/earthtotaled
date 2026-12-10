#pragma once

#include "CoreMinimal.h"
#include "ETConquest.generated.h"

class AETWorld;
class UETSave;

UENUM()
enum class EETCityWork : uint8 { Unassigned, Farm, Water, Candybar, Attack };

USTRUCT()
struct FETCityWorkshop
{
    GENERATED_BODY()
    UPROPERTY() EETCityWork Role=EETCityWork::Unassigned;
    UPROPERTY() double Seconds=0;
    UPROPERTY() int32 Rations=0;
    UPROPERTY() int32 Bottles=0;
    UPROPERTY() int32 Wrappers=0;
};

// Only a dispatched party can own a road contact. Zero side means a clear road.
USTRUCT()
struct FETRoadContact
{
    GENERATED_BODY()
    UPROPERTY() int32 Side=0;
    UPROPERTY() float StopLeft=0;
    UPROPERTY() float Health=0;
    UPROPERTY() float Beat=0;
    UPROPERTY() int32 Exchanges=0;
    UPROPERTY() bool Blocked=false;
    UPROPERTY() bool Called=false;
};

/** Rail command is independent of Kit's campaign. Defaults also describe a pre-command save. */
USTRUCT()
struct FETConquestState
{
    GENERATED_BODY()
    UPROPERTY() bool Active=false;
    UPROPERTY() bool HeardCall=false;
    UPROPERTY() bool Won=false;
    UPROPERTY() bool VictorySeen=false;
    UPROPERTY() int32 HeldMask=0;
    UPROPERTY() int32 Soldiers=0;
    UPROPERTY() int32 Ordered=INDEX_NONE;
    UPROPERTY() int32 From=INDEX_NONE;
    UPROPERTY() int32 MarchTo=INDEX_NONE;
    UPROPERTY() int32 MarchStrength=0;
    UPROPERTY() int32 Incoming=0;
    UPROPERTY() int32 ReliefFrom=INDEX_NONE;
    UPROPERTY() int32 ReliefTo=INDEX_NONE;
    UPROPERTY() float ReliefLeft=0;
    UPROPERTY() float MarchDuration=0;
    UPROPERTY() float MarchLeft=0;
    UPROPERTY() float Training=0;
    UPROPERTY() float BattleTime=0;
    UPROPERTY() int32 EngagementKills=0;
    UPROPERTY() double Remainder=0;
    // Zero identifies the original shared recruiting clock and quick rail travel.
    UPROPERTY() int32 RulesVersion=0;
    UPROPERTY() int32 StoryReport=0;
    UPROPERTY() int32 LegacyRosterMask=0;
    UPROPERTY() TMap<int32,int32> MusterAt;
    UPROPERTY() int32 Volley=0;
    UPROPERTY() TArray<double> RecruitElapsed;
    UPROPERTY() TArray<int32> ReservesByCity;
    UPROPERTY() TArray<float> WatchHealth;
    UPROPERTY() TMap<int32,FVector> WatchPositions;
    UPROPERTY() TMap<int32,FVector> WalkerPositions;
    UPROPERTY() TMap<int32,FETCityWorkshop> Workshops;
    UPROPERTY() FETRoadContact MainRoad;
    UPROPERTY() FETRoadContact ReliefRoad;
    UPROPERTY() float ReliefWound=0;
    UPROPERTY() float RadioRest=0;
};

namespace ETConquest
{
    constexpr int WestCenter=16,EastCenter=17,Apex=18,Sites=Apex+1;
    constexpr int MinimumSquad=2,MaximumSquad=8,MaxDefenders=14;
    constexpr float WalkSpeed=320.f,WatchMaxHealth=100.f,RecruitPeriod=1800.f;
    constexpr float RifleDamage=13.f,RifleInterval=3.f,WalkerDamage=28.f;
    FIntPoint Cell(int SiteId);
    int Site(FIntPoint Town);
    const TCHAR* Name(int SiteId);
    FVector2D Objective(int SiteId);
    float MarchSeconds(const UETSave& S,int From,int To);
    FVector2D ColumnPosition(const UETSave& S,float LookAheadSeconds=0);
    FVector2D ReliefPosition(const UETSave& S,float LookAheadSeconds=0);
    bool Held(const UETSave& S,int SiteId);
    int HeldCount(const UETSave& S);
    int ReservesAt(const UETSave& S,int SiteId);
    bool Available(const UETSave& S,int SiteId);
    int Target(const UETSave& S);
    bool Order(UETSave& S,int SiteId);
    int ReinforceCount(const UETSave& S);
    int Reinforce(UETSave& S);
    float TrainingSeconds(const UETSave& S);
    float CityRecruitLeft(const UETSave& S,int SiteId);
    float NextRecruitLeft(const UETSave& S);
    float SoldierHealth(const UETSave& S,int File);
    void CommitDefense(UETSave& S,int SiteId);
    int DefenseCount(const UETSave& S,int SiteId,int OrdinaryRoster);
    int WalkerProtection(const UETSave& S,int SiteId);
    float WalkerMaxHealth(const UETSave& S,int SiteId);
    bool HurtSoldier(AETWorld& World,int SiteId,int File,float Amount);
    bool HurtRelief(UETSave& Save,float Amount);
    bool Valid(const UETSave& S);
    void Migrate(UETSave& S);
    void Begin(AETWorld& World);
    void Advance(AETWorld& World,float Delta);
    bool TrySecure(AETWorld& World,int SiteId);
    bool LoseSoldier(AETWorld& World,int SiteId,int File=INDEX_NONE);
    void CheckRules(TFunctionRef<void(bool,const FString&)> Check);
}
