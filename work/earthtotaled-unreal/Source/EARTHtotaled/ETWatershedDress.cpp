#include "ETGame.h"
#include "ETWatershedRoad.h"
#include "ETRouteSurface.h"
#include "ETWatershedSettlement.h"
#include "ETWake.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace ETWatershed
{
    void Dress(AETRegion& R)
    {
        auto& W=*R.World;const auto& Plan=W.Watershed;if(!Plan.Active())return;
        const FVector Origin=R.GetActorLocation();const FVector2D O(Origin);
        const FBox2D Tile(O,O+FVector2D(W.RegionSize));const auto L=Plan.Local(O+FVector2D(W.RegionSize*.5));
        if(L.X< -50000.||L.X>219000.||FMath::Abs(L.Y)>74000.)return;
        auto Owns=[&](FVector2D P){return P.X>=O.X&&P.Y>=O.Y&&P.X<O.X+W.RegionSize&&P.Y<O.Y+W.RegionSize;};
        TMap<FString,UHierarchicalInstancedStaticMeshComponent*> Batches;
        auto Instance=[&](const TCHAR* Asset,const TCHAR* Mat,FVector P,FVector Scale,FRotator Rot,bool Solid) {
            if(!Owns(FVector2D(P)))return;
            const FString Key=FString(Asset)+Mat+(Solid?TEXT("+"):TEXT("-"));
            auto*& H=Batches.FindOrAdd(Key);
            if(!H){
                H=NewObject<UHierarchicalInstancedStaticMeshComponent>(&R);H->SetupAttachment(R.GetRootComponent());
                H->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/EARTHtotaled/Art/"))+Asset)));
                W.DressMesh(H,Mat);H->SetCollisionProfileName(Solid?TEXT("BlockAll"):TEXT("NoCollision"));H->SetGenerateOverlapEvents(false);
                H->SetCastShadow(Solid&&FString(Asset)!=TEXT("SM_Block"));H->SetCullDistances(29000,W.State->ViewDistance*100);
                H->RegisterComponent();R.Instances.Add(H);
            }
            H->AddInstance(FTransform(Rot,P-Origin,Scale));
        };
        auto At=[&](FVector2D P,double Up=0.){return FVector(P,W.Height(P.X,P.Y)+Up);};
        auto Span=[&](FVector A,FVector B,double Width,double Thick,const TCHAR* Material,bool Solid){
            const FVector D=B-A;
            Instance(TEXT("SM_Block"),Material,(A+B)*.5-FVector(0,0,Thick*.5),{(D.Size()+4.)/100.,Width/100.,Thick/100.},D.Rotation(),Solid);
        };
        auto RoadPoint=[&](double S){
            auto P=Plan.Road(S); const double Base=W.Height(P.X,P.Y);
            return FVector(P,DeckHeight(Plan,P,Base)+16.);
        };
        const auto Dir=Plan.Forward,Side=Plan.Right;
        const double Yaw=FVector(Dir,0).Rotation().Yaw;
        auto Street=[&](FVector2D A,FVector2D B,double Width){
            const int Parts=FMath::Max(1,FMath::CeilToInt((B-A).Size()/550.));
            for(int I=0;I<Parts;++I){
                const auto P=FMath::Lerp(A,B,double(I)/Parts),Q=FMath::Lerp(A,B,double(I+1)/Parts);
                if(Owns((P+Q)*.5))Span(At(P,14),At(Q,14),Width,25,TEXT("Asphalt"),true);
            }
        };
        Street(FVector2D(2600,-10800),Plan.Road(0),630.);
        Street(Plan.Road(173400),FVector2D(143200,-161700),680.);
        for(int I=0;I<289;++I){
            const double S=I*600.;const auto P=Plan.Road(S),Q=Plan.Road(S+600.);
            if(!Tile.ExpandBy(1600.).IsInsideOrOn((P+Q)*.5))continue;
            const auto A=RoadPoint(S),B=RoadPoint(S+600.);
            const bool Crossing=S>=90000.&&S<105000.;
            if(!Crossing)Span(A,B,690,32.,TEXT("Asphalt"),true);
            if(Crossing){
                const auto Edge=FVector(FVector2D(B-A).GetSafeNormal().GetRotated(90.)*338.,0);
                for(int Sign:{-1,1})Span(A+Sign*Edge+FVector(0,0,64),B+Sign*Edge+FVector(0,0,64),22,68,TEXT("Concrete"),true);
                if(I%2==0){
                    const double Z=At(P).Z-160.,H=FMath::Max(20.,A.Z-Z-70.);
                    Instance(TEXT("SM_Block"),TEXT("Concrete"),FVector(P,Z+H*.5),FVector(2.8,6.,H/100.),FRotator(0,Yaw,0),true);
                }
            }
        }
        ETRouteSurface::Draw(R);
        // Short blocks share a central empty bell court. Doors and salvage face the streets.
        for(EPlace Village:{Mill,Ferry}){
            const auto Town=Plan.Place(Village);if(Tile.ComputeSquaredDistanceToPoint(Town)>6500.*6500.)continue;
            for(double Row:{-1650.,1650.})Street(Town+Side*Row-Dir*4580.,Town+Side*Row+Dir*4580.,510.);
            for(double Cross:{-3150.,3150.})Street(Town+Dir*Cross-Side*3100.,Town+Dir*Cross+Side*3100.,480.);
            const int SideOfRoad=Village==Mill?1:-1;
            Street(Town-Side*SideOfRoad*1650.,Plan.Road(Village==Mill?41500.:125000.),500.);
            const int32 RailSeed=W.State->RailSeed();
            const auto KeyLot=VillageLandmark(Plan,Village,RailSeed);
            for(int I=-2;I<=2;++I)for(int J:{-1,1}){
                const FIntPoint Lot(I,J);
                const auto P=VillageParcel(Plan,Village,Lot);
                if(!Owns(P)||!VillageParcelOpen(Plan,Village,Lot,RailSeed))continue;
                const bool Landmark=Lot==KeyLot;
                const TCHAR* Asset=Landmark?(Village==Mill?TEXT("SM_CityMillTower"):TEXT("SM_CityDockLoft")):
                    (I==-2||I==0)?TEXT("SM_CityTimberShed"):TEXT("SM_House");
                const double Facing=Yaw+(J==1?-90.:90.);
                const FVector Scale=Landmark&&Village==Mill?FVector(.86,.86,.37):FVector(.86);
                R.Residents.Add(W.Static(Asset,Village==Mill?TEXT("Wood"):TEXT("Brick"),At(P),Scale,FRotator(0,Facing,0)));
                const auto Door=P-Side*(J*560.);
                if(auto* Loot=W.Item(FString::Printf(TEXT("watershed-%d-%d-%d"),int(Village),I,J),TEXT("loot"),TEXT("Search county stores"),At(Door,54)))R.Residents.Add(Loot);
            }
            for(int End:{1,-1}){
                const auto Mark=Town+Dir*(End*3650.)+Side*360.;
                if(ETRing::NearWatershedTrack(Mark,2000.,RailSeed))continue;
                Instance(Village==Mill?TEXT("SM_QuarterSawWheel"):TEXT("SM_QuarterQuayCrane"),TEXT("Rust"),At(Mark),FVector(.83),FRotator(0,Yaw,0),true);
                break;
            }
        }
        // The dam runs across the old stream, with stepped buttresses and recessed spill gates.
        const auto Basin=Plan.Section(97500.);
        for(int I=-7;I<=7;++I){
            const auto P=Plan.XY(97500.,Basin.Center+I*610.);
            if(!Owns(P))continue;
            const double Bottom=At(P).Z-120.,Top=Basin.RoadZ-125.,H=Top-Bottom;if(H<160.)continue;
            const bool Spill=FMath::Abs(I)<=4;
            if(Spill){
                const auto Gate=P-Dir*220.;
                Instance(TEXT("SM_Block"),TEXT("Steel"),FVector(Gate,Bottom+H*.49),{1.05,5.7,H*.98/100.},FRotator(0,Yaw,0),true);
                for(double Lift:{.25,.53,.81})Instance(TEXT("SM_Block"),TEXT("Rust"),FVector(Gate+Dir*60.,Bottom+H*Lift),{.42,5.68,.36},FRotator(0,Yaw,0),false);
                const auto Buttress=P+Side*285.;
                Instance(TEXT("SM_Block"),TEXT("Concrete"),FVector(Buttress,Bottom+H*.5),{7.4,.87,H/100.},FRotator(0,Yaw,0),true);
                Span(FVector(Buttress+Dir*305.,Top-23.),FVector(Buttress+Dir*780.,Bottom+23.),93.,75.,TEXT("Concrete"),true);
            }else{
                Instance(TEXT("SM_Block"),TEXT("Concrete"),FVector(P,Bottom+H*.5),{7.4,6.14,H/100.},FRotator(0,Yaw,0),true);
            }
        }
        const auto Cave=Plan.Place(Gallery);
        if(Owns(Cave)){
            Instance(TEXT("SM_DryCulvert"),TEXT("Concrete"),At(Cave,18),FVector(3.4),FRotator(0,Yaw,0),false);
            const auto Marker=Cave+Side*405.;
            if(auto* Sign=W.Item(TEXT("watershed-survey-plate"),TEXT("watershed-plate"),TEXT("Read the old aquifer survey"),At(Marker,95.)))R.Residents.Add(Sign);
        }
        // A finite exposed geothermal pool runs along the bottom of the deep fault chamber.
        const auto Vent=Plan.XY(70700.,3700.*FMath::Sin(70700./15800.+Plan.Exposure));
        if(Owns(Vent)){
            auto* Magma=NewObject<UProceduralMeshComponent>(&R);Magma->SetupAttachment(R.GetRootComponent());Magma->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Magma->RegisterComponent();R.AddInstanceComponent(Magma);
            TArray<FVector> V,N;TArray<int32> Tri;TArray<FVector2D> UV;
            for(int I=0;I<=10;++I){
                const double T=I/10.,Width=65.+225.*FMath::Sin(T*PI);
                for(int Sign:{-1,1}){
                    const auto P=Vent+Dir*(100.+T*1630.)+Side*(Sign*Width+55.*FMath::Sin(T*8.));
                    V.Add(FVector(P,W.SurfaceHeight(P.X,P.Y)-9500.-T*492.)-Origin);N.Add(FVector::UpVector);UV.Add({T*8.,double(Sign+1)*.5});
                }
                if(I){const int A=2*I-2;Tri.Append({A,A+1,A+2,A+1,A+3,A+2,A+2,A+1,A,A+2,A+3,A+1});}
            }
            Magma->CreateMeshSection_LinearColor(0,V,Tri,N,UV,{}, {},false);Magma->SetMaterial(0,W.Material(TEXT("AmberCap")));Magma->SetCullDistance(14500.);
        }
        // Quays at two different historical water lines, with beached packet boats below them.
        for(int I=0;I<18;++I){
            const double S=(I<6?65000.:135000.)+(I%6)*3400.+(I/12)*4700.;
            const auto V=Plan.Section(S);const int Sign=I%2?1:-1;
            const auto Dock=Plan.XY(S,V.Center+Sign*V.Width*.89);
            if(Owns(Dock))Instance(TEXT("SM_StrandedDock"),TEXT("Wood"),At(Dock,28),FVector(2.2),FRotator(0,Yaw+Sign*48.,0),false);
            const auto P=Plan.XY(S+590.,V.Center+Sign*V.Width*.61);
            if(!Owns(P)||I%3==1)continue;
            const auto Base=At(P,5);const double Len=I>=6?930.:490.,Beam=Len*.23;
            const FRotator Turn(0,Yaw+Sign*(21.+I*3),Sign*8.);
            auto Boat=[&](double X,double Y,double Z){return Base+Turn.RotateVector(FVector(X,Y,Z));};
            auto* Hull=NewObject<UProceduralMeshComponent>(&R);Hull->SetupAttachment(R.GetRootComponent());Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Hull->RegisterComponent();Hull->SetRelativeLocation(FVector::ZeroVector);
            TArray<FVector> Verts,Normals;TArray<int32> Ind;TArray<FVector2D> UV;
            for(int J=0;J<6;++J){
                auto Rim=[&](int K,int SideSign,bool Upper){
                    const double T=K/6.,Wdt=Beam*(.08+.92*FMath::Sin(T*PI));
                    return Boat((T-.5)*Len,SideSign*Wdt*(Upper?1.:.36),Upper?105.+FMath::Square(2*T-1)*38.:4.)-Origin;};
                for(int H:{-1,1}){
                    int N=Verts.Num();Verts.Append({Rim(J,H,false),Rim(J+1,H,false),Rim(J+1,H,true),Rim(J,H,true)});
                    Ind.Append({N,N+1,N+2,N,N+2,N+3,N+2,N+1,N,N+3,N+2,N});
                    const FVector Normal=FVector::CrossProduct(Verts[N+1]-Verts[N],Verts[N+3]-Verts[N]).GetSafeNormal();
                    for(int K=0;K<4;++K)Normals.Add(Normal);UV.Append({{0,0},{1,0},{1,1},{0,1}});
                }
            }
            Hull->CreateMeshSection_LinearColor(0,Verts,Ind,Normals,UV,{}, {},false);
            Hull->SetMaterial(0,W.Material(TEXT("Rust")));Hull->SetCullDistance(28000);R.AddInstanceComponent(Hull);
            Instance(TEXT("SM_Block"),TEXT("Wood"),Boat(-Len*.08,0,78),FVector(Len*.005,Beam*.013,.12),Turn,false);
            Instance(TEXT("SM_Block"),TEXT("Plaster"),Boat(-Len*.16,0,144),FVector(Len*.0024,Beam*.009,1.26),Turn,false);
        }
    }
}
