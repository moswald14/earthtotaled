#include "ETGame.h"
#include "Engine/DamageEvents.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "ETRingLine.h"
#include "ETGeology.h"
#include "ETWatershedRoad.h"
#include "ETWakeVehicle.h"
#include "ETWake.h"
#include "ETDayCycle.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void ETRailClearanceTrial(AETWorld& World,AETCharacter& Survivor);

// Executed exclusively by the existing opt-in, disposable-profile shipping trial dispatcher.
namespace ETWatershed
{
    static void Record(const FString& S){
        FFileHelper::SaveStringToFile(S+LINE_TERMINATOR,*(FPaths::ProjectSavedDir()/TEXT("watershed-trial.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
    }
    static bool Good=true;
    static void Check(bool Pass,const FString& What){Good&=Pass;Record((Pass?TEXT("PASS "):TEXT("FAIL "))+What);}
    static void Survey(AETWorld& W)
    {
        for(int Test=0;Test<4;++Test){
            const int Seed=Test==3?913:Test<2?771122:428271;
            const double Lat=Test==0?5.:Test==1?68.:-33.,Lon=Test==0?11.:Test==1?-148.:92.;
            FPlan P,Repeat,Other;P.Generate(1,Seed,Lat,Lon);Repeat.Generate(1,Seed,Lat,Lon);Other.Generate(1,Seed,Lat+1.,Lon);
            bool Stable=true;double Grade=0,LastZ=0;FVector2D LastP;
            for(int I=0;I<=340;++I){
                const auto At=P.Road(I*500.);const auto V=P.Section(I*500.);const auto G=P.Ground(At,400.);
                Stable&=G.Height==Repeat.Ground(At,400.).Height&&At.Equals(Repeat.Road(I*500.),.0001);
                if(I>0)Grade=FMath::Max(Grade,FMath::Abs(V.RoadZ-LastZ)/FMath::Max(1.,(At-LastP).Size()));
                LastZ=V.RoadZ;LastP=At;
            }
            Check(Stable&&P.Signature!=Other.Signature&&P.Place(Mill)!=Other.Place(Mill),FString::Printf(TEXT("Seed %d at %.1f, %.1f / reproducible and geographic"),Seed,Lat,Lon));
            Check(Grade<.13&&P.Ground(P.Place(Lake),0.).Open&&P.Section(75500.).Width>P.Section(28000.).Width*6,FString::Printf(TEXT("Surveyed county grade %.1f%%; reservoir widens from the headwater"),Grade*100));
            int Crossings=0;double Gap=0;
            for(int Line=0;Line<ETRing::Services;++Line){
                TArray<ETNav::FSite> Sites;FBox2D Box(ForceInit);
                const int N=ETRing::SpanCount(Line)*4;
                const auto At=[&](int I){return ETRing::Track(Line,(ETRing::Shuttle(Line)?1.:UE_TWO_PI)*I/N,-Seed);};
                for(int I=0;I<=N;I+=4)Box+=At(I);
                ETNav::Sites(Box.ExpandBy(18000),[&](const auto& Entry){Sites.Add(Entry);});
                for(int I=0;I<=N;++I){const auto Pnt=At(I);for(const auto& Site:Sites)if(Site.InGrounds(Pnt,500.))++Crossings;}
                for(int I=0;I<ETRing::StopCount(Line);++I)Gap=FMath::Max(Gap,(ETRing::Track(Line,ETRing::DockParam(Line,I),-Seed)-ETRing::Dock(Line,I)).Size());
            }
            Check(Crossings==0&&Gap<25.,FString::Printf(TEXT("All four rail services: %d faction incursions with 5 m margin; largest station offset %.1f cm"),Crossings,Gap));
        }
        FPlan Legacy;Legacy.Generate(0,75,63,24);Check(!Legacy.Active()&&Legacy.Ground({71200,-81000},147.25).Height==147.25,TEXT("Unversioned slots retain their original terrain function"));
    }
    static void Legacy(AETWorld& W,AETCharacter& P)
    {
        static TStrongObjectPtr<UETSave> Original;static bool Travelled=false,Finished=false;if(Finished)return;
        if(!Original.IsValid())Original.Reset(Cast<UETSave>(UGameplayStatics::LoadGameFromSlot(W.SaveSlot,0)));
        if(!Original.IsValid()){Check(false,TEXT("Disposable legacy fixture missing"));Finished=true;FPlatformMisc::RequestExitWithStatus(false,2);return;}
        if(!Travelled){Travelled=true;P.TravelSlot(W.ActiveSlot,true);return;}
        bool Same=true;
        for(const TCHAR* Key:{TEXT("Seed"),TEXT("BoreCuts"),TEXT("SquareCuts"),TEXT("MinedVeins"),TEXT("Builds"),TEXT("TrenchSides"),TEXT("Quests"),TEXT("Cores"),TEXT("Towns"),TEXT("Consumed"),TEXT("Water")}){
            const FProperty* Field=FindFProperty<FProperty>(UETSave::StaticClass(),FName(Key));
            if(Field)Same&=Field->Identical_InContainer(W.State,Original.Get());
        }
        Check(W.HadSave&&W.Watershed.Active()==(Original->WatershedEdition==1)&&W.State->WatershedWatch==Original->WatershedWatch&&W.State->RailSeed()==Original->RailSeed(),TEXT("Copied survivor loads with the original ground, station watch and track survey"));
        Check(W.State->InfestedEdition==Original->InfestedEdition&&W.State->OwnsBorer&&W.State->OwnsJet,TEXT("Historical survivors retain both powered tools and their own settlement layout"));
        Check(Same&&W.State->Wake.Chapter==Original->Wake.Chapter&&W.State->Conquest.Active==Original->Conquest.Active,
            FString::Printf(TEXT("Restored legacy quest, campaign, supplies, buildings and terrain edits / %d round cuts, %d structures"),W.State->BoreCuts.Num(),W.State->Builds.Num()));
        Finished=true;Record(Good?TEXT("COMPLETE PASS"):TEXT("COMPLETE FAIL"));Original.Reset();FPlatformMisc::RequestExitWithStatus(false,Good?0:2);
    }
    void Trial(AETWorld& W,AETCharacter& P,const FString& Route)
    {
        if(Route==TEXT("watershed-legacy")){Legacy(W,P);return;}
        if(Route==TEXT("watershed-clearance")){ETRailClearanceTrial(W,P);return;}
        static int Phase=0,Scene=0;static double Since=0,StartFuel=0,BaseZ=0,Begin=0;
        static FVector Start;static bool Shot=false,Ended=false;static int32 BeforeWater=0,BeforeCores=0;static uint32 SurveyId=0;
        if(Ended)return;auto& S=*W.State;auto& Plan=W.Watershed;const auto Now=FPlatformTime::Seconds();
        auto Next=[&](int N){Phase=N;Since=Now;};
        auto End=[&](){Ended=true;Record(Good?TEXT("COMPLETE PASS"):TEXT("COMPLETE FAIL"));FPlatformMisc::RequestExitWithStatus(false,Good?0:2);};
        if(!Begin)Begin=Now;if(Now-Begin>390){Check(false,FString::Printf(TEXT("Timed out at phase %d, place %d"),Phase,Scene));End();return;}
        auto Stream=[&](FVector2D XY){const FIntPoint C(FMath::FloorToInt(XY.X/W.RegionSize),FMath::FloorToInt(XY.Y/W.RegionSize));W.EnsureRegion(C);};
        auto View=[&](FVector Eye,FVector Look){P.SetActorLocation(Eye-FVector(0,0,68),false,nullptr,ETeleportType::TeleportPhysics);P.Controller->SetControlRotation((Look-Eye).Rotation());};
        auto Ground=[&](FVector2D At,double Up){return FVector(At,W.SurfaceHeight(At.X,At.Y)+Up);};
        auto Free=[&](){P.Panel.Empty();P.InTitleContext=false;UGameplayStatics::SetGamePaused(&W,false);P.SetMouseMode(false);P.TestInvincible=true;};
        if(Phase==0){
            Free();Survey(W);
            if(Route==TEXT("watershed-math")){End();return;}
            Check(Plan.Active(),TEXT("Packaged new world owns a first watershed"));
            double Clearance=DBL_MAX,StopHeight=0.,Grade=0.,ShoulderGap=0.,RailGrade=0.;
            int HighestLine=0,HighestStop=0;
            for(auto* Line:W.RailLines){
                FVector LastRail;
                for(int I=0;I<=ETRing::SpanCount(Line->Service)*4;++I){
                    const auto At=Line->RoutePoint(I*ETRing::StepSize(Line->Service)/4.);
                    if(I)RailGrade=FMath::Max(RailGrade,FMath::Abs(At.Z-LastRail.Z)/FMath::Max(1.,FVector::Dist2D(At,LastRail)));
                    LastRail=At;
                    Clearance=FMath::Min(Clearance,At.Z-W.Height(At.X,At.Y));
                }
                for(int I=0;I<ETRing::StopCount(Line->Service);++I){
                    const auto At=Line->Platform(I).GetLocation();const double Rise=At.Z-W.Height(At.X,At.Y);
                    if(Rise>StopHeight){StopHeight=Rise;HighestStop=I;HighestLine=Line->Service;}
                }
            }
            FVector Old=FVector::ZeroVector;
            for(int I=0;I<=346;++I){
                const double Along=I*500.;const auto XY=Plan.Road(Along);const double Earth=W.Height(XY.X,XY.Y);
                const FVector At(XY,DeckHeight(Plan,XY,Earth));
                if(I)Grade=FMath::Max(Grade,FMath::Abs(At.Z-Old.Z)/FMath::Max(1.,FVector::Dist2D(At,Old)));
                if(Along<88800.||Along>106600.)ShoulderGap=FMath::Max(ShoulderGap,FMath::Abs(At.Z-Earth));
                Old=At;
            }
            Check(Clearance>220.,FString::Printf(TEXT("Four live guideways: minimum terrain clearance %.1f m"),Clearance*.01));
            Check(StopHeight<600.,FString::Printf(TEXT("Highest boarding platform %.1f m at service %d stop %d"),StopHeight*.01,HighestLine,HighestStop));
            Check(RailGrade<=.126,FString::Printf(TEXT("Steepest measured railway grade across all four services %.2f%%"),RailGrade*100.));
            Check(Grade<.16&&ShoulderGap<48.,FString::Printf(TEXT("County road including highway intersections: steepest 5 m grade %.1f%%; maximum road-to-ground gap outside bridge %.1f cm"),100*Grade,ShoulderGap));
            SurveyId=Plan.Signature;BeforeCores=S.Cores;S.ClockOffset=ETDay::At(13)-S.Elapsed;W.WeatherOverride=ETClimate::Clear;W.UpdateDaylight();
            // The actual crash handoff issues the first firearm and starts the finite gate encounter.
            S.ArrivalStage=0;P.Panel=TEXT("arrival");P.FinishArrival();Free();W.StreamAround(S.Position,true);
            Check(S.WatershedWatch==1,TEXT("Crash handoff arms the south-gate defense"));Next(1);return;
        }
        if(Phase==1){
            UpdateOpening(W);int Seen=0;
            for(int I=0;I<3;++I){const auto Id=FString::Printf(TEXT("watershed-watch-%d"),I);
                if(auto* A=W.LiveThreats.FindRef(Id);IsValid(A)){++Seen;A->TakeDamage(450,FDamageEvent(),P.Controller,&P);}else if(S.Consumed.Contains(Id))++Seen;}
            if(Seen<3&&Now-Since<9)return;
            UpdateOpening(W);Check(S.WatershedWatch==2,TEXT("Three credited Drained deaths restore access to the breaker"));
            P.SetActorLocation(W.RingTrain->StreetLift(0)+FVector(0,0,93));W.RingTrain->UseStation(P);
            Check(S.WatershedWatch==3&&S.Cores==BeforeCores,TEXT("Street-lift interaction restores train and preserves campaign chapter"));
            if(!S.OwnsJet||!S.OwnsBorer){
                S.Scrap+=18;P.OpenPanel(TEXT("bench"),TEXT("Shelter workbench"),TEXT(""));
                P.Action(TEXT("fit-borer"));P.Action(TEXT("fit-jet"));P.ClosePanel();
                Check(S.OwnsJet&&S.OwnsBorer,TEXT("Field crew acquires the drilling head and jet rig at normal prices"));
            }
            auto A=Plan.Road(46700.);Stream(A);P.SetActorLocation(Ground(A,105));P.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            P.Controller->SetControlRotation(FVector(Plan.Road(47200.)-A,0).Rotation());Start=P.GetActorLocation();Next(2);return;
        }
        if(Phase==2){
            P.AddMovementInput(FVector(Plan.Road(47200.)-Plan.Road(46700.),0).GetSafeNormal(),1);
            if(Now-Since<2.2)return;
            const double D=FVector::Dist2D(Start,P.GetActorLocation());
            Check(D>160&&P.GetCharacterMovement()->IsMovingOnGround(),FString::Printf(TEXT("On-foot collision and walking on the county road: %.1f m"),D*.01));
            BaseZ=P.GetActorLocation().Z;StartFuel=S.JetFuel=100;P.JumpPress();Next(3);return;
        }
        if(Phase==3){
            if(!P.GetCharacterMovement()->IsFalling()&&Now-Since<1)return;
            P.JumpRelease();P.JumpPress();Next(4);return;
        }
        if(Phase==4){
            if(Now-Since<1.2)return;
            const double Rise=P.GetActorLocation().Z-BaseZ;
            Check(P.JetUsed&&Rise>180.&&S.JetFuel<StartFuel,FString::Printf(TEXT("Double jump and jetpack: %.1f m rise, %.1f fuel used"),Rise*.01,StartFuel-S.JetFuel));P.JumpRelease();
            S.Wake.Chapter=ETWake::Driving;W.RefreshWake();
            if(!W.WakeCar){Check(false,TEXT("Roadster available"));Next(6);return;}
            const double Along=94900.;const auto XY=Plan.Road(Along);Stream(XY);
            const FVector DesignDeck(XY,DeckHeight(Plan,XY,W.Height(XY.X,XY.Y))+18.);
            FHitResult DeckHit;FCollisionQueryParams DeckQuery(SCENE_QUERY_STAT(CountyBridgeDeck),true,&P);
            const bool DeckFound=W.GetWorld()->LineTraceSingleByChannel(DeckHit,DesignDeck+FVector(0,0,45),DesignDeck-FVector(0,0,50),ECC_Visibility,DeckQuery);
            Check(DeckFound&&DeckHit.GetComponent()&&DeckHit.GetComponent()->ComponentHasTag(TEXT("CountyBridgeDeck"))&&FMath::Abs(DeckHit.ImpactPoint.Z-DesignDeck.Z)<20.,TEXT("Bridge collision follows the designed deck in world coordinates"));
            auto& V=W.WakeCar->State();V.Position=FVector(XY,DeckHeight(Plan,XY,W.SurfaceHeight(XY.X,XY.Y))+49.);
            V.Heading=FVector(Plan.Road(Along+400.)-XY,0).Rotation().Yaw;V.Speed=0;V.Started=false;
            W.WakeCar->SetActorLocationAndRotation(V.Position,FRotator(0,V.Heading,0));P.SetActorLocation(V.Position+FVector(0,-150,60));P.EnterRide(W.WakeCar);P.TurnTool();
            Start=V.Position;Next(5);return;
        }
        if(Phase==5){
            auto& V=W.WakeCar->State();const auto XY=FVector2D(V.Position);const auto L=Plan.Local(XY);
            const auto Ahead=Plan.Road(L.X+390.);const double Turn=FMath::FindDeltaAngleDegrees(double(V.Heading),FVector(Ahead-XY,0).Rotation().Yaw);
            P.DriveAxis=1;P.SteerAxis=FMath::Clamp(Turn/18.,-1.,1.);
            if(Now-Since<3.4)return;
            const double D=FVector::Dist2D(Start,V.Position);
            Check(P.Ride()==W.WakeCar&&V.Started&&D>800.&&V.Position.Z>W.SurfaceHeight(XY.X,XY.Y)+60.,
                FString::Printf(TEXT("Roadster traverses the dam deck: %.1f m, %.1f m above bed"),D*.01,(V.Position.Z-W.SurfaceHeight(XY.X,XY.Y))*.01));
            V.Speed=0;P.LeaveRide();Next(6);return;
        }
        if(Phase==6){
            auto& L=*W.RingTrain;S.RingClock=ETRing::Dwell+1.;L.PositionCar(S.RingClock);
            const auto At=L.Deck->GetComponentLocation();Stream(FVector2D(At));P.SetActorLocation(At+FVector(0,0,126));
            P.GetCharacterMovement()->SetMovementMode(MOVE_Walking);P.SetBase(L.Deck);Start=At;Next(7);return;
        }
        if(Phase==7){
            if(Now-Since<3.2)return;auto& Rail=*W.RingTrain;const double D=FVector::Dist2D(Start,P.GetActorLocation());
            Check(Rail.Riding(P)&&D>1800.,FString::Printf(TEXT("Passenger on moving west deck: %.1f m, speed %.0f km/h"),D*.01,Rail.Phase.Speed*.036));
            P.SetBase(static_cast<UPrimitiveComponent*>(nullptr));P.GetCharacterMovement()->DisableMovement();
            if(auto* PC=Cast<APlayerController>(P.Controller))if(auto* HUD=PC->GetHUD())HUD->bShowHUD=false;
            for(auto* Part:{P.Gun,P.LoadHand,P.LoadProp})if(Part)Part->SetHiddenInGame(true,true);
            Next(8);return;
        }
        const TCHAR* Photos[]={TEXT("01-reservoir"),TEXT("02-switchback-mill"),TEXT("03-dam-and-road"),TEXT("04-cinder-quay"),TEXT("05-survey-gallery"),TEXT("06-west-rail")};
        if(Phase==8){
            FVector Eye,Look;
            if(Scene==0){const auto V=Plan.Section(74200);Eye=Ground(Plan.XY(74600,V.Center+V.Width+3200),2750);Look=Ground(Plan.XY(78500,V.Center-8000),120);}
            if(Scene==1){const auto A=Plan.Place(Mill);Eye=Ground(A-Plan.Forward*5200.+Plan.Right*1400.,1240);Look=Ground(A,530);}
            if(Scene==2){const auto A=Plan.Place(Dam);Eye=Ground(A+Plan.Forward*6300.+Plan.Right*3900.,2050);Look=FVector(A,Plan.Section(97500).RoadZ-260);}
            if(Scene==3){const auto A=ETRing::CityStation(1);Eye=Ground(A+FVector2D(-6200,-23500),3100);Look=Ground(A+FVector2D(2500,1600),1450);}
            if(Scene==4){const auto A=Plan.Place(Gallery);auto Inside=A+Plan.Forward*1660.;Eye=Ground(Inside,-425);Look=Ground(A+Plan.Forward*2690.+Plan.Right*90.,-685);P.Flashlight->SetVisibility(true);}
            if(Scene==5){const auto A=W.RingTrain->RoutePoint(ETRing::DockParam(0,1));Eye=A+FVector(-1520,2350,680);Look=A;}
            if(!Shot){Stream(FVector2D(Eye));Stream(FVector2D(Look));View(Eye,Look);
                if(Now-Since<2.8)return;
                if(Scene==1&&S.InfestedEdition){
                    const auto Yard=Plan.Place(Mill)+Plan.Forward*4950.+Plan.Right*1850.;Stream(Yard);
                    const auto Inside=Ground(Yard,145);const auto Forward=FVector(Plan.Forward,0);
                    FHitResult Contact;FCollisionQueryParams Trace(SCENE_QUERY_STAT(CountyBay),false,&P);
                    bool Loot=false,Bench=false;int Locals=0;
                    const auto Prefix=FString::Printf(TEXT("county/%d/"),int(Mill));
                    for(TActorIterator<AETItem> I(W.GetWorld());I;++I){Trace.AddIgnoredActor(*I);Loot|=I->Id==Prefix+TEXT("spares");Bench|=I->Id==Prefix+TEXT("bench");}
                    for(TActorIterator<AETAgent> I(W.GetWorld());I;++I){Trace.AddIgnoredActor(*I);if(I->Id.StartsWith(Prefix))++Locals;}
                    const bool Door=!W.GetWorld()->SweepSingleByChannel(Contact,Inside-Forward*1080.,Inside-Forward*260.,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(30.,65.),Trace);
                    const bool Roof=W.GetWorld()->LineTraceSingleByChannel(Contact,Inside+FVector(0,0,540),Inside,ECC_Visibility,Trace)&&Cast<UProceduralMeshComponent>(Contact.GetComponent());
                    Check(Loot&&Bench&&Locals>0,FString::Printf(TEXT("Mill contains salvage, maintenance bench and %d local defenders"),Locals));
                    Check(Door&&Roof,FString::Printf(TEXT("Mill entrance clears a survivor capsule (%d); Intaglio arch provides roof collision (%d)"),Door,Roof));
                }
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(FString(Photos[Scene])+TEXT(".png")),false,false);Shot=true;Since=Now;return;}
            const auto File=FPaths::ProjectSavedDir()/(FString(Photos[Scene])+TEXT(".png"));
            if(IFileManager::Get().FileSize(*File)<=2048&&Now-Since<18)return;
            Check(IFileManager::Get().FileSize(*File)>2048,FString(TEXT("Rendered "))+Photos[Scene]);
            Shot=false;Since=Now;if(++Scene<6)return;
            if(auto* PC=Cast<APlayerController>(P.Controller))if(auto* HUD=PC->GetHUD())HUD->bShowHUD=true;
            for(auto* Part:{P.Gun,P.LoadHand,P.LoadProp})if(Part)Part->SetHiddenInGame(false,true);
            const auto Entry=Plan.Place(Gallery);Stream(Entry);const auto Target=Plan.Pocket(0);
            const auto Inside=Entry+Plan.Forward*2230.+Plan.Right*30.;
            const auto EyeProbe=Ground(Inside,-560),WorldPocket=Ground(FVector2D(Target),Target.Z);
            Check(W.Geology->IsOpen(EyeProbe),TEXT("Walkable open space in the surveyed adit"));
            Check(W.Geology->Survey(EyeProbe,(WorldPocket-EyeProbe).GetSafeNormal()).Contains(TEXT("WATER")),TEXT("Borer survey detects a sealed aquifer underground"));
            FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(WatershedTrial),false,&P);
            BeforeWater=S.Water;FString Reward;bool Cut=false;
            for(int I=0;I<8&&S.Water==BeforeWater;++I)if(W.GetWorld()->LineTraceSingleByChannel(Hit,EyeProbe,WorldPocket+(WorldPocket-EyeProbe).GetSafeNormal()*470.,ECC_Visibility,Q)){
                Cut|=W.Geology->Blast(Hit,Reward,false,true);
            }
            Check(Cut&&S.Water==BeforeWater+3&&S.Consumed.Contains(TEXT("watershed-aquifer-0")),TEXT("Borer opens the first finite water pocket"));
            P.SetActorLocation(Ground(Plan.Place(Mill),114));P.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Check(W.Save(),TEXT("Native manual save writes the test survivor"));
            auto* Saved=Cast<UETSave>(UGameplayStatics::LoadGameFromSlot(W.SaveSlot,0));
            Check(Saved&&Saved->WatershedWatch==3&&Saved->Seed==S.Seed&&Saved->BoreCuts.Num()==S.BoreCuts.Num()&&Saved->Water==S.Water,TEXT("Watch, seed, water and bore edits survive native serialization"));
            Next(9);P.TravelSlot(W.ActiveSlot,true);return;
        }
        if(Phase==9){
            Check(W.HadSave&&Plan.Signature==SurveyId&&S.WatershedWatch==3&&S.Cores==BeforeCores&&S.Consumed.Contains(TEXT("watershed-aquifer-0")),TEXT("Travel through the loading screen restores the same world, gate state, quest progress and depleted pocket"));
            End();
        }
    }
}
