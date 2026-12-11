#include "ETCityscape.h"
#include "ETTownPlacement.h"
#include "ETGame.h"
#include "ETConquest.h"
#include "ETRailDistricts.h"
#include "ETRing.h"
#include "ETWake.h"
#include "Components/TextRenderComponent.h"

namespace ETCityscape
{
    using F=EForm;
    using V=EVenue;

    FPlan Plan(FIntPoint Cell,int32 Seed)
    {
        // The core is a neighbourhood of blocks. Outskirts give way to a different street scale.
        static const FPlan Towns[]={
            {F::Lowland,{0,0},0,V::None}, {F::Port,{-1,1},3,V::None},
            {F::Lowland,{1,1},0,V::Market}, {F::Mill,{2,0},2,V::Bowl},
            {F::Spires,{1,1},4,V::None}, {F::Mill,{-2,0},2,V::Atom},
            {F::Timber,{0,1},0,V::None}, {F::Port,{-2,2},2,V::None},
            {F::Lowland,{1,-1},0,V::None}, {F::Spires,{-2,1},2,V::None},
            {F::Mill,{1,-1},1,V::None}, {F::OldTown,{-1,1},2,V::Records},
            {F::Lowland,{-2,0},0,V::None}, {F::Timber,{1,-2},0,V::None},
            {F::Spires,{1,-1},3,V::None}, {F::OldTown,{1,2},1,V::Market},
            {F::Lowland,{0,1},0,V::None}, {F::Civic,{1,0},2,V::Records},
            {F::Civic,{-1,2},3,V::Capitol}
        };
        static_assert(UE_ARRAY_COUNT(Towns)==ETConquest::Sites);
        const int Site=ETConquest::Site(Cell);
        if(Site!=INDEX_NONE) return Towns[Site];
        const uint32 H=ETMath::Mix(uint32(Seed)^GetTypeHash(Cell)^0x31ab6d55u);
        const F Forms[]={F::Lowland,F::Timber,F::OldTown,F::Port,F::Mill,F::Spires,F::Civic};
        const F Form=Forms[H%UE_ARRAY_COUNT(Forms)];
        const V Venues[]={V::Market,V::Records,V::Bowl,V::Atom};
        return {Form,{int((H>>5)%5)-2,int((H>>9)%5)-2},Form==F::Lowland||Form==F::Timber?0:1+int((H>>15)%3),
                (H>>18)%9==0?Venues[(H>>24)%4]:V::None};
    }

    const FVenue& Venue(EVenue Kind)
    {
        static const FVenue Venues[]={
            {TEXT(""),TEXT(""),TEXT(""),TEXT(""),0},
            {TEXT("Amber Nuclear Station"),TEXT("SM_CityAtomWorks"),TEXT("tools"),TEXT("maintenance crew's tool chest"),1440},
            {TEXT("Cinder Bowl"),TEXT("SM_CityBowl"),TEXT("medical"),TEXT("pitch medic's field kit"),920},
            {TEXT("The Capitol"),TEXT("SM_CityCapitol"),TEXT("relief"),TEXT("evacuation office supplies"),1110},
            {TEXT("Municipal Hall of Records"),TEXT("SM_CityRecordsHall"),TEXT("electronics"),TEXT("archivist's radio spares"),1110},
            {TEXT("Covered Growers' Exchange"),TEXT("SM_CityMarketHall"),TEXT("pantry"),TEXT("growers' provisions"),490}
        };
        return Venues[int(Kind)];
    }

    const TCHAR* Name(FIntPoint Cell,EVenue Kind)
    {
        const int Site=ETConquest::Site(Cell);
        if(Kind==V::Atom&&Site!=5) return TEXT("District Generating Station");
        if(Kind==V::Bowl&&Site!=3) return TEXT("County Stadium");
        if(Kind==V::Records&&Site==11) return TEXT("Lastbell Town Hall");
        if(Kind==V::Market&&Site==15) return TEXT("Saltmarket Arcade");
        return Venue(Kind).Title;
    }

