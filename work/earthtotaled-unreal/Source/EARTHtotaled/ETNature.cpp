#include "ETNature.h"
#include "ETRing.h"
#include "ETCityscape.h"
#include "ETGame.h"
#include "ETGeology.h"
#include "ETWake.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Misc/DateTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void UETSave::SeedNewWorld(bool RepeatableTest,int32 PreviousSeed)
{
    NaturalWorld=true;InfestedEdition=1;OwnsBorer=false;OwnsJet=false;
    WatershedEdition=1;FrameLimit=60;
    const TCHAR* Args=FCommandLine::Get();
    int32 TestSeed=0;
    const bool IsWorldTrial=FCString::Strifind(Args,TEXT("-ETWakeTest="))||FParse::Param(Args,TEXT("ETRingRide"));
    if(IsWorldTrial&&FCString::Strifind(Args,TEXT("-UserDir="))&&
        FParse::Value(Args,TEXT("ETTestWorldSeed="),TestSeed)&&TestSeed>0){Seed=TestSeed;return;}
    if(RepeatableTest) {Seed=84371;return;}
    static uint32 Sequence=0;
    static int32 LastSeed=0;
    const uint64 Now=uint64(FDateTime::UtcNow().GetTicks()),Cycles=FPlatformTime::Cycles64();
    const uint32 TimeBits=ETMath::Mix(uint32(Now))^ETMath::Mix(uint32(Now>>32))^uint32(Cycles)^uint32(Cycles>>32);
    do {Seed=1+int32(ETMath::Mix(TimeBits^++Sequence)%uint32(MAX_int32-1));} while(Seed==PreviousSeed||Seed==LastSeed);
    LastSeed=Seed;
}

