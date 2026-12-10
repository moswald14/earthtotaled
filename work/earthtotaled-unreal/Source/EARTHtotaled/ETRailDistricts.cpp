#include "ETRailDistricts.h"
#include "ETCityscape.h"
#include "ETGame.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"

FVector2D ETRailDistrict::Lot(int City,int Place,int32 RailSeed)
{
    const auto Block=FVector2D(ETNav::District(ETRing::CityStation(City)))*ETNav::DistrictSpacing;
    const auto Original=Block+FVector2D(Place?1220.:-2150.,-12800.);
    if(RailSeed>=0)return Original;
    static int32 Seed=0;static TMap<FIntPoint,FVector2D> Lots;
    if(Seed!=RailSeed){Lots.Reset();Seed=RailSeed;}
    const FIntPoint Key(City,Place);if(const auto* Found=Lots.Find(Key))return *Found;
    // Stay on the same public sidewalk. The shop, salvage, map pin and door test share its address.
    const double Direction=Place?1.:-1.;
    auto Open=[&](FVector2D At){
        const auto Entrance=At+FVector2D(0,Front(Get(City).Places[Place].Shell)+235.);
        if(ETRing::NearWatershedTrack(At,2050.,RailSeed)||ETRing::NearWatershedTrack(Entrance,750.,RailSeed))return false;
        // A platform's stair tower and street lift stand outside the track corridor.
        for(int Service:{City/ETRing::Stops,ETRing::Connection(City)}){
            if(Service==INDEX_NONE)continue;
            const int Stop=ETRing::Shuttle(Service)?int(City>=ETRing::Stops):City%ETRing::Stops;
            const auto Dock=ETRing::Dock(Service,Stop),Lobby=ETRing::LiftPoint(Service,Stop);
            if(FVector2D::DistSquared(At,Dock)<FMath::Square(3250.)||
               FVector2D::DistSquared(Entrance,Dock)<FMath::Square(2100.)||
               FVector2D::DistSquared(At,Lobby)<FMath::Square(1550.))return false;
        }
        return true;
    };
    for(int Row:{0,-1,1})for(int Parcel=0;Parcel<4;++Parcel){
        const auto At=Original+FVector2D(Direction*Parcel*6400.,Row*6400.);
        if(Open(At)){Lots.Add(Key,At);return At;}
    }
    // All regional tracks are bounded. Extend the same street if its central blocks are fully occupied.
    FVector2D Beyond=Original+FVector2D(Direction*25600.,0.);
    while(!Open(Beyond))Beyond.X+=Direction*6400.;
    Lots.Add(Key,Beyond);return Beyond;
}