    double TrackClearance(FVector2D XY,int32 RailSeed)
    {
        double Best=TNumericLimits<double>::Max();
        auto Measure=[&](FVector2D A,FVector2D B){
            const auto D=B-A;
            const double T=FMath::Clamp(FVector2D::DotProduct(XY-A,D)/D.SizeSquared(),0.,1.);
            Best=FMath::Min(Best,FVector2D::DistSquared(XY,A+T*D));
        };
        for(int L=0;L<ETRing::Services;++L) {
            if(ETRing::Shuttle(L)){Measure(ETRing::Dock(L,0),ETRing::Dock(L,1));continue;}
            const auto From=XY-ETRing::Center-(L==ETRing::East?ETRing::EastOffset():FVector2D::ZeroVector);
            if(FMath::Abs(From.Size()-ETRing::Radius)>ETRing::MaxDeviation+7000.) continue;
            const double Step=ETRing::StepSize(L);
            const int Nearest=FMath::RoundToInt(FMath::Atan2(From.Y,From.X)/Step);
            auto A=ETRing::Track(L,(Nearest-6)*Step,RailSeed);
            for(int I=Nearest-5;I<=Nearest+6;++I){
                const auto B=ETRing::Track(L,I*Step,RailSeed);
                Measure(A,B);A=B;
            }
        }
        return FMath::Sqrt(Best);
    }

    FVector2D Address(FIntPoint Cell,int32 RailSeed)
    {
        static TMap<FIntPoint,FVector2D> Addresses;
        static int32 LastSeed=0;
        if(LastSeed!=RailSeed||Addresses.Num()>256){Addresses.Reset();LastSeed=RailSeed;}
        if(const auto* Found=Addresses.Find(Cell)) return *Found;
        const FVector2D Center=ETNav::TownOrigin(Cell);
        // All parcels front the last public cross street, away from the quarter, refuge and highway.
        const double Lots[]={-7500.,11200.,-12800.,15700.};
        FVector2D Best;double Farthest=-1.;
        for(double X:Lots){
            const auto At=Center+FVector2D(X,-24000.);
            const double Gap=TrackClearance(At,RailSeed);
            if(Gap>Farthest){Best=At;Farthest=Gap;}
            if(Gap>=6400.) break;
        }
        Addresses.Add(Cell,Best);
        return Best;
    }

    FString CacheId(FIntPoint Cell){return FString::Printf(TEXT("civic/%d,%d/stock"),Cell.X,Cell.Y);}

    bool OnCivicGround(FVector2D XY,int32 Seed,int32 RailSeed,double Margin)
    {
        const auto Cell=ETNav::District(XY);
        if(ETNav::TownSize(Cell)<3)return false;
        const auto Local=XY-ETNav::TownOrigin(Cell);
        if(FMath::Abs(Local.Y+24000.)>2600.+Margin||Local.X< -17400.-Margin||Local.X>20300.+Margin) return false;
        const auto Kind=Plan(Cell,Seed).Venue;
        if(Kind==V::None) return false;
        const FVector2D Extent=Kind==V::Bowl?FVector2D(4500,2550):Kind==V::Atom?FVector2D(4450,2300):
            Kind==V::Market?FVector2D(2550,1700):FVector2D(3550,2150);
        const auto Delta=(XY-Address(Cell,RailSeed)).GetAbs();
        return Delta.X<=Extent.X+Margin&&Delta.Y<=Extent.Y+Margin;
    }

    FString PinLabel(FVector2D XY,int Index,int32 Seed,int32 RailSeed)
    {
        const auto Cell=ETNav::District(XY);
        const auto Kind=Plan(Cell,Seed).Venue;
        if(Kind!=V::None&&XY.Equals(Address(Cell,RailSeed),1.)) return Name(Cell,Kind);
        return ETRailDistrict::PinLabel(XY,Index,RailSeed);
    }

