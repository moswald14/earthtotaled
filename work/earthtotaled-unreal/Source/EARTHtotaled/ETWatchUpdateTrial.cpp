#include "ETWatchUpdateTrial.h"
#include "ETCityBattle.h"
#include "ETCityWorks.h"
#include "ETRoadWatch.h"
#include "ETGame.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

namespace {
    using namespace ETConquest;
    using FCheck=TFunctionRef<void(bool,const FString&)>;
    void Move(AETWorld& W,AETCharacter& P,FVector2D Where){
        FVector At(Where,W.SurfaceHeight(Where.X,Where.Y)+100);
        W.StreamAround(At,true);P.GetCharacterMovement()->StopMovementImmediately();P.SetActorLocation(At);
    }
    void Shot(const TCHAR* File){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/File,false,false);}
    bool Industry(AETWorld& W,AETCharacter& P,int& Step,double& Since,FCheck Check){
        auto& S=*W.State;auto& C=S.Conquest;
        const int City=1;const auto Here=Cell(City);
        if(Step==0){
            CommitDefense(S,City);
            auto& Town=S.Towns.FindOrAdd(Here);Town.Dead=(1<<W.TownPopulation(Here,Town.Wave))-1;
            Check(TrySecure(W,City)&&Held(S,City),"Clearing the real Cinder zombie roster unlocks its specialization and regular recruiting");
            Check(!ETCityWorks::Assign(S,7,EETCityWork::Water),"An infested station cannot choose a crew");
            P.Pause();P.Action("rail-command");P.Action("rail-site-1");P.Action("rail-works");
            Check(P.Panel=="rail-works"&&P.CommandSite==City,"A reclaimed city's Rail Command button opens all four specializations");
            P.Action("rail-job-Farm");
            Advance(W,599);Check(ETCityWorks::At(S,City).Rations==0,"No rations are produced prematurely");
            Advance(W,1);Check(ETCityWorks::At(S,City).Rations==3,"A farm completes its first ten-minute ration delivery");
            P.Action("rail-collect");Check(ETCityWorks::At(S,City).Rations==3,"The distant depot cannot be claimed remotely");
            Advance(W,24);P.Action("rail-job-Water");
            Check(ETCityWorks::At(S,City).Seconds==0&&ETCityWorks::At(S,City).Rations==3,"Changing crews starts a fresh shift and preserves completed stock");
            Advance(W,600);P.Action("rail-job-Candybar");Advance(W,600);
            const auto& Works=ETCityWorks::At(S,City);
            Check(Works.Rations==3&&Works.Bottles==2&&Works.Wrappers==12,"Each supply job makes the advertised inventory resource");
            P.Action("rail-job-Attack");
            C.RecruitElapsed[City]=RecruitPeriod-1;C.Workshops[City].Seconds=RecruitPeriod-1;
            const int Ready=C.Soldiers+C.MarchStrength+C.Incoming;
            Advance(W,1);
            Check(C.Soldiers+C.MarchStrength+C.Incoming==Ready+2,"An attack city produces the regular recruit and its additional local soldier");
            P.Action("rail-job-Water");ETCityWorks::Produce(C.Workshops[City],10000.);
            Check(Works.Bottles==12&&Works.Rations==3&&Works.Wrappers==12,"A full water depot stops at its cap and leaves other supplies intact");
            P.Action("rail-work-back");P.Action("rail-continue");Move(W,P,Objective(City));P.TownPanel(Here);P.Action("rail-works");
            Check(P.Panel=="rail-works"&&P.WorksFromTown&&P.CommandSite==City,"The city's actual settlement board opens its local depot");
            const auto BoardAt=Objective(City)+FVector2D(640,-150);
            W.EnsureRegion(FIntPoint(FMath::FloorToInt(BoardAt.X/W.RegionSize),FMath::FloorToInt(BoardAt.Y/W.RegionSize)));
            int Pumps=0;
            for(TActorIterator<AETItem> It(W.GetWorld());It;++It)if(It->Kind=="townboard"&&ETNav::District(FVector2D(It->GetActorLocation()))==Here){
                TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
                for(auto* Part:Parts)if(Part->ComponentHasTag(TEXT("CityWorkDisplay"))&&Part->GetStaticMesh())++Pumps;
            }
            Check(Pumps==2,"The streamed settlement board displays the water crew's physical pump and tank");
            Since=FPlatformTime::Seconds();Step=1;return false;
        }
        if(FPlatformTime::Seconds()-Since<1.2)return false;
        if(Step==1){Shot(TEXT("cinder-city-works.png"));Since=FPlatformTime::Seconds();Step=2;return false;}
        const int Food=S.Inventory.FindRef("food"),Water=S.Water,Money=S.Gold;
        P.Action("rail-collect");P.Action("rail-collect");
        const auto& Works=ETCityWorks::At(S,City);
        Check(!Works.Rations&&!Works.Bottles&&!Works.Wrappers&&S.Inventory.FindRef("food")==Food+3&&S.Water==Water+12&&S.Gold==Money+12,
            "One local collection credits real food, water and wrappers exactly once");
        P.Action("rail-job-Candybar");ETCityWorks::Produce(C.Workshops[City],375.);P.ClosePanel();
        Check(P.Panel=="town","Escape returns the player to the settlement board");
        P.ClosePanel();
        Check(Valid(S)&&W.Save(),"The working city's choice and unfinished shift save in a normal survivor slot");
        return true;
    }
    bool Road(AETWorld& W,AETCharacter& P,int& Step,double& Since,FCheck Check){
        auto& S=*W.State;auto& C=S.Conquest;
        static float ClockAtStop=0,HealthAtStop=0;
        static bool Exchanged=false,Photographed=false;
        if(Step==0){
            C.From=0;C.MarchTo=1;C.MarchDuration=MarchSeconds(S,0,1);C.MarchLeft=C.MarchDuration;
            C.MarchStrength=2;C.Soldiers=0;C.ReservesByCity[0]=0;C.WatchHealth.Init(0.f,MaximumSquad);C.WatchHealth[0]=C.WatchHealth[1]=100;
            int Found=0;const int Seed=S.Seed;
            for(int Test=0;Test<14&&!Found;++Test){
                S.Seed=Seed+Test;C.MainRoad={};ETRoadWatch::Hold(W,false,.5f);Found=C.MainRoad.Side;
            }
            S.Seed=Seed;
            Check(Found&&C.MainRoad.StopLeft>0,"A normal dispatched patrol selects a reachable highway exit outside town");
            if(!Found)return true;
            C.MainRoad.Side=1;C.MainRoad.Health=78;C.MarchLeft=C.MainRoad.StopLeft+.3f;
            Advance(W,1);ClockAtStop=C.MarchLeft;
            Check(C.MainRoad.Blocked&&FMath::IsNearlyEqual(ClockAtStop,C.MainRoad.StopLeft,.05f),"A Bug roadblock stops the actual marching clock");
            W.StopDialogue();
            Check(!ETRoadWatch::Call(W,P)&&!C.MainRoad.Called,"A survivor still back at Shelter gets no distant call");
            const auto Center=ColumnPosition(S);
            const auto Along=(ColumnPosition(S,5)-Center).GetSafeNormal();
            const auto Right=FVector2D(-Along.Y,Along.X);
            Move(W,P,Center-Along*480+Right*520);P.TestInvincible=true;P.GetCharacterMovement()->DisableMovement();
            W.WatchTick=0;W.TickCityBattle(&P,.05f);
            auto* Bug=W.RoadPatrols[0].Get();
            W.StopDialogue();Check(Bug&&Bug->Kind=="spitter"&&C.MarchStrength==2,"The blockade streams an actual Bug spitter and both volunteers onto the road");
            Check(ETRoadWatch::Call(W,P)&&C.MainRoad.Called&&W.VoiceId==TEXT("wakewatchbug")&&W.HasSubtitle()&&!ETRoadWatch::Call(W,P),"Nearby Mara receives one voiced and captioned call with the destination, distance and bearing");
            FString Error;const auto Export=FPaths::ProjectSavedDir()/TEXT("road-contact.etsave");
            const auto* Copy=P.ExportProfile(&S,Export,Error)?P.ReadProfile(Export,Error):nullptr;
            Check(Copy&&Valid(*Copy)&&Copy->Conquest.MainRoad.Blocked&&Copy->Conquest.MainRoad.Called&&Copy->Conquest.MainRoad.Health==C.MainRoad.Health,
                "A survivor export retains the roadblock, patrol health and already-sent call");
            if(!Bug)return true;
            HealthAtStop=Bug->Health;Bug->AttackTime=.55f;
            if(auto* PC=Cast<APlayerController>(P.Controller))PC->SetControlRotation((Bug->AimPoint()-P.Camera->GetComponentLocation()).Rotation());
            Step=1;Since=FPlatformTime::Seconds();return false;
        }
        if(Step==1){
            auto* Enemy=W.RoadPatrols[0].Get();
            const float Harm=200.f-SoldierHealth(S,0)-SoldierHealth(S,1);
            if(!Photographed&&FPlatformTime::Seconds()-Since>=1.2){Shot(TEXT("roadside-call.png"));Photographed=true;}
            if(Enemy&&Enemy->Health<HealthAtStop&&Harm>0)Exchanged=true;
            if((!Exchanged||C.MainRoad.Exchanges<3)&&FPlatformTime::Seconds()-Since<55&&Enemy)return false;
            Check(Exchanged&&C.MarchLeft==ClockAtStop,FString::Printf(TEXT("Both sides exchange real hits while the squad holds its ground (patrol %.0f HP, watch %.0f damage taken)"),Enemy?Enemy->Health:0,Harm));
            Check(Enemy&&Enemy->Health>0&&C.MainRoad.Exchanges>=3,"The volunteers are still pinned after the complete voice call, giving Mara time to intervene");
            if(Enemy)Enemy->TakeDamage(300,FDamageEvent(),P.Controller,&P);
            Advance(W,1);Check(!C.MainRoad.Blocked&&C.MarchLeft<ClockAtStop,"Mara can clear the real patrol and the original squad resumes its saved route");
            C.Incoming=2;C.ReliefFrom=0;C.ReliefTo=1;C.ReliefLeft=ClockAtStop;
            C.ReliefRoad={};C.ReliefRoad.Side=2;C.ReliefRoad.Health=60;C.ReliefRoad.StopLeft=ClockAtStop;C.ReliefRoad.Blocked=true;
            W.WatchTick=0;W.TickCityBattle(&P,.1f);W.StopDialogue();
            Check(W.RoadPatrols[1].IsValid()&&W.RoadPatrols[1]->Kind=="drone"&&!ETRoadWatch::Call(W,P),"Supertech scouts can also stop relief troops; the radio cooldown suppresses a second call");
            C.RadioRest=0;
            Check(ETRoadWatch::Call(W,P)&&C.ReliefRoad.Called&&W.VoiceId==TEXT("wakewatchtech")&&W.HasSubtitle(),
                "When the channel is free a nearby relief squad gives its own voiced Supertech warning");
            Move(W,P,Objective(0));W.TickCityBattle(&P,.1f);const float Before=C.ReliefLeft;
            Advance(W,110);
            Check(!C.ReliefRoad.Blocked&&C.ReliefLeft<Before&&C.Incoming>0&&C.ReliefWound>0,"A distant relief team can win unaided and carry its wounds down the road");
            Check(Valid(S),"Road casualties and renewed marching serialize as a valid campaign");
            return true;
        }
        return true;
    }
    bool CastPhoto(AETWorld& W,AETCharacter& P,int& Step,double& Since,FCheck Check){
        P.Gun->SetHiddenInGame(true,true);
        P.Camera->SetFieldOfView(58);
        if(Step==0){
            // Photo the same meshes and materials used by the watch, the quest and the settlement contacts.
            const auto Highway=ETNav::Site(FIntPoint::ZeroValue,0);
            const FVector2D Yard=Highway.Exit-Highway.Along*3500+Highway.Inward*880;
            Move(W,P,Yard+FVector2D(335,-15));P.GetCharacterMovement()->DisableMovement();P.TestInvincible=true;
            P.Camera->SetRelativeLocation(FVector(0,0,42));
            const FVector Aim(Yard,W.SurfaceHeight(Yard.X,Yard.Y)+102);
            if(auto* PC=Cast<APlayerController>(P.Controller)){
                if(auto* HUD=PC->GetHUD())HUD->bShowHUD=false;
                PC->SetControlRotation((Aim-P.Camera->GetComponentLocation()).Rotation());
            }
            for(int I=0;I<2;++I){
                const auto XY=Yard+FVector2D(I*32,(I?1:-1)*52.);
                const FVector Place(XY,W.SurfaceHeight(XY.X,XY.Y));
                auto* Soldier=W.GetWorld()->SpawnActor<AETCitySoldier>(Place,FRotator(0,I?-13:14,0));
                Soldier->Enlist(W,0,I,false);
                UStaticMesh* Mesh=Soldier->Body->GetStaticMesh();
                Check(Mesh&&Mesh->GetNumTriangles(0)>10000&&Soldier->Body->GetNumMaterials()>=8,
                    FString::Printf(TEXT("Volunteer %d uses its detailed cooked uniform and physical surface slots"),I+1));
            }
            for(const TCHAR* Name:{TEXT("SM_Contact"),TEXT("SM_KitVenn"),TEXT("SM_ThrumGuide"),TEXT("SM_SaltMechanic"),TEXT("SM_HollowWalker"),TEXT("SM_QuayWalker")}){
                const FString Path=FString(TEXT("/Game/EARTHtotaled/Art/"))+Name+TEXT(".")+Name;
                auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
                Check(Mesh&&Mesh->GetNumTriangles(0)>1600,FString(Name)+TEXT(" loads its character geometry from the game package"));
            }
            Step=1;Since=FPlatformTime::Seconds();return false;
        }
        if(FPlatformTime::Seconds()-Since<1.5)return false;
        if(Step==1){Shot(TEXT("shelter-volunteers.png"));Step=2;Since=FPlatformTime::Seconds();return false;}
        return true;
    }
}
bool ETWatchUpdateTrial::Run(AETWorld& W,AETCharacter& P,const FString& Route,TFunctionRef<void(bool,const FString&)> Check)
{
    static int Step=0;static double Since=0;
    if(Route=="rail-industry")return Industry(W,P,Step,Since,Check);
    if(Route=="rail-escort")return Road(W,P,Step,Since,Check);
    if(Route=="rail-cast")return CastPhoto(W,P,Step,Since,Check);
    const auto& Works=ETCityWorks::At(*W.State,1);
    if(Route=="rail-industry-return")
        Check(W.HadSave&&ETConquest::Held(*W.State,1)&&Works.Role==EETCityWork::Candybar&&Works.Seconds>=375&&Works.Seconds<390&&
            !Works.Rations&&!Works.Bottles&&!Works.Wrappers,"Fresh-process Continue restores the choice, exact partial shift and empty collected bins");
    else{
        TArray<uint8> Bytes;const auto Path=FPaths::ProjectSavedDir()/TEXT("previous-watch.sav");
        const auto* Old=FFileHelper::LoadFileToArray(Bytes,*Path)?Cast<UETSave>(UGameplayStatics::LoadGameFromMemory(Bytes)):nullptr;
        const auto& Current=W.State->Conquest;
        Check(Old&&W.HadSave&&Current.Active&&Current.Workshops.IsEmpty()&&ETConquest::Valid(*W.State)&&
            Old->Conquest.HeldMask==Current.HeldMask&&Old->Conquest.Soldiers+Old->Conquest.MarchStrength+Old->Conquest.Incoming==Current.Soldiers+Current.MarchStrength+Current.Incoming&&
            Old->Seed==W.State->Seed&&Old->Wake.Chapter==W.State->Wake.Chapter&&FMath::Abs(ETConquest::CityRecruitLeft(*Old,0)-ETConquest::CityRecruitLeft(*W.State,0))<3,
            "A real 1.23 survivor preserves cities, total soldiers, draft clock, seed and Kit progress; held cities have their choice available");
    }
    return true;
}
