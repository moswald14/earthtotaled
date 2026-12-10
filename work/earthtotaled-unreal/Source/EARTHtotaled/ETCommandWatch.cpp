#include "ETCommandUI.h"
#include "ETCampaignField.h"
#include "ETCityBattle.h"
#include "ETConquest.h"
#include "ETGame.h"
#include "ETRingLine.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace {
    const FName ReliefFeed(TEXT("ReliefFeed"));
    const FName HidMara(TEXT("HidMaraViewModel"));
}

bool ETCommandUI::WatchingRelief(const AETCharacter& P)
{
    const auto& C=P.World->State->Conquest;
    return C.Incoming>0&&(C.MarchTo==INDEX_NONE||(IsValid(P.RailCamera)&&P.RailCamera->ActorHasTag(ReliefFeed)));
}

void ETCommandUI::SwitchWatch(AETCharacter& P)
{
    const auto& C=P.World->State->Conquest;
    if(P.Panel!=TEXT("rail-watch")||!IsValid(P.RailCamera)||C.MarchTo==INDEX_NONE||C.Incoming<=0)return;
    if(P.RailCamera->ActorHasTag(ReliefFeed))P.RailCamera->Tags.Remove(ReliefFeed);
    else P.RailCamera->Tags.AddUnique(ReliefFeed);
    UpdateWatch(P,0);
    P.World->StopDialogue();P.World->QueueWords(TEXT("Nora"),WatchingRelief(P)?TEXT("Relief squad camera."):TEXT("Main squad camera."));
}

bool ETCommandUI::WatchPosition(const AETCharacter& P,FVector& Focus)
{
    if(P.Panel!=TEXT("rail-watch")||!IsValid(P.RailCamera))return false;
    Focus=P.RailWatchFocus;return true;
}

bool ETCommandUI::BeginWatch(AETCharacter& P)
{
    const auto& C=P.World->State->Conquest;
    if(P.Panel!=TEXT("rail-command")||!ETCampaignField::LiveDesk(P)||(C.MarchTo==INDEX_NONE&&C.Incoming<=0)||
        P.Ride()||AETRingLine::PassengerLine(P)||P.Climbing)return false;
    auto* PC=Cast<APlayerController>(P.GetController());if(!PC)return false;
    auto* Cam=P.GetWorld()->SpawnActor<ACameraActor>();if(!Cam)return false;
    P.RailCamera=Cam;Cam->GetCameraComponent()->SetFieldOfView(74);
    Cam->GetCameraComponent()->PostProcessSettings.WeightedBlendables=P.Camera->PostProcessSettings.WeightedBlendables;
    // Her first-person weapon, reload props and transformed arms all belong to Mara.
    if(!PC->HiddenActors.Contains(&P)){PC->HiddenActors.Add(&P);Cam->Tags.Add(HidMara);}
    auto* Movement=P.GetCharacterMovement();
    P.RailReturnMove=Movement->MovementMode;P.RailReturnCustomMove=Movement->CustomMovementMode;
    Movement->DisableMovement();
    P.OpenPanel(TEXT("rail-watch"),TEXT("Squad radio"),TEXT(""));
    UGameplayStatics::SetGamePaused(&P,false);
    UpdateWatch(P,0);PC->SetViewTarget(Cam);
    return true;
}

void ETCommandUI::UpdateWatch(AETCharacter& P,float Delta)
{
    auto& World=*P.World;auto& S=*World.State;
    const auto& C=S.Conquest;
    if(!IsValid(P.RailCamera)){LeaveWatch(P);return;}
    if(C.MarchTo==INDEX_NONE&&C.Incoming<=0){
        const int Last=P.CommandSite;LeaveWatch(P);
        if(Last>=0&&Last<ETConquest::Sites){
            P.CommandSite=Last;
            const FString City=ETConquest::Name(Last);
            P.PanelBody=ETConquest::Held(S,Last)?City+TEXT(" is secure"):TEXT("Squad lost at ")+City;
            World.StopDialogue();World.QueueWords(TEXT("Nora"),P.PanelBody+TEXT(". Returning to dispatch."));
        }
        return;
    }
    if(C.Incoming<=0)P.RailCamera->Tags.Remove(ReliefFeed);
    const bool Relief=WatchingRelief(P);
    P.CommandSite=Relief?C.ReliefTo:C.MarchTo;
    const FVector2D XY=Relief?ETConquest::ReliefPosition(S):ETWatch::Focus(World);
    const FVector Ground(XY,World.SurfaceHeight(XY.X,XY.Y));
    const bool NewView=Delta<=0||FVector::DistSquared2D(P.RailWatchFocus,Ground)>FMath::Square(8000.);
    P.RailWatchFocus=Ground;
    FVector2D Ahead;
    if(Relief)Ahead=(ETConquest::ReliefPosition(S,2.f)-ETConquest::ReliefPosition(S)).GetSafeNormal();
    else if(C.MarchLeft>0)Ahead=(ETConquest::ColumnPosition(S,2.f)-ETConquest::ColumnPosition(S)).GetSafeNormal();
    else Ahead=ETWatch::EngagementHeading(World);
    if(Ahead.IsNearlyZero())Ahead=NewView?FVector2D(.8,.6):FVector2D(P.RailCamera->GetActorForwardVector()).GetSafeNormal();
    const FVector2D Side(-Ahead.Y,Ahead.X);
    const FVector Look=Ground+FVector(Ahead*120,140);
    const FVector2D EyeXY=XY-Ahead*810+Side*410;
    FVector Eye(EyeXY,FMath::Max(Ground.Z,World.SurfaceHeight(EyeXY.X,EyeXY.Y))+405);
    if(!NewView)Eye=FMath::VInterpTo(P.RailCamera->GetActorLocation(),Eye,Delta,3.f);
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RailCamera),false,&P);
    if(World.GetWorld()->LineTraceSingleByChannel(Hit,Look,Eye,ECC_Visibility,Query)&&Hit.Distance>130)
        Eye=Hit.ImpactPoint+Hit.ImpactNormal*32;
    P.RailCamera->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
    World.StreamAround(Ground);
    World.VisibilityTime-=Delta;
    if(NewView||World.VisibilityTime<=0){World.UpdateVisibility(Ground);World.VisibilityTime=.5f;}
}

void ETCommandUI::LeaveWatch(AETCharacter& P)
{
    if(P.Panel!=TEXT("rail-watch"))return;
    if(auto* PC=Cast<APlayerController>(P.GetController())){
        PC->SetViewTarget(&P);
        if(IsValid(P.RailCamera)&&P.RailCamera->ActorHasTag(HidMara))PC->HiddenActors.Remove(&P);
    }
    if(IsValid(P.RailCamera))P.RailCamera->Destroy();
    P.RailCamera=nullptr;
    P.World->StreamAround(P.GetActorLocation(),true);
    P.World->UpdateVisibility(P.GetActorLocation());
    P.GetCharacterMovement()->SetMovementMode(EMovementMode(P.RailReturnMove),P.RailReturnCustomMove);
    P.CommandSite=ETConquest::Target(*P.World->State);
    if(P.CommandSite==INDEX_NONE)P.CommandSite=ETConquest::Apex;
    P.OpenPanel(TEXT("rail-command"),TEXT("Rail command"),TEXT(""));
}
