#include "ETGame.h"
#include "ETWatershedSettlement.h"
#include "ETIntaglioPaths.h"
#include "ETAgentMovement.h"
#include "ETConquest.h"
#include "ETSettlementMuster.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"

void AETRegion::AddIndustrialBay()
{
    auto& W=*World;const auto& Plan=W.Watershed;
    if(!W.State->InfestedEdition||!Plan.Active())return;
    const FVector Origin=GetActorLocation();const double Yaw=FVector(Plan.Forward,0).Rotation().Yaw;
    const auto Rot=FRotator(0,Yaw,0);
    auto Owns=[&](FVector2D P){return int32(FMath::FloorToDouble(P.X/W.RegionSize))==Coord.X&&int32(FMath::FloorToDouble(P.Y/W.RegionSize))==Coord.Y;};
    for(auto Village:{ETWatershed::Mill,ETWatershed::Ferry}){
        const int V=int(Village);const auto Town=Plan.Place(Village);
        const auto Cell=FIntPoint(100000+V,-100000);
        const FString Prefix=FString::Printf(TEXT("county/%d/"),V);
        const auto BellAt=ETMuster::Bell(W,Cell);
        if(Owns(BellAt)){
            auto& State=W.State->Towns.FindOrAdd(Cell);
            if(State.InfestationSize<=0)State.InfestationSize=W.TownPopulation(Cell);
            if(auto* Bell=W.Item(Prefix+TEXT("bell"),TEXT("reclamation-bell"),TEXT("Ring the county Reclamation Bell"),FVector(BellAt,W.SurfaceHeight(BellAt.X,BellAt.Y)))){
                Bell->Destination=FVector(Cell.X,Cell.Y,0);Residents.Add(Bell);
            }
        }
        const auto Yard=Town+Plan.Forward*4950.+Plan.Right*1850.;
        // The open end faces the street. Stock and machinery can be reached on foot.
        if(Owns(Yard)){
            const FVector Floor(Yard,W.SurfaceHeight(Yard.X,Yard.Y)+6.);
            auto Pos=[&](double X,double Y,double Z){return Floor+Rot.RotateVector({X,Y,Z});};
            auto Block=[&](const TCHAR* Mat,FVector At,FVector Scale){
                if(auto* Part=W.Static(TEXT("SM_Block"),Mat,At,Scale,Rot))Residents.Add(Part);
            };
            Block(TEXT("Concrete"),Pos(0,0,-12),{18,11,.24});
            auto* Shell=NewObject<UProceduralMeshComponent>(this);Shell->SetupAttachment(GetRootComponent());
            Shell->SetMaterial(0,W.Material(TEXT("Steel")));Shell->bUseComplexAsSimpleCollision=true;
            Shell->SetCollisionProfileName(TEXT("BlockAll"));Shell->RegisterComponent();AddInstanceComponent(Shell);
            TArray<FVector> Vertices,Normals;TArray<FVector2D> UV;TArray<int32> Tris;
            for(auto P:ETIntaglio::Arch){
                const int I=Vertices.Num();
                const auto N=Rot.RotateVector(FVector(0,P.X/50.,(P.Y-42.)/40.).GetSafeNormal());
                for(int End:{-1,1}){Vertices.Add(Pos(End*900.,P.X*11.,P.Y*7.)-Origin);Normals.Add(N);UV.Add({double(End+1),P.Y/37.});}
                if(I>=2)Tris.Append({I-2,I-1,I,I,I-1,I+1,I,I-1,I-2,I+1,I-1,I});
            }
            Shell->CreateMeshSection_LinearColor(0,Vertices,Tris,Normals,UV,{},{},true);
            Block(TEXT("Concrete"),Pos(875,0,103),{.5,10.9,2.06});
            if(auto* Machine=W.Static(TEXT("SM_QuarterSawWheel"),TEXT("Rust"),Pos(295,280,15),FVector(.32),Rot))Residents.Add(Machine);
            if(auto* Stock=W.Item(Prefix+TEXT("spares"),TEXT("container"),TEXT("Salvage pump controls"),Pos(460,-310,40),0,TEXT("electronics")))Residents.Add(Stock);
            if(auto* Bench=W.Item(Prefix+TEXT("bench"),TEXT("bench"),TEXT("Use maintenance bench"),Pos(650,140,45)))Residents.Add(Bench);
        }
        if(FVector2D::DistSquared(FVector2D(Origin)+FVector2D(W.RegionSize*.5),Town)>FMath::Square(W.RegionSize*.72+8000.))continue;
        auto& T=W.State->Towns.FindOrAdd(Cell);if(!T.InfestationSize)T.InfestationSize=W.TownPopulation(Cell);
        if(T.Claimed)continue;
        for(int I=0;I<T.InfestationSize;++I){
            if(T.Dead&(1<<I))continue;
            const FString Key=Prefix+FString::FromInt(I);if(W.TownUnits.FindRef(Key).IsValid())continue;
            const auto XY=I==0?Yard:Town+Plan.Forward*((I%4-1.5)*1420.)+Plan.Right*(I%2?1250.:-1370.);
            if(!Owns(XY))continue;
            FVector Spot(XY,W.Height(XY.X,XY.Y));if(!ETAgentMovement::FindGroundSpawn(W,Spot))continue;
            if(auto* A=GetWorld()->SpawnActor<AETAgent>(Spot,Rot)){
                A->TownCell=Cell;A->TownIndex=I;A->SetOwner(this);A->Configure(&W,Key,TEXT("walker"));Residents.Add(A);W.TownUnits.Add(Key,A);
            }
        }
    }
}
