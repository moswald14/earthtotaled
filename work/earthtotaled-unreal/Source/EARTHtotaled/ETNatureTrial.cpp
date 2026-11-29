#include "ETNatureTrial.h"
#include "ETNature.h"
#include "ETGame.h"
#include "ETField.h"
#include "ETGeology.h"
#include "ETRingLine.h"
#include "ETSaveDisk.h"
#include "ETWake.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace {
TMap<FString,FTransform> TreeRoots(AETRegion& R) {
    TMap<FString,FTransform> Result;
    for(auto* H:R.Instances)if(H->GetStaticMesh()&&H->GetStaticMesh()->GetFName()==TEXT("SM_Trunk")){
        for(int I=0;I<H->GetInstanceCount();++I){
            FTransform T;H->GetInstanceTransform(I,T,true);Result.Add(AETWorld::TreeId(T.GetLocation()),T);
        }
    }
    return Result;
}
}
void ETNature::CheckWorld(AETWorld& W,bool Resume,bool Legacy,TFunctionRef<void(bool,FString)> Check)
{
    const auto& S=*W.State;
    Check(S.Seed>0&&S.NaturalWorld!=Legacy&&(!Legacy||W.HadSave),FString::Printf(TEXT("World generation edition and seed %d loaded"),S.Seed));
    constexpr double Step=UE_TWO_PI/ETRing::Spans;
    bool Stations=true,Atlas=true;double Difference=0.;
    for(auto* L:W.RailLines){
        for(int I=0;I<ETRing::StopCount(L->Service);++I){
            const double T=ETRing::DockParam(L->Service,I);
            Stations&=FVector2D(L->Platform(I).GetLocation()).Equals(ETRing::Dock(L->Service,I),.05);
            Stations&=ETRing::Track(L->Service,T+.0001,S.RailSeed()).Equals(ETRing::Track(L->Service,T+.0001,0),.05);
        }
        if(ETRing::Shuttle(L->Service)){
            Stations&=FVector2D(L->RoutePoint(.37)).Equals(FMath::Lerp(ETRing::Dock(L->Service,0),ETRing::Dock(L->Service,1),.37),.01);
        } else {
            Atlas&=L->AtlasPath.Num()==ETRing::Spans/2+1;
            for(int I=0;I<L->AtlasPath.Num();++I) {
                const auto XY=FVector2D(L->RoutePoint(I*2*Step));
                Atlas&=XY.Equals(L->AtlasPath[I],.01);
                Difference=FMath::Max(Difference,FVector2D::Distance(XY,ETRing::Track(L->Service,I*2*Step,0)));
            }
        }
    }
    Check(W.RailLines.Num()==4&&Stations,TEXT("All fixed platforms, approaches and straight shuttle connections align"));
    Check(Atlas&&(Legacy?Difference<.01:Difference>5500.&&Difference<=ETRing::MaxDeviation),
        FString::Printf(TEXT("Map samples coincide with the deck route, largest deviation from old circle %.1f m"),Difference/100.));
    UETSave* DiskClone=nullptr;TArray<uint8> Bytes;
    if(UGameplayStatics::SaveGameToMemory(W.State,Bytes))DiskClone=Cast<UETSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    Check(DiskClone&&DiskClone->Seed==S.Seed&&DiskClone->NaturalWorld==S.NaturalWorld&&DiskClone->BoreCuts.Num()==S.BoreCuts.Num(),TEXT("Native save serialization preserves seed, edition and saved cuts"));
    if(Legacy)return;
    auto* Collection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/EARTHtotaled/Materials/MPC_WoodlandWind.MPC_WoodlandWind"));
    auto* Wind=Collection?W.GetWorld()->GetParameterCollectionInstance(Collection):nullptr;
    const bool Paused=UGameplayStatics::IsGamePaused(&W);UGameplayStatics::SetGamePaused(&W,false);
    const int32 OriginalWeather=W.WeatherOverride;float Strength=-1.;bool Follows=Wind!=nullptr;
    for(int Weather:{int(ETClimate::Clear),int(ETClimate::Storm)}){
        W.WeatherOverride=Weather;W.ShelterTick=0;W.TickAtmosphere(.01f);
        Follows&=Wind&&Wind->GetScalarParameterValue(TEXT("Strength"),Strength)&&FMath::IsNearlyEqual(Strength,ETClimate::Profile(Weather).Wind,.006f);
    }
    W.WeatherOverride=OriginalWeather;W.ShelterTick=0;W.TickAtmosphere(.01f);UGameplayStatics::SetGamePaused(&W,Paused);
    Check(Follows,TEXT("The cooked foliage wind follows both clear weather and storm strength"));
    double Low=1.,High=-1.,Shifts=0.,Widest=0.;
    for(int I=0;I<64;++I)for(int J=0;J<26;++J){
        const double X=28000.+I*1731.,Y=800.+J*1150.,Density=Grove(X,Y,S.Seed);
        Low=FMath::Min(Low,Density);High=FMath::Max(High,Density);
        double A,B,C,D;ETField::Basin({X,Y},S.Seed,A,B,true);ETField::Basin({X,Y},S.Seed^18511,C,D,true);
        Shifts+=FMath::Abs(FMath::Min(3000.,A)-FMath::Min(3000.,C));Widest=FMath::Max(Widest,FMath::Abs(FMath::Min(3.,B)-FMath::Min(3.,D)));
    }
    Check(High-Low>.55&&Shifts>3000.&&Widest>.2,TEXT("World-space groves span clearings and thickets, and a different seed moves dry channels and lakeshores"));
    const FIntPoint Tile(2,0);W.EnsureRegion(Tile);auto* R=W.Regions.FindRef(Tile);
    if(!R){Check(false,TEXT("Forest test tile streamed"));return;}
    const auto Roots=TreeRoots(*R);
    bool Clear=true;TArray<FString> IDs;Roots.GetKeys(IDs);IDs.Sort();
    uint32 WorldHash=0;
    for(const auto& Id:IDs) {
        const auto P=Roots.FindChecked(Id).GetLocation();const FVector2D XY(P);
        Clear&=!R->InFloraClearing(XY,180.)&&!R->OnHighway(XY,150.)&&!ETWake::Reserved(S.Wake,XY);
        WorldHash=ETMath::Mix(WorldHash^GetTypeHash(Id)^uint32(FMath::RoundToInt32(P.Z)));
    }
    Check(Clear&&IDs.Num()>20,FString::Printf(TEXT("%d harvestable trunks, clear of roads, encounter centres, quest sites and foundations"),IDs.Num()));
    double Silt,Shore;ETField::Basin({49700,13800},S.Seed,Silt,Shore,true);
    const auto Signature=FString::Printf(TEXT("%d %d %u %.5f %.8f %.2f"),S.Seed,IDs.Num(),WorldHash,Silt,Shore,Difference);
    const FString File=FPaths::ProjectSavedDir()/TEXT("nature-world-signature.txt");
    if(Resume){
        FString First;Check(W.HadSave&&FFileHelper::LoadFileToString(First,*File)&&First==Signature,TEXT("Fresh executable reconstructed the same forest, shoreline and rail routes from disk"));
    } else {
        Check(ETSaveDisk::Write(W.State,W.SaveSlot)&&FFileHelper::SaveStringToFile(Signature,*File),TEXT("Recorded the world and native slot for a fresh-process reload"));
    }
    if(IDs.IsEmpty())return;
    const auto Removed=IDs[IDs.Num()/2];W.State->Consumed.Add(Removed);
    W.Regions.Remove(Tile);R->Destroy();W.EnsureRegion(Tile);auto* Returned=W.Regions.FindRef(Tile);
    const auto Again=Returned?TreeRoots(*Returned):TMap<FString,FTransform>();
    bool Stable=Again.Num()==Roots.Num()-1&&!Again.Contains(Removed);
    for(const auto& It:Again){const auto* Before=Roots.Find(It.Key);Stable&=Before&&Before->Equals(It.Value,.01);}
    Check(Stable,TEXT("Removing one tree and re-streaming retains every other tree's transform and collider"));
    W.State->Consumed.Remove(Removed);
}

void ETNature::CheckNewGames(AETWorld& W,AETCharacter& Player)
{
    static int Phase=0,First=0,Second=0;
    if(!Phase){First=W.State->Seed;Phase=1;Player.StartFresh();return;}
    if(Phase==1){
        Second=W.State->Seed;Phase=2;Player.Slots();Player.SlotAction(TEXT("pick-2"));Player.SlotAction(TEXT("slot-new"));return;
    }
    if(Phase!=2)return;
    Phase=3;
    const bool Ok=W.HadSave&&W.ActiveSlot==2&&W.State->NaturalWorld&&First!=Second&&Second!=W.State->Seed&&First!=W.State->Seed;
    const auto Result=FString::Printf(TEXT("%s First launch %d, New Game %d, new slot %d"),Ok?TEXT("PASS"):TEXT("FAIL"),First,Second,W.State->Seed);
    FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("nature-new-games.txt")));
    FPlatformMisc::RequestExitWithStatus(false,Ok?0:2);
}
