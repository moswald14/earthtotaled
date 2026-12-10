#include "ETCampaignField.h"
#include "ETCommandUI.h"
#include "ETConquest.h"
#include "ETRoadWatch.h"
#include "ETGame.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"

namespace {
    USceneComponent* Mount(AETRegion& Region,USceneComponent* Parent)
    {
        auto* Point=NewObject<USceneComponent>(&Region);
        Region.AddInstanceComponent(Point);Point->SetupAttachment(Parent);Point->RegisterComponent();
        return Point;
    }

    UStaticMeshComponent* Piece(AETRegion& Region,USceneComponent* Parent,const TCHAR* Asset,
        const TCHAR* Surface,FVector Place,FVector Scale)
    {
        auto* Part=NewObject<UStaticMeshComponent>(&Region);
        Region.AddInstanceComponent(Part);Part->SetupAttachment(Parent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Asset));
        Part->SetRelativeLocation(Place);Part->SetRelativeScale3D(Scale);
        Part->SetMaterial(0,Region.World->Material(Surface));Part->RegisterComponent();
        return Part;
    }

    // Folded, fork-tailed signal cloth with a gold band sewn across the lower field.
    void Pennant(AETRegion& Region,USceneComponent* Parent,FVector Top)
    {
        auto* Cloth=NewObject<UProceduralMeshComponent>(&Region);
        Region.AddInstanceComponent(Cloth);Cloth->SetupAttachment(Parent);
        Cloth->SetRelativeLocation(Top);Cloth->SetCollisionEnabled(ECollisionEnabled::NoCollision);Cloth->RegisterComponent();
        constexpr int Pleats=12;
        const double Rows[]={0,.57,.66,1.0};
        for(int Row=0;Row<3;++Row){
            TArray<FVector> Vertices;TArray<int32> Indices;TArray<FVector2D> UV;
            for(int I=0;I<=Pleats;++I){
                const double U=double(I)/Pleats;
                for(int Edge=0;Edge<2;++Edge){
                    const double V=Rows[Row+Edge];
                    const double Tail=Row+Edge==3?230*(1-FMath::Abs(2*U-1)):0;
                    Vertices.Emplace(FMath::Sin(U*11+V*.7)*32*V,U*430-215,-1000*V+Tail);
                    UV.Emplace(U,V);
                }
                if(I){int A=2*(I-1);Indices.Append({A,A+1,A+3,A,A+3,A+2,A+3,A+1,A,A+2,A+3,A});}
            }
            Cloth->CreateMeshSection_LinearColor(Row,Vertices,Indices,{},UV,{},{},false);
            Cloth->SetMaterial(Row,Region.World->Material(Row==1?TEXT("Gold"):TEXT("Greenline")));
        }
    }
}

void ETCampaignField::AddApex(AETRegion& Region)
{
    const FVector2D XY=ETNav::Refuge(ETConquest::Cell(ETConquest::Apex))+FVector2D(-1650,875);
    if(Region.Coord!=FIntPoint(FMath::FloorToInt(XY.X/AETWorld::RegionSize),FMath::FloorToInt(XY.Y/AETWorld::RegionSize)))return;
    auto* Base=Mount(Region,Region.GetRootComponent());
    Base->SetWorldLocation(FVector(XY,Region.World->SurfaceHeight(XY.X,XY.Y)));
    constexpr auto Tower=TEXT("/Game/EARTHtotaled/Art/SM_Tower.SM_Tower");
    constexpr auto Bar=TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
    for(int Side:{-1,1})
        Piece(Region,Base,Tower,TEXT("Steel"),FVector(0,Side*490,0),FVector(1.35,1.35,.96));
    auto Beam=[&](USceneComponent* Parent,FVector A,FVector B,double Radius,const TCHAR* Material){
        auto* Rod=Piece(Region,Parent,Bar,Material,(A+B)*.5,FVector(Radius/50,Radius/50,(B-A).Size()/100));
        Rod->SetRelativeRotation(FRotationMatrix::MakeFromZ(B-A).ToQuat());
    };
    Beam(Base,{0,-845,2830},{0,845,2830},36,TEXT("Steel"));
    for(int Edge=0;Edge<16;++Edge){
        auto Rim=[](int I){const double A=I*UE_TWO_PI/16;return FVector(0,420*FMath::Cos(A),3210+420*FMath::Sin(A));};
        Beam(Base,Rim(Edge),Rim(Edge+1),18,TEXT("Gold"));
    }
    auto* Colors=Mount(Region,Base);
    Pennant(Region,Colors,{0,-590,2810});Pennant(Region,Colors,{0,590,2810});
    for(int N=-2;N<=2;++N)Beam(Colors,{0,N*110.,3090},{0,N*110.,3320.-42*FMath::Abs(N)},18,TEXT("CircuitLight"));
    Region.World->ApexColors=Colors;Colors->SetVisibility(Region.World->State->Conquest.Won,true);
}

