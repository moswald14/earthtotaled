#include "ETGame.h"
#include "ETTitleMath.h"
#include "ETSettlementMuster.h"
#include "ETWake.h"
#include "ETAgentMovement.h"
#include "Engine/World.h"

int UETSave::RegionThreat() const
{
    if(!InfestedEdition||!HasArchiveLocation)return 0;
    return ETTitle::Threat({ArchiveLatitude,ArchiveLongitude});
}
void AETWorld::RingTownBell(FIntPoint Cell)
{
    const auto Spot=ETMuster::Bell(*this,Cell);
    SpatialSound(TEXT("CrossingBell"),FVector(Spot,SurfaceHeight(Spot.X,Spot.Y)+180),1.f,.66f,25000);
    const int Remaining=TownRemaining(Cell);
    if(!Remaining){Say(TEXT("The watch answers / all clear"));return;}
    auto& Town=State->Towns.FindOrAdd(Cell);
    if(State->InfestedEdition&&!Town.InfestationSize)Town.InfestationSize=TownPopulation(Cell,Town.Wave);
    Town.BellUntil=State->Elapsed+150;
    Say(FString::Printf(TEXT("Bell ringing / %d Drained approaching / clear the streets to reclaim"),Remaining));Save();
}
void AETRegion::AddRoamers()
{
    FRandomStream R(World->SeedFor(Coord,12271));FVector Center;
    if(!DeerMeadow(1,Center))return;
    const bool Horde=R.RandRange(0,13)==0;
    const int Count=Horde?R.RandRange(4,7):R.RandRange(1,3);
    for(int I=0;I<Count;++I){
        const FString Key=FString::Printf(TEXT("roamer/%d,%d/%d"),Coord.X,Coord.Y,I);
        const int Type=R.RandRange(0,6);
        const TCHAR* Species=Horde||Type>3?TEXT("walker"):Type==0?TEXT("infected-deer"):Type==1?TEXT("infected-rabbit"):TEXT("rabbit");
        FVector At=Center+FVector(R.FRandRange(-1600,1600),R.FRandRange(-1000,1000),0);
        if(At.Size2D()<24500||World->State->Consumed.Contains(Key)||World->SettledCity(At)||ETWake::Reserved(World->State->Wake,FVector2D(At),1400))continue;
        if(!ETAgentMovement::FindGroundSpawn(*World,At))continue;
        if(auto* A=GetWorld()->SpawnActor<AETAgent>(At,FRotator(0,R.FRandRange(0,360),0))){
            A->SetOwner(this);A->Configure(World,Key,Species);Residents.Add(A);
            A->Phase=Horde?float((World->SeedFor(Coord,12272)%30))+I*.08f:R.FRandRange(0,20);
        }
    }
}