void AETRegion::PrepareClearings()
{
    FloraClearings.Reset();
    const FVector2D Origin(GetActorLocation());
    const FBox2D Bounds(Origin,Origin+FVector2D(World->RegionSize));
    auto Keep=[&](FVector2D P,double Radius) {
        if(Bounds.ComputeSquaredDistanceToPoint(P)<=FMath::Square(Radius+350.)) FloraClearings.Emplace(FVector(P,0),Radius);
    };
    for(const FName Node:{FName("tracks"),FName("fernfold"),FName("paws"),FName("liftfold"),FName("evac"),FName("strike"),FName("dispatch"),FName("roadgate")})
        Keep(ETWake::Location(World->State->Wake,Node),680.);
    for(int I=0;I<2;++I) {
        FVector Meadow;if(DeerMeadow(I,Meadow))Keep(FVector2D(Meadow),1050.);
        Keep(FVector2D(World->HouseAnchor(Coord,I)),2460.);
    }
    FVector Den;if(BearDen(Den))Keep(FVector2D(Den),1180.);
    if(World->State->NaturalWorld) {
        // The first three stage-four draws choose wilderness encounter origins.
        // Reserve sightlines without advancing the residents' random stream.
        FRandomStream Encounters(World->SeedFor(Coord));
        for(int I=0;I<5;++I) {
            const FVector Site=GetActorLocation()+FVector(Encounters.FRandRange(3000,29000),Encounters.FRandRange(3000,29000),0);
            if(I<3&&Site.Size2D()>20000.)Keep(FVector2D(Site),720.);
        }
        for(int I=0;I<3;++I) {
            const FVector Site=GetActorLocation()+FVector(Encounters.FRandRange(1500,30000),Encounters.FRandRange(1500,30000),0);
            if(Site.Size2D()>20000.)Keep(FVector2D(Site),285.);
        }
    }
    for(const auto& B:World->State->Builds) {
        const FVector Extent=AETConstruction::Extents(B.Value.Piece);
        Keep(FVector2D(B.Value.Anchor),FVector2D(Extent).Size()+155.);
    }
}
bool AETRegion::InFloraClearing(FVector2D XY,double Margin) const
{
    if(World->Watershed.Clear(XY,Margin)||ETRing::NearWatershedTrack(XY,540.+Margin,World->State->RailSeed())||ETCityscape::OnCivicGround(XY,World->State->Seed,World->State->RailSeed(),Margin+150.))return true;
    for(const auto& C:FloraClearings) if(FVector2D::DistSquared(XY,FVector2D(C.Center))<FMath::Square(C.W+Margin))return true;
    return false;
}
void AETRegion::ScatterWoodland(UHierarchicalInstancedStaticMeshComponent* const Trees[],
    UHierarchicalInstancedStaticMeshComponent* Trunks,UHierarchicalInstancedStaticMeshComponent* Rocks,
    UHierarchicalInstancedStaticMeshComponent* Grass,UHierarchicalInstancedStaticMeshComponent* Weeds)
{
    const FVector Origin=GetActorLocation();
    const uint32 Seed=World->State->Seed;
    const uint32 ForestSeed=World->SeedFor(Coord,40271);
    auto Available=[&](FVector2D P,bool Tall) {
        return !World->InCity(FVector(P,0))&&!InFloraClearing(P,Tall?220.:0.)&&
            !OnHighway(P,Tall?270.:42.)&&!InHighwayGrounds(P,Tall?210.:35.)&&
            !ETWake::Reserved(World->State->Wake,P,Tall?160.:0.)&&World->Geology->SurfaceOpening(P.X,P.Y)>70.;
    };
    const int Candidates=World->State->NaturalWorld?1120:0;
    for(int I=0;I<Candidates;++I) {
        FRandomStream Forest(ETMath::Mix(ForestSeed^uint32(I)));
        const double X=Forest.FRand()*World->RegionSize,Y=Forest.FRand()*World->RegionSize;
        const FVector2D P(Origin.X+X,Origin.Y+Y);
        const double Grove=ETNature::Grove(P.X,P.Y,Seed);
        if(Forest.FRand()>.025+.62*FMath::SmoothStep(-.34,.62,Grove)||!Available(P,true))continue;
        if(World->DryDepth(P.X,P.Y)>132.||World->State->Consumed.Contains(World->TreeId(FVector(P,0))))continue;
        const double Birch=ETMath::Noise(P.X/5100.,P.Y/5900.,Seed+244u);
        const float Pick=Forest.FRand();
        const int Species=Pick<.065?0:Pick<.23+.17*Birch?3:Pick<.61-.11*Birch?2:1;
        const double Size=Forest.FRandRange(.67,1.39),Width=Size*Forest.FRandRange(.78,1.20);
        const FRotator Lean(Forest.FRandRange(-4.5,4.5),Forest.FRandRange(0,360),Forest.FRandRange(-3.5,3.5));
        const FTransform T(Lean,FVector(X,Y,World->SurfaceHeight(P.X,P.Y)-5),FVector(Width,Width*Forest.FRandRange(.9,1.1),Size*Forest.FRandRange(.88,1.21)));
        Trees[Species]->AddInstance(T);Trunks->AddInstance(T);
    }
    const uint32 FloorSeed=World->SeedFor(Coord,41207);
    for(int I=World->State->NaturalWorld?0:365;I<3150;++I) {
        FRandomStream Floor(ETMath::Mix(FloorSeed^uint32(I)));
        const double X=Floor.FRand()*World->RegionSize,Y=Floor.FRand()*World->RegionSize;
        const FVector2D P(Origin.X+X,Origin.Y+Y);
        const bool Stone=I<365;
        const double Patch=Stone?ETMath::Noise(P.X/2110.,P.Y/1320.,Seed+517u):ETNature::Cover(P.X,P.Y,Seed);
        const double Chance=Stone?.03+.62*FMath::SmoothStep(.03,.74,Patch):.035+.90*FMath::SmoothStep(-.43,.56,Patch);
        if(Floor.FRand()>Chance||!Available(P,Stone))continue;
        const double Dry=World->DryDepth(P.X,P.Y);
        if(!Stone&&Dry>90&&Floor.FRand()<.92)continue;
        const double Scale=Stone?Floor.FRandRange(.37,1.35):Floor.FRandRange(.63,1.50);
        const FVector S(Scale*Floor.FRandRange(.81,1.22),Scale*Floor.FRandRange(.8,1.18),Scale*Floor.FRandRange(Stone?.50:.79,Stone?1.04:1.19));
        const FRotator Tilt(Floor.FRandRange(-7,7),Floor.FRandRange(0,360),Floor.FRandRange(-5,5));
        auto* Mesh=Stone?Rocks:(Floor.FRand()<.10+.16*FMath::Max(0.,Patch)?Weeds:Grass);
        Mesh->AddInstance(FTransform(Tilt,FVector(X,Y,World->SurfaceHeight(P.X,P.Y)-(Stone?9.:2.)),S));
    }
}