bool ETCampaignField::LiveDesk(const AETCharacter& P)
{
    if(!P.World||!P.World->State||!P.World->State->Conquest.Active)return false;
    const FVector Position=P.GetActorLocation();
    return P.World->InCity(Position)&&ETConquest::Held(*P.World->State,ETConquest::Site(ETNav::District(FVector2D(Position))));
}

void ETCampaignField::StartIfReady(AETWorld& W)
{
    if(!W.State||W.State->Conquest.Active||W.State->ArrivalStage==0||W.State->Health<=0)return;
    W.State->Conquest.HeardCall=false;ETConquest::Begin(W);
}

namespace {
    int StoryMilestone(const UETSave& S){
        if(S.Wake.Rescued())return 4;
        if(S.Wake.Chapter>=ETWake::Runway)return 3;
        if(S.Wake.Chapter>=ETWake::Dispatch)return 2;
        if(S.Wake.Chapter>=ETWake::Garage)return 1;
        return 0;
    }
}
const TCHAR* ETCampaignField::StoryCue(const UETSave& S)
{
    const TCHAR* Lines[]={TEXT("wakerailcall"),TEXT("wakerailherd"),TEXT("wakeraildispatch"),TEXT("wakerailflight"),TEXT("wakerailrescue")};
    return Lines[StoryMilestone(S)];
}
FString ETCampaignField::StoryReport(const AETWorld& W)
{
    const auto* Line=W.VoiceLines.Find(StoryCue(*W.State));
    return Line?Line->Speaker+TEXT(" / ")+Line->Text:FString();
}
void ETCampaignField::Tick(AETWorld& W,AETCharacter& P,float Delta)
{
    StartIfReady(W);
    auto& C=W.State->Conquest;
    const bool Quiet=P.Panel.IsEmpty()&&P.CombatTime<=0&&!W.HasSubtitle()&&!W.PreparingWords&&W.SpeechQueue.IsEmpty();
    const int Milestone=StoryMilestone(*W.State);
    const bool FirstCall=!C.HeardCall&&!C.Won;
    const bool StoryBeat=!W.State->FreeRoam&&Milestone>C.StoryReport;
    if(C.Active&&Quiet&&W.State->Elapsed>20&&(FirstCall||StoryBeat)){
        W.Speak((FirstCall&&W.State->FreeRoam)?TEXT("wakerailcall"):StoryCue(*W.State));
        C.HeardCall=true;C.StoryReport=Milestone;W.Save();
    }
    if(W.LastRailReport<0)W.LastRailReport=C.HeldMask;
    ETConquest::Advance(W,Delta);
    if(P.Panel.IsEmpty()||P.Panel==TEXT("rail-watch"))W.TickCityBattle(&P,Delta);
    if(C.MainRoad.Blocked||C.ReliefRoad.Blocked)ETRoadWatch::Call(W,P);
    if(auto* Colors=W.ApexColors.Get();Colors&&Colors->IsVisible()!=C.Won)Colors->SetVisibility(C.Won,true);
    if(!C.Active)return;
    if(C.Won){ETCommandUI::Victory(P);return;}
    if(W.LastRailReport!=C.HeldMask&&Quiet){
        const int Old=W.LastRailReport;W.LastRailReport=C.HeldMask;
        if((C.HeldMask&0xffff)==0xffff&&(Old&0xffff)!=0xffff)W.Speak(TEXT("wakerailcenters"));
        else if((C.HeldMask&255)==255&&(Old&255)!=255)W.Speak(TEXT("wakerailwest"));
        else {
            for(int Site=1;Site<ETConquest::Sites;++Site)if((C.HeldMask&~Old)&(1<<Site)){
                const FString Report=FString(ETConquest::Name(Site))+TEXT(" is secure. The watch is recruiting. Choose a specialization in Rail Command or at the settlement board.");
                W.Say(Report);W.QueueWords(TEXT("Nora"),Report);break;
            }
        }
    }
}
