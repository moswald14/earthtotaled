#include "ETRoadWatch.h"
#include "ETAgentMovement.h"
#include "ETCityBattle.h"
#include "ETCommandUI.h"
#include "ETGame.h"
#include "ETWake.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace ETRoadWatch
{
    using namespace ETConquest;
    static constexpr double CallRadius=25000.;
    static constexpr int Bug=1,Supertech=2;
    FETRoadContact& Contact(FETConquestState& C,bool Relief){return Relief?C.ReliefRoad:C.MainRoad;}
    const TCHAR* Faction(const FETRoadContact& R){return R.Side==Bug?TEXT("Bug"):TEXT("Supertech");}
    static float Life(int Side){return Side==Bug?78.f:60.f;}
    static FVector2D Position(const UETSave& S,bool Relief,float Ahead=0){
        return Relief?ReliefPosition(S,Ahead):ColumnPosition(S,Ahead);
    }
    static bool OnOurSide(const UETSave& S,int Side){
        return S.Wake.Winner()==(Side==Bug?ETWake::Bug:ETWake::Frame);
    }
    static void Plan(AETWorld& W,bool Relief,float Duration)
    {
        auto& S=*W.State;auto& C=S.Conquest;
        const int From=Relief?C.ReliefFrom:C.From,To=Relief?C.ReliefTo:C.MarchTo;
        FRandomStream Dice(int32(W.SeedFor({From,To},5291+HeldCount(S)*17+int(Relief)*73)));
        if(Dice.RandRange(0,3)==0||Duration<90)return;
        // Pick a faction highway exit that the actual route crosses. No contacts in town or at a base.
        const float Preferred=Dice.FRandRange(.26f,.73f);
        double Best=MAX_dbl;float Stop=0;int Side=0;
        for(int I=8;I<=28;++I){
            const float Fraction=I/36.f;const auto XY=Position(S,Relief,Duration*Fraction);
            if(W.InCity(FVector(XY,0)))continue;
            ETNav::Sites(FBox2D(XY-FVector2D(8500),XY+FVector2D(8500)),[&](const ETNav::FSite& Site){
                const double Distance=FVector2D::Distance(XY,Site.Exit);
                if(Distance>8500.)return;
                const double Score=Distance+9500.*FMath::Abs(Fraction-Preferred);
                if(Score<Best){Best=Score;Stop=Duration*(1-Fraction);Side=Site.Bug?Bug:Supertech;}
            });
        }
        if(!Side)return;
        if(OnOurSide(S,Side))Side=Side==Bug?Supertech:Bug; // The hostile side also patrols contested exits.
        auto& R=Contact(C,Relief);
        R.Side=Side;R.Health=Life(Side);R.StopLeft=Stop;
    }
    static bool VisibleFight(AETWorld& W,bool Relief)
    {
        const auto* P=Cast<AETCharacter>(UGameplayStatics::GetPlayerPawn(&W,0));
        auto* Patrol=W.RoadPatrols[Relief].Get();
        if(!P||!Patrol||Patrol->Health<=0||(!P->Panel.IsEmpty()&&P->Panel!=TEXT("rail-watch")))return false;
        FVector Viewer=P->GetActorLocation();ETCommandUI::WatchPosition(*P,Viewer);
        if(FVector2D::Distance(FVector2D(Viewer),Position(*W.State,Relief))>FMath::Clamp(W.State->ViewDistance*100.,26000.,50000.))return false;
        for(auto Unit:W.WatchSoldiers)if(auto* A=Unit.Get();A&&(Relief?A->Relief:A->Column)&&A->SiteId==(Relief?W.State->Conquest.ReliefTo:W.State->Conquest.MarchTo))return true;
        return false;
    }
    bool Hold(AETWorld& W,bool Relief,float Delta)
    {
        auto& S=*W.State;auto& C=S.Conquest;auto& R=Contact(C,Relief);
        float& Left=Relief?C.ReliefLeft:C.MarchLeft;
        if((Relief?C.Incoming:C.MarchStrength)<=0||Left<=0)return false;
        if(!R.Side){
            const float Duration=Relief?MarchSeconds(S,C.ReliefFrom,C.ReliefTo):C.MarchDuration;
            if(Left==Duration)Plan(W,Relief,Duration);
            if(!R.Side)return false;
        }
        if(OnOurSide(S,R.Side)||(!R.Blocked&&Left+Delta<R.StopLeft)){R={};return false;}
        if(!R.Blocked){
            if(Left-Delta>R.StopLeft)return false;
            R.Blocked=true;Left=R.StopLeft;
        }
        R.Beat+=Delta;
        if(R.Beat<ExchangeSeconds)return true;
        R.Beat-=ExchangeSeconds;++R.Exchanges;
        if(VisibleFight(W,Relief))return true;
        // The same clock keeps running when the column moves out of sight.
        const int Troops=Relief?C.Incoming:C.MarchStrength;
        const int Shots=R.Exchanges%3==0?(Troops+1)/2:Troops/3;
        R.Health=FMath::Max(0.f,R.Health-RifleDamage*Shots);
        if(R.Health<=0){R={};return false;}
        if(R.Exchanges%2==0){
            const float Damage=R.Side==Bug?11.f:6.f;
            if(Relief)HurtRelief(S,Damage);
            else for(int I=0;I<MaximumSquad;++I)if(SoldierHealth(S,I)>0){HurtSoldier(W,C.MarchTo,I,Damage);break;}
        }
        return true;
    }
    bool Valid(const UETSave& S)
    {
        const auto& C=S.Conquest;
        if(!FMath::IsFinite(C.RadioRest)||C.RadioRest<0||C.RadioRest>180||
           !FMath::IsFinite(C.ReliefWound)||C.ReliefWound<0||C.ReliefWound>=WatchMaxHealth||(!C.Incoming&&C.ReliefWound))return false;
        for(bool Relief:{false,true}){
            const auto& R=Relief?C.ReliefRoad:C.MainRoad;
            if(!R.Side){
                if(R.Blocked||R.Called||R.Health||R.Beat||R.Exchanges||R.StopLeft)return false;
                continue;
            }
            const int From=Relief?C.ReliefFrom:C.From,To=Relief?C.ReliefTo:C.MarchTo;
            const float Left=Relief?C.ReliefLeft:C.MarchLeft;
            if((R.Side!=Bug&&R.Side!=Supertech)||!Held(S,From)||To<0||To>=Sites||Left<=0||
               !FMath::IsFinite(R.StopLeft)||R.StopLeft<=0||R.StopLeft>MarchSeconds(S,From,To)||
               !FMath::IsFinite(R.Health)||R.Health<=0||R.Health>Life(R.Side)||!FMath::IsFinite(R.Beat)||R.Beat<0||R.Beat>=ExchangeSeconds||
               R.Exchanges<0||R.Exchanges>100000||(!R.Blocked&&(R.Called||R.Beat||R.Exchanges))||
               (R.Blocked&&!FMath::IsNearlyEqual(Left,R.StopLeft,.6f)))return false;
        }
        return true;
    }
    void Stream(AETWorld& W,FVector Viewer)
    {
        auto& S=*W.State;
        for(bool Relief:{false,true}){
            auto& R=Contact(S.Conquest,Relief);
            auto& Ref=W.RoadPatrols[Relief];auto* A=Ref.Get();
            if(!R.Side&&!A)continue;
            const float Until=(Relief?S.Conquest.ReliefLeft:S.Conquest.MarchLeft)-R.StopLeft;
            // Stage the patrol on the shoulder before the volunteers arrive. Mara can scout ahead and clear it.
            const bool InApproach=R.Side&&(R.Blocked||(Until>=0&&Until<=25.f));
            if(!InApproach&&!A)continue;
            const auto Center=Position(S,Relief,Until);
            if(!InApproach||FVector2D::Distance(Center,FVector2D(Viewer))>FMath::Clamp(S.ViewDistance*100.,26000.,50000.)){
                if(A)A->Destroy();
                Ref.Reset();continue;
            }
            if(A&&((R.Side==Bug)!=(A->Kind==TEXT("spitter"))||FVector2D::Distance(FVector2D(A->Home),Center)>3800.)){
                A->Destroy();Ref.Reset();A=nullptr;
            }
            if(A){A->Health=R.Health;continue;}
            const auto Ahead=(Position(S,Relief,Until+5)-Position(S,Relief,Until-5)).GetSafeNormal();
            const FVector2D Right(-Ahead.Y,Ahead.X);
            FVector Spot(Center+Ahead*1450+Right*(Relief?-310.:310.),0);
            if(!ETAgentMovement::FindGroundSpawn(W,Spot))continue;
            if(R.Side==Supertech)Spot.Z+=145;
            A=W.GetWorld()->SpawnActor<AETAgent>(Spot,FVector(-Ahead,0).Rotation());
            if(!A)continue;
            A->RoadParty=int(Relief);
            const auto& C=S.Conquest;
            const auto Id=FString::Printf(TEXT("roadwatch/%d/%d/%d/%d"),Relief?C.ReliefFrom:C.From,Relief?C.ReliefTo:C.MarchTo,int(Relief),R.Side);
            A->Configure(&W,Id,R.Side==Bug?TEXT("spitter"):TEXT("drone"));
            A->FullHealth=Life(R.Side);A->Health=R.Health;A->AttackTime=2.3f;Ref=A;
        }
    }
    void Fight(AETAgent& A,AETCharacter& P,float Delta)
    {
        if(!P.Panel.IsEmpty()&&P.Panel!=TEXT("rail-watch"))return;
        auto& W=*A.World;auto& R=Contact(W.State->Conquest,A.RoadParty!=0);
        if(!R.Side||A.Health<=0)return;
        const auto Before=A.GetActorLocation();A.TickImpact(Delta);A.Phase+=Delta;
        if(!R.Blocked){A.PoseMotion(Delta,Before);return;}
        AETCitySoldier* Unit=nullptr;double Best=MAX_dbl;
        for(auto Weak:W.WatchSoldiers)if(auto* Other=Weak.Get();Other&&(A.RoadParty?Other->Relief:Other->Column)){
            if(A.RoadParty&&Other->File!=W.State->Conquest.Incoming-1)continue;
            const double Dist=FVector::DistSquared2D(Before,Other->GetActorLocation());
            if(Dist<Best){Best=Dist;Unit=Other;}
        }
        if(!Unit)return;
        A.PlayerAggro=FMath::Max(0.f,A.PlayerAggro-Delta);
        const bool ReturnFire=A.PlayerAggro>0&&P.Panel.IsEmpty()&&!A.WakeTruce()&&P.EnemyReacquireTime<=0&&
            FVector::DistSquared2D(Before,P.GetActorLocation())<FMath::Square(3100.);
        const FVector Target=ReturnFire?P.GetActorLocation():Unit->GetActorLocation()+FVector(0,0,95);
        const FVector To=Target-Before;const bool Air=R.Side==Supertech;
        A.UpdateAlert(true,ReturnFire,Delta);
        ETAgentMovement::Face(A,To,Delta);
        const auto Dir=To.GetSafeNormal2D();
        if(Air){
            const auto Side=FVector(-Dir.Y,Dir.X,0);
            ETAgentMovement::FlyTo(A,Target-Dir*980+Side*(130*FMath::Sin(A.Phase*.9))+FVector(0,0,116),365,Delta);
        }else if(To.Size2D()>1120.){
            ETAgentMovement::Walk(A,Dir,210,Delta,Unit);
        }
        A.PoseMotion(Delta,Before);A.AttackTime-=Delta;
        if(A.AttackTime>0){if(Air)A.SetDroneCharge(A.AttackTime<.65f?A.AttackTime:0);return;}
        const FVector Eye=A.GetActorLocation()+FVector(0,0,Air?0:69);
        FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(RailRoadShot),false,&A);
        if(A.GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,Q)&&Hit.GetActor()!=Unit&&Hit.GetActor()!=&P){
            if(!Air)ETAgentMovement::Walk(A,FVector(-Dir.Y,Dir.X,0),170,Delta,Unit);
            return;
        }
        if(auto* Bolt=A.GetWorld()->SpawnActor<AETEnemyBolt>(Eye,To.Rotation())){
            Bolt->Launch(&A,Target,!Air);
            if(!ReturnFire)Bolt->WatchTarget=Unit;
        }
        A.AttackPose=.34f;
        A.AttackTime=ReturnFire?(Air?2.7f:3.6f):(Air?4.2f:5.8f);
        A.SetDroneCharge(0);
    }
    bool ReliefIsNearest(const AETCharacter& P)
    {
        const auto& S=*P.World->State;
        if(!S.Conquest.ReliefRoad.Blocked)return false;
        if(!S.Conquest.MainRoad.Blocked)return true;
        const FVector2D Here(P.GetActorLocation());
        return FVector2D::DistSquared(Here,ReliefPosition(S))<FVector2D::DistSquared(Here,ColumnPosition(S));
    }
    FString Directions(const AETCharacter& P,bool Relief)
    {
        const auto& S=*P.World->State;const auto& C=S.Conquest;
        const auto& R=Relief?C.ReliefRoad:C.MainRoad;
        const auto Offset=Position(S,Relief)-FVector2D(P.GetActorLocation());
        return FString::Printf(TEXT("%s to %s. %s patrol on the road. %d metres, bearing %03d. Can you give us a hand?"),
            Relief?TEXT("Relief squad"):TEXT("Watch squad"),Name(Relief?C.ReliefTo:C.MarchTo),Faction(R),
            FMath::RoundToInt(Offset.Size()/100.),FMath::RoundToInt(ETNav::Bearing(Offset))%360);
    }
    bool Call(AETWorld& W,AETCharacter& P)
    {
        auto& S=*W.State;auto& C=S.Conquest;
        if(C.RadioRest>0||!P.Panel.IsEmpty()||S.Health<=0||W.HasSubtitle()||W.PreparingWords||!W.SpeechQueue.IsEmpty())return false;
        const bool First=ReliefIsNearest(P);
        for(bool Relief:{First,!First}){
            auto& R=Contact(C,Relief);
            if(!R.Blocked||R.Called)continue;
            const auto At=Position(S,Relief);
            if(FVector2D::Distance(At,FVector2D(P.GetActorLocation()))>CallRadius||
               FMath::Abs(P.GetActorLocation().Z-W.SurfaceHeight(At.X,At.Y))>3600)continue;
            R.Called=true;C.RadioRest=180;
            const auto Words=Directions(P,Relief);
            W.Say(Words);
            if(W.Speak(R.Side==Bug?TEXT("wakewatchbug"):TEXT("wakewatchtech"))){
                const auto To=At-FVector2D(P.GetActorLocation());
                W.QueueWords(TEXT("Watch"),FString::Printf(TEXT("Road to %s. %d metres. Bearing %03d."),
                    Name(Relief?C.ReliefTo:C.MarchTo),FMath::RoundToInt(To.Size()/100.),FMath::RoundToInt(ETNav::Bearing(To))%360));
            }else W.QueueWords(TEXT("Watch"),Words);
            W.Save();return true;
        }
        return false;
    }
}
