#include "ETGame.h"
#include "ETRingLine.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Inspect the swept passenger space against the same streamed colliders that the walking capsule uses.
void ETRailClearanceTrial(AETWorld& World,AETCharacter& Survivor)
{
    static int Service=0,Index=0,ServiceHits=0;
    static TMap<FString,int> Counts;static FString Log;
    static FIntPoint Last(INT32_MAX,INT32_MAX);
    if(Service>=ETRing::Services)return;
    auto& Route=*World.RailLines[Service];const double Step=ETRing::StepSize(Service);
    const double Start=ETRing::DockParam(Service,0);const int Samples=ETRing::SpanCount(Service)*4;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RailRightOfWay),false,&Survivor);
    for(auto* Line:World.RailLines)Query.AddIgnoredActor(Line);
    const int Until=FMath::Min(Index+96,Samples);
    for(;Index<Until;++Index){
        const auto Point=Route.RoutePoint(Start+Index*.25*Step),Next=Route.RoutePoint(Start+(Index+1)*.25*Step);
        const auto Mid=(Point+Next)*.5;
        const FIntPoint Tile(FMath::FloorToInt32(Mid.X/World.RegionSize),FMath::FloorToInt32(Mid.Y/World.RegionSize));
        const auto* Local=World.Regions.FindRef(Tile);
        if(Tile!=Last||!Local||Local->Stage<6){World.StreamAround(Mid,false);World.EnsureRegion(Tile);Last=Tile;}
        const auto Across=FVector::CrossProduct(FVector::UpVector,Next-Point).GetSafeNormal();
        for(double Edge:{-185.,0.,185.}){
            const FVector Offset=Across*Edge+FVector(0,0,94.);
            FHitResult Hit;
            if(!World.GetWorld()->SweepSingleByChannel(Hit,Point+Offset,Next+Offset,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34.,91.),Query))continue;
            if(Cast<APawn>(Hit.GetActor()))continue;
            const auto* Mesh=Cast<UStaticMeshComponent>(Hit.GetComponent());
            const FString Kind=Mesh&&Mesh->GetStaticMesh()?Mesh->GetStaticMesh()->GetName():GetNameSafe(Hit.GetComponent());
            ++ServiceHits;auto& N=Counts.FindOrAdd(Kind);
            if(++N<=12){
                const auto* Item=Cast<AETItem>(Hit.GetActor());
                Log+=FString::Printf(TEXT("%s / %s %s / service %d / passenger %.0f,%.0f,%.0f / prop %s\n"),*Kind,*GetNameSafe(Hit.GetActor()),Item?*Item->Id:TEXT(""),Service,Mid.X,Mid.Y,Mid.Z,Hit.GetActor()?*Hit.GetActor()->GetActorLocation().ToString():TEXT("unknown"));
            }
        }
    }
    if(Index<Samples)return;
    Log+=FString::Printf(TEXT("%s / %d passenger sweeps / %d scenery contacts\n"),ETRing::ServiceName(Service),Samples*3,ServiceHits);
    Index=0;ServiceHits=0;++Service;Last={INT32_MAX,INT32_MAX};
    if(Service==ETRing::Services){
        for(const auto& Count:Counts)Log+=FString::Printf(TEXT("TOTAL %s %d\n"),*Count.Key,Count.Value);
        Log+=Counts.IsEmpty()?TEXT("COMPLETE PASS\n"):TEXT("COMPLETE FAIL\n");
    }
    FFileHelper::SaveStringToFile(Log,*(FPaths::ProjectSavedDir()/TEXT("rail-clearance.txt")));
    if(Service==ETRing::Services)FPlatformMisc::RequestExitWithStatus(false,Counts.IsEmpty()?0:2);
}