    bool BuildLot(AETRegion& R,const FPlan& City,FIntPoint Block,int Side,FVector B,bool LegacyTall,uint32 Roll)
    {
        auto& W=*R.World;
        auto Put=[&](const TCHAR* Model,const TCHAR* Surface,FVector Offset=FVector::ZeroVector,FVector Scale=FVector::OneVector){
            R.Residents.Add(W.Static(Model,Surface,B+Offset,Scale));
        };
        const bool KeepRefuge=Block==FIntPoint::ZeroValue;
        const int Distance=FMath::Abs(Block.X-City.Core.X)+FMath::Abs(Block.Y-City.Core.Y);
        const bool Core=City.Radius>0&&Distance<=City.Radius;
        const bool Crowded=Core&&(Distance<=1||Roll%100<51);
        const bool Tower=Crowded&&!KeepRefuge&&TrackClearance(FVector2D(B),W.State->RailSeed())>=2500.
                       &&!ETWake::Reserved(W.State->Wake,FVector2D(B),1550);
        const bool Tall=LegacyTall||Tower;
        const bool Rural=City.Form==F::Lowland||City.Form==F::Timber;
        const bool Yard=Rural&&!Tall&&!KeepRefuge&&Roll%100<76;
        const bool Loft=!Tall&&!KeepRefuge&&(City.Form==F::Mill||City.Form==F::Port||City.Form==F::OldTown)&&Roll%100<72;
        if(Yard){
            if(Roll%5>1) Put(City.Form==F::Timber?TEXT("SM_CityTimberShed"):TEXT("SM_CityGrowersShed"),TEXT("Wood"));
            else {
                Put(TEXT("SM_Barrel"),TEXT("Rust"),FVector(-420,340,0));
                Put(TEXT("SM_Bench"),TEXT("Wood"),FVector(430,415,0));
            }
        }else if(Loft){
            Put(TEXT("SM_CityDockLoft"),TEXT("Brick"));
        }else{
            Put(Tall?TEXT("SM_Tenement"):TEXT("SM_House"),TEXT("Concrete"));
            Put(TEXT("SM_Interior"),TEXT("Wood"));
            if(!Tall) Put(TEXT("SM_Roof"),TEXT("Rust"));
        }
        if(Tower){
            const int Site=ETConquest::Site(ETNav::District(FVector2D(B)));
            const bool Observatory=Site==14,ListeningPost=Site==9;
            const bool Signature=Distance==0&&Side==1;
            const bool Industry=City.Form==F::Port||City.Form==F::Mill;
            const uint32 Facade=(Roll>>8)%100;
            const double CenterWeight=1.-double(Distance)/(City.Radius+1);
            double Height=.63+CenterWeight*.34+double((Roll>>15)%23)*.01;
            const TCHAR* Mesh=TEXT("SM_CityRibbonTower");double Width=1.;
            if(Signature&&City.Form==F::Spires&&!Observatory&&!ListeningPost){Mesh=TEXT("SM_CityBroadcastTower");Width=1.45;Height=1.14;}
            else if(Signature&&(Observatory||ListeningPost)){Mesh=TEXT("SM_CityExchangeTower");Width=1.4;}
            else if(Industry&&Facade<55){Mesh=TEXT("SM_CityMillTower");Width=1.55;Height*=.83;}
            else if(!Industry&&Facade<30){Mesh=TEXT("SM_CityRoundTower");Width=1.02;}
            else if(Facade>=74){Mesh=TEXT("SM_CityExchangeTower");Width=1.36;Height*=.86;}
            Put(TEXT("SM_CityPodium"),TEXT("Brick"));
            Put(Mesh,TEXT("Concrete"),FVector(0,0,1180),FVector(Width,Width,Height));
            if(Signature&&(Observatory||ListeningPost))
                Put(Observatory?TEXT("SM_QuarterOrrery"):TEXT("SM_QuarterDish"),TEXT("Steel"),
                    FVector(0,0,1180+4210*Height),FVector(Observatory?1.35:1.25));
        }
        // A street wall faces the following cross street. The older rear fire escapes stay open.
        const FVector Front(1600,3150,0);
        if(Core&&!KeepRefuge&&Side==-1&&!ETWake::Reserved(W.State->Wake,FVector2D(B+FVector(1600,900,0)),3100))
            Put(TEXT("SM_CityCourt"),TEXT("Asphalt"),FVector(1600,0,0));
        if(Core&&!KeepRefuge&&Side==-1&&(Distance<=1||Roll%3==0)
           &&!ETWake::Reserved(W.State->Wake,FVector2D(B+Front),2250)){
            const bool Industry=City.Form==F::Port||City.Form==F::Mill;
            const int32 RailSeed=W.State->RailSeed();
            // The row is offset a full block from its parent lot. Check each facade before placing its stock.
            for(int I:{-1,0,1}){
                const auto Center=FVector2D(B+Front+FVector(I*1450,0,0));
                if(ETRing::NearWatershedTrack(Center,1600.,RailSeed))return Tall;
            }
            if(Industry){
                for(int I:{-1,0,1}) Put(TEXT("SM_CityDockLoft"),TEXT("Brick"),Front+FVector(I*1450,0,0));
            }else Put(TEXT("SM_CityArcade"),TEXT("Brick"),Front);
            const auto Cell=ETNav::District(FVector2D(B));
            const FString Id=FString::Printf(TEXT("citywork/%d,%d/row/%d,%d"),Cell.X,Cell.Y,Block.X,Block.Y);
            const FVector Stock=B+Front+FVector(320,Industry?-260.:210.,8);
            if(auto* Case=W.Item(Id,TEXT("container"),Industry?TEXT("Search freight consignment"):TEXT("Search shopkeeper's parcel"),
                                  Stock,0,Industry?TEXT("tools"):TEXT("pantry"))) R.Residents.Add(Case);
        }
        return Tall;
    }