void AETRegion::AddRailQuarter()
{
    using namespace ETRailDistrict;
    const FVector2D Corner(Coord.X*AETWorld::RegionSize,Coord.Y*AETWorld::RegionSize);
    const int City=ETRing::CityIn(ETNav::District(Corner+FVector2D(AETWorld::RegionSize*.5)));
    if(City==INDEX_NONE) return;
    const auto& Q=Get(City);
    auto Owns=[&](FVector2D P) {
        return FMath::FloorToInt32(P.X/AETWorld::RegionSize)==Coord.X&&FMath::FloorToInt32(P.Y/AETWorld::RegionSize)==Coord.Y;
    };
    auto Ground=[&](FVector2D XY){return FVector(XY,World->Height(XY.X,XY.Y));};
    auto Put=[&](FString Asset,const TCHAR* Material,FVector P,double Yaw=0.,FVector Scale=FVector::OneVector) {
        auto* Actor=World->Static(Asset,Material,P,Scale,FRotator(0,Yaw,0));
        Residents.Add(Actor);
        return Actor;
    };
    auto Letter=[&](AActor* Backing,FString Label,FVector P,double Yaw,int Size) {
        auto* Sign=NewObject<UTextRenderComponent>(Backing);
        Sign->SetupAttachment(Backing->GetRootComponent());Sign->RegisterComponent();
        Sign->SetWorldLocationAndRotation(P,FRotator(0,Yaw,0));
        Sign->SetHorizontalAlignment(EHTA_Center);Sign->SetVerticalAlignment(EVRTA_TextCenter);
        Sign->SetTextRenderColor(Q.Color);Sign->SetWorldSize(Size);
        Sign->SetText(FText::FromString(Label));Sign->SetCullDistance(12000);
    };
    for(int I=0;I<2;++I) {
        const auto XY=Lot(City,I,World->State->RailSeed());
        if(!Owns(XY)) continue;
        const auto& V=Q.Places[I];
        // The meshes include a 32 cm foundation slab. Bring its walkable top to the sidewalk.
        const auto Pos=Ground(XY)-FVector(0,0,14);
        const double FrontY=Front(V.Shell);
        const TCHAR* Mesh=V.Shell==EShell::Hall?TEXT("SM_Warehouse"):V.Shell==EShell::House?TEXT("SM_House"):V.Shell==EShell::Flats?TEXT("SM_Tenement"):TEXT("SM_Shop");
        auto* Shell=Put(Mesh,TEXT("Concrete"),Pos,180.);
        if(V.Shell==EShell::House) Put(TEXT("SM_Roof"),TEXT("Rust"),Pos,180.);
        auto* Fascia=Put(TEXT("SM_Block"),TEXT("DarkMetal"),Pos+FVector(0,FrontY+62,295),0,FVector(7.2,.17,.79));
        Letter(Fascia,FString(V.Name).ToUpper(),Pos+FVector(0,FrontY+75,296),90,38);
        const FString Stock=V.Stock;
        // The centre aisle stays wide enough for a walking survivor from the street to the stock.
        const double Side=V.Shell==EShell::Hall?840.:410.;
        if(Stock==TEXT("medical")) {
            for(int N:{-1,1}) Put(TEXT("SM_Bench"),TEXT("Steel"),Pos+FVector(N*Side,-70,20),90);
            Put(TEXT("SM_Shelves"),TEXT("Steel"),Pos+FVector(-Side,-310,22));
        } else if(Stock==TEXT("electronics")) {
            for(int N:{-1,1}) Put(TEXT("SM_Shelves"),TEXT("Steel"),Pos+FVector(N*Side,-180,18),90);
            Put(TEXT("SM_Relay"),TEXT("Steel"),Pos+FVector(Side,185,17),0,FVector(.34));
        } else if(Stock==TEXT("pantry")||Stock==TEXT("relief")) {
            Put(TEXT("SM_Shelves"),TEXT("Wood"),Pos+FVector(Side,-175,18),90);
            Put(TEXT("SM_Barrel"),TEXT("Greenline"),Pos+FVector(-Side,-260,18));
            Put(TEXT("SM_Bench"),TEXT("Wood"),Pos+FVector(-Side,100,16),90);
        } else {
            Put(TEXT("SM_Shelves"),TEXT("Steel"),Pos+FVector(-Side,-190,18),90);
            Put(TEXT("SM_Barrel"),TEXT("Rust"),Pos+FVector(Side,-210,20));
        }
        auto* Light=NewObject<UPointLightComponent>(Shell);
        Light->SetupAttachment(Shell->GetRootComponent());Light->RegisterComponent();
        Light->SetWorldLocation(Pos+FVector(0,-60,280));Light->SetLightColor(FLinearColor(Q.Color));
        Light->SetIntensity(2300);Light->SetAttenuationRadius(730);Light->SetCastShadows(false);Light->SetMaxDrawDistance(9000);
        const FVector Counter(Cache(City,I,World->State->RailSeed()),Pos.Z+16);
        Put(TEXT("SM_Bench"),TEXT("Wood"),Counter,180,FVector(1.1,1.24,1.35));
        if(auto* Stockpile=World->Item(CacheId(City,I),TEXT("container"),FString(TEXT("Search "))+V.Contents,Counter+FVector(0,0,72),0,V.Stock)) Residents.Add(Stockpile);
    }
    const auto Stop=ETRing::CityStation(City);
    const auto Monument=Stop+FVector2D(City==0?-1650.:1250.,-4370.);
    if(Owns(Monument)) {
        Put(FString(TEXT("SM_Quarter"))+Q.Landmark,TEXT("Steel"),Ground(Monument),City%2?7.:-5.);
    }
    // A street-level sign ties the shops to their boarding point even when the train has left.
    FVector2D Board=Stop+FVector2D(150,-365);
    if(World->State->WatershedEdition==1){
        const int Service=City/ETRing::Stops,Station=City%ETRing::Stops;
        const double A=ETRing::DockParam(Service,Station),Half=ETRing::StepSize(Service)*.5;
        const auto Tangent=(ETRing::Track(Service,A+Half,World->State->RailSeed())-ETRing::Track(Service,A-Half,World->State->RailSeed())).GetSafeNormal();
        const FVector2D Normal(-Tangent.Y,Tangent.X);
        const auto Lift=ETRing::LiftPoint(Service,Station);
        const double Side=((Lift-Stop)|Normal)>=0.?1.:-1.;
        Board=Lift+Normal*(Side*600.);
    }
    if(Owns(Board)) {
        const auto P=Ground(Board);
        auto* Stand=Put(TEXT("SM_Sign"),TEXT("Greenline"),P);
        const int Link=ETRing::Connection(City);
        FString Directions=FString(Q.Yard).ToUpper()+TEXT("\n")+Q.Places[0].Name+TEXT("  /  ")+Q.Places[1].Name;
        const auto Town=ETNav::District(Stop);
        const auto Kind=ETCityscape::Plan(Town,World->State->Seed).Venue;
        if(Kind!=ETCityscape::EVenue::None){
            const auto Walk=ETCityscape::Address(Town,World->State->RailSeed())-Board;
            Directions+=FString::Printf(TEXT("\n%s  /  %.0f m %s"),ETCityscape::Name(Town,Kind),Walk.Size()/100.,
                                        Walk.X<0?TEXT("SW"):TEXT("SE"));
        }
        if(Link!=INDEX_NONE) Directions+=FString::Printf(TEXT("\n%s  /  68 m %s"),ETRing::ServiceName(Link),City<8?TEXT("east"):TEXT("west"));
        Letter(Stand,Directions,P+FVector(0,-20,330),-90,26);
        Letter(Stand,Directions,P+FVector(0,20,330),90,26);
    }
    if(City==0) return; // The original shelter streets have their own placed landmarks.
    const auto& Style=Street(City);
    const FVector2D Town=FVector2D(ETNav::District(Stop))*ETNav::DistrictSpacing;
    const auto Plan=ETCityscape::Plan(ETNav::District(Stop),World->State->Seed);
    TArray<FTransform> StreetFixtures;
    for(int Row=-3;Row<=3;++Row) for(int Col=-3;Col<=3;++Col) {
        if((3*Row+Col+City)%Style.Spacing!=0||(Col==0&&Row==-2)) continue;
        if(FMath::Abs(Row-Plan.Core.Y)+FMath::Abs(Col-Plan.Core.X)>3) continue;
        const FVector2D Yard=Town+FVector2D(Col*6400.,Row*6400.+1630.);
        if(!Owns(Yard)||ETRing::NearWatershedTrack(Yard,2000.,World->State->RailSeed())) continue;
        const double Turn=City==8||City==9?25.:((Col%2)?180.:0.);
        StreetFixtures.Emplace(FRotator(0,Turn,0),Ground(Yard),FVector(Style.Scale));
    }
    if(!StreetFixtures.IsEmpty()) {
        auto* H=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        H->SetupAttachment(Terrain);
        const FString Asset=FString(TEXT("/Game/EARTHtotaled/Art/SM_"))+Style.Fixture;
        H->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Asset));World->DressMesh(H,Style.Material);
        H->SetCollisionProfileName(TEXT("BlockAll"));H->RegisterComponent();
        H->AddInstances(StreetFixtures,false,true,false);Instances.Add(H);
    }
}
