#include "ETCityscape.h"
#include "ETGame.h"
#include "ETConquest.h"
#include "ETRing.h"
#include "ETRingLine.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
    struct FVisit { int Site; const TCHAR* Shot; FVector Eye; FVector Aim; };
    // Metres from the landmark or the city origin. Heights are above the city grade.
    const FVisit Tour[]={
        {4,TEXT("signal-heights"),{-12,-108,39},{49,54,32}},
        {5,TEXT("amber-works"),{47,79,25},{-2,-5,18}},
        {3,TEXT("cinder-bowl"),{66,67,40},{0,-1,4}},
        {18,TEXT("apex-capitol"),{-7,37.5,2.5},{0,0,14}},
        {2,TEXT("east-orchard"),{19,34,4.3},{0,0,4}},
        {11,TEXT("lastbell"),{-37,60,11},{0,3,9}},
        {6,TEXT("blackpine"),{-77,-98,13},{-22,45,4}},
        {1,TEXT("cinder-quay"),{-12,-108,39},{-58,55,18}}
    };
}

void ETCityscape::Trial(AETWorld& W,AETCharacter& P,const FString& Route)
{
    static int Step=0,Visit=0,Failures=0;
    static double Since=0;
    static bool Finished=false;
    static FString Report;
    static TWeakObjectPtr<AETItem> Stock;
    if(Finished)return;
    const auto Now=FPlatformTime::Seconds();
    const FString Dir=FPaths::ProjectSavedDir();
    const FString ReportFile=Dir/(Route+TEXT(".txt"));
    const bool Returning=Route==TEXT("cityscape-return"),All=Route==TEXT("cityscape-tour")||Returning;
    auto Check=[&](bool Ok,FString Words){
        Failures+=!Ok;Report+=(Ok?TEXT("PASS "):TEXT("FAIL "))+Words+TEXT("\n");
        FFileHelper::SaveStringToFile(Report,*ReportFile);
    };
    auto Finish=[&](){
        Report+=FString::Printf(TEXT("TOTAL %d failures\n"),Failures);
        FFileHelper::SaveStringToFile(Report,*ReportFile);Finished=true;
        FPlatformMisc::RequestExitWithStatus(false,Failures?2:0);
    };
    auto Advance=[&](){
        Stock.Reset();
        if(!All||++Visit==UE_ARRAY_COUNT(Tour)){
            Check(W.Save(),TEXT("Normal survivor save completed"));Finish();
        }else{Step=1;Since=FPlatformTime::Seconds();}
    };
    if(!Step){
        if(P.Panel!=TEXT("title"))return;
        if(!All){
            while(Visit<UE_ARRAY_COUNT(Tour)&&Route!=FString(TEXT("cityscape-"))+Tour[Visit].Shot)++Visit;
            if(Visit==UE_ARRAY_COUNT(Tour)){Check(false,TEXT("Unknown city tour"));Finish();return;}
        }
        Step=1;Since=Now;P.Action(Returning?TEXT("continue"):TEXT("roam"));return;
    }
    auto& S=*W.State;
    if(P.Panel==TEXT("arrival")){P.Action(TEXT("skip"));return;}
    if(!W.GetWorld()->URL.HasOption(TEXT("ETContinue"))||!P.Panel.IsEmpty()){
        if(Now-Since>75.){Check(false,TEXT("Reached the regular world from the title"));Finish();}
        return;
    }
    if(Returning){
        Check(W.HadSave,TEXT("Continue opened the survivor created on the tour"));
        for(const auto& Entry:Tour){
            const auto Cell=ETConquest::Cell(Entry.Site);
            const auto Kind=Plan(Cell,S.Seed).Venue;
            if(Kind!=EVenue::None){
                Check(S.Consumed.Contains(CacheId(Cell))&&S.MapPins.Contains(Address(Cell,S.RailSeed())),
                    FString(Name(Cell,Kind))+TEXT(" is still searched and pinned in the reopened save"));
            }
        }
        Finish();return;
    }
    auto* PC=Cast<APlayerController>(P.Controller);if(!PC)return;
    auto* Move=P.GetCharacterMovement();
    const auto& Entry=Tour[Visit];
    const auto Town=ETConquest::Cell(Entry.Site);
    const auto Kind=Plan(Town,S.Seed).Venue;
    const bool HasVenue=Kind!=EVenue::None;
    const FVector2D XY=HasVenue?Address(Town,S.RailSeed()):FVector2D(Town)*ETNav::DistrictSpacing;
    const FVector Center(XY,W.Height(XY.X,XY.Y));
    if(Step==1){
        P.TestInvincible=true;W.WeatherOverride=ETClimate::Clear;
        S.ClockOffset=ETDay::At(14)-S.Elapsed;
        if(Visit==0&&All){
            int Outlying=0,Special=0,Capitols=0,Changed=0;
            for(int Y=-24;Y<=24;++Y)for(int X=-24;X<=24;++X){
                const FIntPoint Cell(X,Y);const auto Current=Plan(Cell,S.Seed);
                Capitols+=Current.Venue==EVenue::Capitol;
                if(ETConquest::Site(Cell)!=INDEX_NONE)continue;
                ++Outlying;Special+=Current.Venue!=EVenue::None;
                Changed+=Current.Form!=Plan(Cell,S.Seed^87141).Form;
            }
            Check(Capitols==1&&Plan(ETConquest::Cell(ETConquest::Apex),S.Seed).Venue==EVenue::Capitol,
                  TEXT("The Capitol belongs exclusively to the Apex"));
            Check(Special>Outlying/15&&Special<Outlying/6&&Changed>Outlying/2,
                  FString::Printf(TEXT("%d of %d outlying towns have a major public venue and district profiles vary by world seed"),Special,Outlying));
        }
        auto Eye=Center+Entry.Eye*100.;
        if(Entry.Site==4||Entry.Site==1)
            for(const auto* Line:W.RailLines) if(Line&&Line->Service==ETRing::West){
                const auto Platform=Line->Platform(Entry.Site);
                Eye=Platform.TransformPosition(FVector(0,590,0))+FVector(0,0,180);
                break;
            }
        P.SetBase(static_cast<UPrimitiveComponent*>(nullptr));Move->StopMovementImmediately();Move->DisableMovement();
        P.SetActorLocation(Eye-FVector(0,0,65),false,nullptr,ETeleportType::TeleportPhysics);
        W.StreamAround(Eye,true);W.UpdateVisibility(Eye);
        PC->SetControlRotation((Center+Entry.Aim*100.-Eye).Rotation());
        if(PC->PlayerCameraManager) PC->PlayerCameraManager->SetFOV(Entry.Site==18?90:Entry.Site==2?84:70);
        if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=false;
        P.Gun->SetHiddenInGame(true,true);
        if(HasVenue){
            int Shells=0;
            for(TActorIterator<AStaticMeshActor> It(W.GetWorld());It;++It){
                const UStaticMesh* Mesh=It->GetStaticMeshComponent()->GetStaticMesh();
                if(Mesh&&Mesh->GetName()==Venue(Kind).Mesh&&FVector::Dist2D(It->GetActorLocation(),Center)<5)++Shells;
            }
            Check(Shells==1,FString(Name(Town,Kind))+TEXT(" streamed once at its civic address"));
            const double Clear=TrackClearance(XY,S.RailSeed());
            Check(Clear>=5600.,FString::Printf(TEXT("Venue at %s clears the moving railway envelope"),ETConquest::Name(Entry.Site)));
            int Roots=0;
            for(const auto& Pair:W.Regions) for(auto* Group:Pair.Value->Instances){
                const UStaticMesh* Mesh=Group->GetStaticMesh();
                if(!Mesh||Mesh->GetFName()!=TEXT("SM_Trunk")) continue;
                const FBox Grounds(Center-FVector(4700,2700,6000),Center+FVector(4700,2700,6000));
                for(int I:Group->GetInstancesOverlappingBox(Grounds,true)){
                    FTransform Trunk;Group->GetInstanceTransform(I,Trunk,true);
                    Roots+=OnCivicGround(FVector2D(Trunk.GetLocation()),S.Seed,S.RailSeed());
                }
            }
            Check(Roots==0,TEXT("Forest trees leave the venue grounds open"));
        }else{
            int Towers=0,Sheds=0,Masts=0;TSet<FName> Silhouettes;
            for(TActorIterator<AStaticMeshActor> It(W.GetWorld());It;++It){
                if(ETNav::District(FVector2D(It->GetActorLocation()))!=Town) continue;
                const UStaticMesh* Mesh=It->GetStaticMeshComponent()->GetStaticMesh();if(!Mesh)continue;
                const auto N=Mesh->GetName();
                if(N.StartsWith(TEXT("SM_City"))&&N.EndsWith(TEXT("Tower"))){++Towers;Silhouettes.Add(Mesh->GetFName());}
                if(N==TEXT("SM_CityBroadcastTower"))++Masts;
                if(N.EndsWith(TEXT("TimberShed")))++Sheds;
            }
            Check(Entry.Site==6?Sheds>2&&Towers==0:Towers>=3,
                FString::Printf(TEXT("%s streamed %d skyline towers and %d timber sheds"),ETConquest::Name(Entry.Site),Towers,Sheds));
            if(Entry.Site==4)Check(Masts==1&&Silhouettes.Num()>=3,TEXT("One broadcast mast anchors a skyline with several different building silhouettes"));
        }
        Since=FPlatformTime::Seconds();Step=2;return;
    }
    if(Step==2){
        if(Now-Since<2.4)return;
        P.Gun->SetHiddenInGame(true,true);
        FScreenshotRequest::RequestScreenshot(Dir/(FString(Entry.Shot)+TEXT(".png")),false,false);
        Since=Now;Step=3;return;
    }
    if(Step==3){
        if(Now-Since<1.)return;
        if(!HasVenue){
            if(Entry.Site==4){
                const FVector Eye=Center+FVector(3200,-1950,180);
                P.SetActorLocation(Eye-FVector(0,0,65),false,nullptr,ETeleportType::TeleportPhysics);
                PC->SetControlRotation((Center+FVector(7850,6400,3400)-Eye).Rotation());
                Since=Now;Step=5;return;
            }
            Advance();return;
        }
        const auto Id=CacheId(Town);
        for(TActorIterator<AETItem> It(W.GetWorld());It;++It) if(It->Id==Id){Stock=*It;break;}
        if(!Stock.IsValid()){Check(false,TEXT("Found the public stock actor"));Advance();return;}
        const auto Chart=ETNav::Atlas({1440,900},XY,38500.);
        P.UseMapPoint(Chart.Plot(XY),Chart,false);
        Check(S.MapPins.IsValidIndex(S.TrackedPin)&&S.MapPins[S.TrackedPin].Equals(XY,1.)&&
              PinLabel(XY,S.TrackedPin,S.Seed,S.RailSeed())==Name(Town,Kind),TEXT("Field atlas click tracked the landmark by name"));
        const auto Pavement=XY+FVector2D(0,3000.);
        Move->SetMovementMode(MOVE_Falling);
        P.SetActorLocation(FVector(Pavement,W.SurfaceHeight(Pavement.X,Pavement.Y)+102),false,nullptr,ETeleportType::TeleportPhysics);
        Since=FPlatformTime::Seconds();Step=4;return;
    }
    if(Step==4&&Stock.IsValid()){
        const auto Target=Stock->Mesh->Bounds.Origin;
        const auto Delta=XY+FVector2D(0,Venue(Kind).CacheY+160.)-FVector2D(P.GetActorLocation());
        PC->SetControlRotation((Target-P.Camera->GetComponentLocation()).Rotation());
        if(Delta.Size()>32.) P.AddMovementInput(FVector(Delta.GetSafeNormal(),0),FMath::Clamp(Delta.Size()/150.,.22,1.));
        else Move->StopMovementImmediately();
        if(P.Focus==Stock.Get()&&Delta.Size()<85.){
            const int Scrap=S.Scrap;P.Interact();
            Check(S.Consumed.Contains(CacheId(Town))&&S.Scrap>Scrap,FString(Name(Town,Kind))+TEXT(" entered from the street and looted using normal movement and E"));
            if(Kind==EVenue::Bowl){
                Move->StopMovementImmediately();
                PC->SetControlRotation((Center+FVector(-1730,-1600,380)-P.Camera->GetComponentLocation()).Rotation());
                Since=Now;Step=5;return;
            }
            Advance();return;
        }
    }
    if(Step==5&&Now-Since>=1.1){
        FScreenshotRequest::RequestScreenshot(Dir/(Entry.Site==4?TEXT("signal-street.png"):TEXT("inside-cinder-bowl.png")),false,false);
        Since=Now;Step=6;return;
    }
    if(Step==6&&Now-Since>=.9){Advance();return;}
    if(Now-Since>36.){
        Check(false,FString::Printf(TEXT("Walk to %s at %s, local offset %s, focus %s"),Name(Town,Kind),*XY.ToString(),*(P.GetActorLocation()-Center).ToString(),P.Focus?*P.Focus->Id:TEXT("-")));
        Advance();
    }
}