    void BuildVenue(AETRegion& R)
    {
        auto& W=*R.World;
        const auto Corner=FVector2D(R.Coord)*AETWorld::RegionSize;
        const auto Cell=ETNav::District(Corner+FVector2D(AETWorld::RegionSize*.5));
        if(ETNav::TownSize(Cell)<3)return;
        const auto Kind=Plan(Cell,W.State->Seed).Venue;
        if(Kind==V::None) return;
        const auto XY=Address(Cell,W.State->RailSeed());
        if(FMath::FloorToInt(XY.X/AETWorld::RegionSize)!=R.Coord.X||FMath::FloorToInt(XY.Y/AETWorld::RegionSize)!=R.Coord.Y) return;
        const auto& Place=Venue(Kind);
        const FVector At(XY,W.Height(XY.X,XY.Y));
        auto* Shell=W.Static(Place.Mesh,TEXT("Concrete"),At);
        R.Residents.Add(Shell);
        // The public cache is reachable from the cross street through an open gate or portico.
        const FVector Counter=At+FVector(0,Place.CacheY,6);
        R.Residents.Add(W.Static(TEXT("SM_Bench"),TEXT("Wood"),Counter,FVector(1.1,1.1,1.12),FRotator(0,180,0)));
        if(auto* Stock=W.Item(CacheId(Cell),TEXT("container"),FString(TEXT("Search "))+Place.Contents,Counter+FVector(0,0,60),0,Place.Stock))
            R.Residents.Add(Stock);
        const FVector SignPos=At+FVector(-440,2370,0);
        auto* Board=W.Static(TEXT("SM_Sign"),TEXT("KitTeal"),SignPos,FVector(1.65,1,1.12));
        R.Residents.Add(Board);
        auto Letter=[&](AActor* Backing,FVector Position,float Size){
            auto* Label=NewObject<UTextRenderComponent>(Backing);
            Label->SetupAttachment(Backing->GetRootComponent());Label->RegisterComponent();
            Label->SetWorldLocationAndRotation(Position,FRotator(0,90,0));
            Label->SetHorizontalAlignment(EHTA_Center);Label->SetVerticalAlignment(EVRTA_TextCenter);
            Label->SetTextRenderColor(FColor(248,226,164));Label->SetWorldSize(Size);
            Label->SetText(FText::FromString(FString(Name(Cell,Kind)).ToUpper()));Label->SetCullDistance(18000);
        };
        Letter(Board,SignPos+FVector(0,20,366),28);
        if(Kind==V::Bowl) Letter(Shell,At+FVector(0,2301,460),74);
        if(Kind==V::Capitol||Kind==V::Records) Letter(Shell,At+FVector(0,1758,1050),52);
    }
}
