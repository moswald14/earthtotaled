#include "ETGame.h"
#include "ETRingLine.h"
#include "ETAgentMovement.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

namespace ETWatershed
{
    static FString WalkerId(int I){return FString::Printf(TEXT("watershed-watch-%d"),I);}
    static FVector Crossing(const AETWorld& W,int I)
    {
        const FVector2D Gates[]={{-290,-4300},{2550,-3510},{2390,-5790}};
        const auto P=Gates[I];return FVector(P,W.SurfaceHeight(P.X,P.Y)+95.);
    }
    bool WatchTarget(const AETWorld& W,FVector From,FVector& Pos,FString& Label)
    {
        const int Phase=W.State->WatershedWatch;if(Phase!=1&&Phase!=2)return false;
        if(Phase==2){
            if(!W.RingTrain)return false;Pos=W.RingTrain->StreetLift(0);Label=TEXT("Restore the station breaker");return true;
        }
        double Best=1.e25;int Left=0;
        for(int I=0;I<3;++I){
            const auto Id=WalkerId(I);if(W.State->Consumed.Contains(Id))continue;++Left;
            const auto* A=W.LiveThreats.FindRef(Id);const auto At=IsValid(A)?A->GetActorLocation():Crossing(W,I);
            const auto D=FVector::DistSquared(At,From);if(D<Best){Best=D;Pos=At;}
        }
        Label=FString::Printf(TEXT("Defend Shelter 09 / %d Drained left"),Left);return Left!=0;
    }
    void UpdateOpening(AETWorld& W)
    {
        auto& S=*W.State;if(S.WatershedWatch!=1)return;
        auto* P=UGameplayStatics::GetPlayerPawn(&W,0);if(!P||P->GetActorLocation().Size2D()>25500.)return;
        int Left=0;
        for(int I=0;I<3;++I){
            const auto Id=WalkerId(I);if(S.Consumed.Contains(Id))continue;++Left;
            if(IsValid(W.LiveThreats.FindRef(Id)))continue;
            auto At=Crossing(W,I);if(!ETAgentMovement::FindGroundSpawn(W,At))continue;
            auto* A=W.GetWorld()->SpawnActor<AETAgent>(At,FRotator::ZeroRotator);if(!A)continue;
            A->Configure(&W,Id,TEXT("walker"));W.LiveThreats.Add(Id,A);
        }
        if(!Left){
            S.WatershedWatch=2;W.Say(TEXT("Gate clear / reset the green breaker at the Shelter station lift"));
            W.QueueWords(TEXT("Nora"),TEXT("Gate clear. Reset the breaker at the street lift and collect your water."));W.Save();
        }
    }
    bool RepairRail(AETWorld& W)
    {
        auto& S=*W.State;if(S.WatershedWatch!=1&&S.WatershedWatch!=2)return false;
        if(S.WatershedWatch==1){W.Say(TEXT("Breaker offline / clear the three Drained at the south gate"));return true;}
        S.WatershedWatch=3;S.Water+=2;S.Gold+=12;
        W.Say(TEXT("Station breaker restored / +2 water, +12 wrappers / ride or follow Kit's trail"));
        W.QueueWords(TEXT("Nora"),TEXT("There she goes. Cinder Quay is the next stop. The county road runs past the dry dam. Follow either when you're ready."));
        W.Sound(TEXT("Switch"),.65f);W.Save();return true;
    }
}
