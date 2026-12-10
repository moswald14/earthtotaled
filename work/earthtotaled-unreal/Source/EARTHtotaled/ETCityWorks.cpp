#include "ETCityWorks.h"
#include "ETGame.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

namespace ETCityWorks {
    const FJob& Job(EETCityWork Role)
    {
        static const FJob Jobs[]={
            {TEXT("Unassigned"),TEXT("Choose what this city makes."),0,0,0},
            {TEXT("Farm"),TEXT("3 field rations every 10 min. Stores 18."),3,18,600},
            {TEXT("Water"),TEXT("2 sealed bottles every 10 min. Stores 12."),2,12,600},
            {TEXT("Candybar"),TEXT("12 candybar wrappers every 10 min. Stores 72."),12,72,600},
            {TEXT("Attack"),TEXT("1 extra soldier every 30 min. Joins the local reserve."),1,0,1800}
        };
        return Jobs[FMath::Clamp(int(Role),0,int(EETCityWork::Attack))];
    }
    const FETCityWorkshop& At(const UETSave& S,int Id)
    {
        static const FETCityWorkshop Empty;
        const auto* Found=S.Conquest.Workshops.Find(Id);
        return Found?*Found:Empty;
    }
    bool Assign(UETSave& S,int Id,EETCityWork Role)
    {
        if(!ETConquest::Held(S,Id)||Role<=EETCityWork::Unassigned||Role>EETCityWork::Attack||At(S,Id).Role==Role)return false;
        auto& Works=S.Conquest.Workshops.FindOrAdd(Id);
        Works.Role=Role;Works.Seconds=0;
        return true;
    }
    int Produce(FETCityWorkshop& Works,double Seconds)
    {
        const auto& Recipe=Job(Works.Role);
        if(Recipe.Period<=0)return 0;
        Works.Seconds+=Seconds;
        const int Batches=FMath::FloorToInt(Works.Seconds/Recipe.Period);
        if(!Batches)return 0;
        Works.Seconds-=double(Batches)*Recipe.Period;
        if(Works.Role==EETCityWork::Attack)return Batches;
        int& Bin=Works.Role==EETCityWork::Farm?Works.Rations:Works.Role==EETCityWork::Water?Works.Bottles:Works.Wrappers;
        Bin+=FMath::Min(Batches,(Recipe.Limit-Bin+Recipe.Batch-1)/Recipe.Batch)*Recipe.Batch;
        Bin=FMath::Min(Bin,Recipe.Limit);
        return 0;
    }
    bool Collect(UETSave& S,int Id,int PlayerCity)
    {
        auto* Works=S.Conquest.Workshops.Find(Id);
        if(!Works||Id!=PlayerCity||!ETConquest::Held(S,Id))return false;
        auto Take=[](int& Stock,int& To,int Cap){
            const int Amount=FMath::Min(Stock,Cap-To);Stock-=Amount;To+=Amount;return Amount;
        };
        int Count=0;
        if(Works->Rations)Count+=Take(Works->Rations,S.Inventory.FindOrAdd(TEXT("food")),100000000);
        Count+=Take(Works->Bottles,S.Water,MAX_int32);
        Count+=Take(Works->Wrappers,S.Gold,MAX_int32);
        return Count>0;
    }
    bool Valid(const UETSave& S)
    {
        if(S.Conquest.Workshops.Num()>ETConquest::Sites)return false;
        for(const auto& Entry:S.Conquest.Workshops){
            const auto& W=Entry.Value;
            if(!ETConquest::Held(S,Entry.Key)||W.Role<=EETCityWork::Unassigned||W.Role>EETCityWork::Attack||
                !FMath::IsFinite(W.Seconds)||W.Seconds<0||W.Seconds>=Job(W.Role).Period||
                W.Rations<0||W.Rations>Job(EETCityWork::Farm).Limit||W.Bottles<0||W.Bottles>Job(EETCityWork::Water).Limit||
                W.Wrappers<0||W.Wrappers>Job(EETCityWork::Candybar).Limit)return false;
        }
        return true;
    }
    void DressBoard(AETWorld& W,AETItem& Board,int Site)
    {
        static const FName Display(TEXT("CityWorkDisplay"));
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Board);
        for(auto* Part:Parts)if(Part->ComponentHasTag(Display))Part->DestroyComponent();
        const auto Role=At(*W.State,Site).Role;
        if(Role==EETCityWork::Unassigned)return;
        Board.Label=FString::Printf(TEXT("%s depot / read settlement board"),Job(Role).Name);
        auto Place=[&](const TCHAR* Name,FVector2D Offset,float Lift,float Scale,float Yaw){
            const FString Path=FString(TEXT("/Game/EARTHtotaled/Art/SM_"))+Name+TEXT(".SM_")+Name;
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);if(!Mesh)return;
            auto* Part=NewObject<UStaticMeshComponent>(&Board);
            Board.AddInstanceComponent(Part);Part->SetupAttachment(Board.Mesh);Part->ComponentTags.Add(Display);
            Part->SetStaticMesh(Mesh);W.DressMesh(Part,TEXT("Canvas"));Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);Part->SetCullDistance(12500);Part->RegisterComponent();
            const FVector2D XY=FVector2D(Board.GetActorLocation())+Offset;
            Part->SetWorldLocationAndRotation(FVector(XY,W.SurfaceHeight(XY.X,XY.Y)+Lift),FRotator(0,Yaw,0));
            Part->SetWorldScale3D(FVector(Scale));
        };
        const FVector2D Pad(170,95);
        switch(Role){
        case EETCityWork::Farm:
            Place(TEXT("FieldBed"),Pad,0,.75,0);Place(TEXT("Cinderbean"),Pad,7,.85,12);break;
        case EETCityWork::Water:
            Place(TEXT("FieldTank"),Pad,0,.82,12);Place(TEXT("FieldPump"),Pad+FVector2D(-90,43),0,.72,0);break;
        case EETCityWork::Candybar:
            Place(TEXT("PantryCase"),Pad,0,1.6,-8);Place(TEXT("Wrappers"),Pad,56,1.4,17);break;
        case EETCityWork::Attack:
            Place(TEXT("WeaponCase"),Pad,0,1.15,-8);Place(TEXT("Weapon3"),Pad,42,.85,-8);break;
        default:break;
        }
    }
    void RefreshBoard(AETWorld& W,int Site)
    {
        for(TActorIterator<AETItem> It(W.GetWorld());It;++It)if(It->Kind==TEXT("townboard")&&
            ETNav::District(FVector2D(It->GetActorLocation()))==ETConquest::Cell(Site))DressBoard(W,**It,Site);
    }
}
