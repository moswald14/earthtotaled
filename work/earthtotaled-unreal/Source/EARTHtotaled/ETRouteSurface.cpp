#include "ETRouteSurface.h"
#include "ETGame.h"
#include "ETIntaglioPaths.h"
#include "ETWatershedRoad.h"
#include "ProceduralMeshComponent.h"

// All adjacent faces use the same sampled left/right edge, including at a region boundary.
namespace {
    struct FStrip{
        TArray<FVector> V;TArray<int32> Indices;TArray<FVector2D> UV;
        void Connect(int I){Indices.Append({I,I+1,I+2,I+1,I+3,I+2});}
        void Build(AETRegion& Region,const TCHAR* Surface,const TCHAR* Role){
            if(Indices.IsEmpty())return;
            auto* Mesh=NewObject<UProceduralMeshComponent>(&Region);Mesh->SetupAttachment(Region.GetRootComponent());
            Mesh->SetMobility(Region.GetRootComponent()->GetMobility());Mesh->ComponentTags.Add(FName(Role));
            Mesh->bUseComplexAsSimpleCollision=true;Mesh->bUseAsyncCooking=false;
            Mesh->SetCollisionProfileName(TEXT("BlockAll"));Mesh->SetMaterial(0,Region.World->Material(Surface));
            Mesh->SetCastShadow(false);Mesh->SetGenerateOverlapEvents(false);Mesh->RegisterComponent();Region.AddInstanceComponent(Mesh);
            TArray<FVector> Normals;Normals.Init(FVector::UpVector,V.Num());
            Mesh->CreateMeshSection_LinearColor(0,V,Indices,Normals,UV,{},{},true);
        }
    };
    double Swerve(double Along){
        const double X=FMath::Clamp(Along/18000.,0.,20.);
        const double Local=(X-FMath::FloorToDouble(X))*100.;
        const auto& Points=ETIntaglio::Trail;
        int L=0,R=UE_ARRAY_COUNT(Points)-1;
        while(R-L>1){int M=(L+R)/2;if(Points[M].X<Local)L=M;else R=M;}
        return FMath::Lerp(Points[L].Y,Points[R].Y,(Local-Points[L].X)/(Points[R].X-Points[L].X))*69.;
    }
}
void ETRouteSurface::Draw(AETRegion& Region)
{
    auto& W=*Region.World;auto& Plan=W.Watershed;if(!Plan.Active())return;
    const auto Origin=Region.GetActorLocation();const FVector2D Tile(Origin);
    const auto Local=Plan.Local(Tile+FVector2D(W.RegionSize*.5));
    if(FMath::Abs(Local.Y)>63000||Local.X< -30000||Local.X>202000)return;
    FStrip Trail,Deck;
    auto Center=[&](double S,bool Bridge){
        const auto Road=Plan.Road(S);
        if(Bridge)return Road;
        const auto Normal=(Plan.Road(S+25)-Plan.Road(S-25)).GetSafeNormal().GetRotated(90.);
        const double Ease=FMath::SmoothStep(0.,1800.,S)*FMath::SmoothStep(0.,1800.,173400.-S);
        const double Gap=(1750.+Swerve(S))*Ease;
        return Road+Normal*Gap;
    };
    auto Add=[&](FStrip& Mesh,double Start,double End,double Width,bool Bridge){
        const int First=FMath::Max(0,FMath::FloorToInt((FMath::Max(Start,Local.X-32000.)-Start)/300.));
        const int Last=FMath::Min(FMath::CeilToInt((End-Start)/300.),FMath::CeilToInt((Local.X+32000.-Start)/300.));
        int Previous=INDEX_NONE;
        auto Edge=[&](double S){
            auto XY=Center(S,Bridge);auto Side=(Center(S+10,Bridge)-Center(S-10,Bridge)).GetSafeNormal().GetRotated(90.)*(Width*.5);
            for(int Sign:{-1,1}){
                auto P=XY+Side*Sign;
                double H=W.Height(P.X,P.Y)+15.;
                if(Bridge||S>=90000.&&S<=105000.)H=ETWatershed::DeckHeight(Plan,Plan.Road(S),W.Height(Plan.Road(S).X,Plan.Road(S).Y))+18.;
                Mesh.V.Add(FVector(P,H)-Origin);Mesh.UV.Add({S/500.,(Sign+1)*.5});
            }
        };
        for(int I=First;I<Last;++I){
            double A=Start+I*300.,B=FMath::Min(End,A+300.);auto Mid=(Center(A,Bridge)+Center(B,Bridge))*.5;
            if(Mid.X<Tile.X||Mid.X>=Tile.X+W.RegionSize||Mid.Y<Tile.Y||Mid.Y>=Tile.Y+W.RegionSize){Previous=INDEX_NONE;continue;}
            if(Previous!=I-1||Mesh.V.IsEmpty())Edge(A);
            int LastPair=Mesh.V.Num()-2;Edge(B);Mesh.Connect(LastPair);Previous=I;
        }
    };
    Add(Trail,0,173400.,250,false);Trail.Build(Region,TEXT("Concrete"),TEXT("CountyCycleway"));
    Add(Deck,90000.,105000.,690,true);Deck.Build(Region,TEXT("Concrete"),TEXT("CountyBridgeDeck"));
}
