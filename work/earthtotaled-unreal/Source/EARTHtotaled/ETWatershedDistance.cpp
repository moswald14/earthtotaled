#include "ETGame.h"
#include "ETWatershedSettlement.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "ETGroundFinish.h"

namespace
{
    void BuildHorizonTile(AETWorld& W,UProceduralMeshComponent& Terrain,FIntPoint Tile,int Index)
    {
        constexpr int Grid=8,Side=Grid+1;
        const double Step=W.RegionSize/Grid;
        TArray<FVector> Vertices,Normals;TArray<FVector2D> UV;TArray<FLinearColor> Colors;TArray<int32> Tris;
        for(int Y=0;Y<Side;++Y)for(int X=0;X<Side;++X){
            const double WX=Tile.X*W.RegionSize+X*Step,WY=Tile.Y*W.RegionSize+Y*Step;
            const double Z=W.Height(WX,WY);Vertices.Emplace(WX,WY,Z-95.);
            Normals.Add(FVector(W.Height(WX-250.,WY)-W.Height(WX+250.,WY),W.Height(WX,WY-250.)-W.Height(WX,WY+250.),500.).GetSafeNormal());
            const auto Soil=ETNature::GroundFinish(W,WX,WY);UV.Add(Soil.UV);Colors.Add(Soil.Color);
            if(X<Grid&&Y<Grid){const int A=Y*Side+X;Tris.Append({A,A+Side,A+1,A+1,A+Side,A+Side+1});}
        }
        Terrain.CreateMeshSection_LinearColor(Index,Vertices,Tris,Normals,UV,Colors,{},false);
        Terrain.SetMaterial(Index,W.Material(TEXT("DryGround")));
    }
    void Horizon(AETWorld& W,FVector Eye)
    {
        auto* Terrain=W.FindComponentByTag<UProceduralMeshComponent>(FName(TEXT("ET_WatershedHorizon")));
        if(!Terrain){
            Terrain=NewObject<UProceduralMeshComponent>(&W);Terrain->ComponentTags.Add(TEXT("ET_WatershedHorizon"));
            Terrain->SetCollisionEnabled(ECollisionEnabled::NoCollision);Terrain->SetCastShadow(false);Terrain->bAffectDistanceFieldLighting=false;
            Terrain->SetMobility(EComponentMobility::Static);W.AddInstanceComponent(Terrain);Terrain->RegisterComponent();
        }
        int Budget=4;
        for(int Y=-7;Y<=0;++Y)for(int X=-2;X<=6;++X){
            const int Index=(Y+7)*9+X+2;const FIntPoint Tile(X,Y);const auto D=W.RegionDistance(Tile,Eye);
            const auto* Local=W.Regions.FindRef(Tile);const bool Visible=D<175000.&&D>11000.&&(!Local||!Local->TerrainGrid);
            const auto* Section=Terrain->GetProcMeshSection(Index);
            if((!Section||Section->ProcVertexBuffer.IsEmpty())&&Visible&&Budget>0){BuildHorizonTile(W,*Terrain,Tile,Index);--Budget;}
            else if(Section&&!Section->ProcVertexBuffer.IsEmpty()&&Section->bSectionVisible!=Visible)Terrain->SetMeshSectionVisible(Index,Visible);
        }
    }
}
void ETWatershed::DistantView(AETWorld& W,FVector Eye)
{
    if(!W.Watershed.Active())return;
    Horizon(W,Eye);
    if(W.DistantSilhouettes.IsEmpty()){
        auto Put=[&](FVector2D P,const TCHAR* Name,double Size,double Yaw,double Vertical=1.){
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/EARTHtotaled/Art/"))+Name));if(!Mesh)return;
            auto* Proxy=NewObject<UStaticMeshComponent>(&W);Proxy->SetMobility(EComponentMobility::Static);
            Proxy->SetStaticMesh(Mesh);Proxy->SetWorldTransform(FTransform(FRotator(0,Yaw,0),FVector(P,W.Height(P.X,P.Y)),FVector(Size,Size,Size*Vertical)));
            Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);Proxy->SetGenerateOverlapEvents(false);Proxy->SetCastShadow(false);
            Proxy->bAffectDistanceFieldLighting=false;Proxy->SetCullDistance(182000);Proxy->RegisterComponent();W.DistantSilhouettes.Add(Proxy);
        };
        for(auto K:{Mill,Ferry}){
            const auto Lot=VillageLandmark(W.Watershed,K,W.State->RailSeed());
            if(Lot.Y)Put(VillageParcel(W.Watershed,K,Lot),K==Mill?TEXT("SM_CityMillTower"):TEXT("SM_CityDockLoft"),.86,
                         FVector(W.Watershed.Forward,0).Rotation().Yaw-Lot.Y*90.,K==Mill?.37/.86:1.);
        }
        ETNav::Sites(FBox2D({-45000.,-220000.},{220000.,35000.}),[&](const ETNav::FSite& Site){
            for(int Sign:{-1,1})Put(Site.At(Sign*8450.,-2100.),Site.Bug?TEXT("SM_BellowsHive"):TEXT("SM_ParallaxSpire"),.88,FVector(Site.Inward,0).Rotation().Yaw-90.);
        });
        Put(ETRing::CityStation(1)+FVector2D(940.,-1450.),TEXT("SM_QuarterQuayCrane"),1.3,0);
    }
    for(auto* Proxy:W.DistantSilhouettes){
        const auto At=Proxy->GetComponentLocation();const auto* R=W.Regions.FindRef({FMath::FloorToInt32(At.X/W.RegionSize),FMath::FloorToInt32(At.Y/W.RegionSize)});
        const double Range=FVector::DistSquared2D(At,Eye);
        Proxy->SetVisibility(Range<FMath::Square(182000.)&&(!(R&&R->Stage==6)||Range>FMath::Square(W.State->ViewDistance*100.)));
    }
}
