#include "ETRingLine.h"
#include "ETGame.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"

// Station measurements are centimetres. Stair treads keep their run and rise on sloping terrain.
void AETRingLine::BuildAccess(int Stop,const FTransform& Pose,bool LowPlatform)
{
    const FTransform Frame(Pose.GetRotation(),Pose.GetLocation());
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto Box=[&](FVector At,FVector Size,const TCHAR* Surface,bool Moving=false){
        auto* M=NewObject<UStaticMeshComponent>(this);
        M->SetupAttachment(GetRootComponent());
        M->SetMobility(Moving?EComponentMobility::Movable:EComponentMobility::Static);
        M->SetStaticMesh(Cube);M->SetMaterial(0,Zone->Material(Surface));
        M->SetWorldTransform(FTransform(Frame.GetRotation(),Frame.TransformPosition(At),Size/100.));
        M->SetCollisionProfileName(TEXT("BlockAll"));M->CanCharacterStepUpOn=ECB_Yes;
        M->RegisterComponent();return M;
    };
    if(LowPlatform){
        Box({0,610,-22},{2410,462,44},TEXT("Concrete"));
        Box({0,393,1},{2408,20,3},TEXT("Gold"));
        const FVector Top=Frame.TransformPosition({0,840,0});
        double End=1050.;
        for(int I=0;I<3;++I){
            const auto Bottom=Frame.TransformPosition({0,840+End,0});
            End=FMath::Max(128.,(Top.Z-Zone->Height(Bottom.X,Bottom.Y))*2.15);
        }
        const auto Bottom=Frame.TransformPosition({0,840+End,0});
        const double Drop=FMath::Max(18.,Top.Z-Zone->Height(Bottom.X,Bottom.Y)+5.);
        const int Steps=FMath::Clamp(FMath::CeilToInt(Drop/17.),2,120);
        const double Run=End/Steps,Rise=Drop/Steps;
        for(int I=0;I<Steps;++I)
            Box({0,840+(I+.5)*Run,-(I+.5)*Rise},{204,Run+1,Rise},TEXT("Concrete"));
    }
    const bool Broken=(ETRing::CityAt(Service,Stop)+Service)%4==3;
    // A short crossing from the access platform onto the guideway.
    Box({1100,255,-131},{170,245,15},TEXT("Concrete"));
    const FVector Post(1100,330,-130);
    const auto Crossing=Frame.TransformPosition(Post);Crossings.Add(Crossing);
    Box(Post+FVector(0,0,110),{19,19,238},TEXT("Steel"));
    for(int Side:{-1,1}){
        auto* Board=Box(Post+FVector(0,0,216),{18,129,17},TEXT("Concrete"),true);
        Board->AddLocalRotation(FRotator(0,0,Side*37));
    }
    auto* Gate=Box(Post+FVector(0,-85,92),{14,174,12},TEXT("Rust"),true);
    Gate->ComponentTags.Add(TEXT("ET_CrossingArm"));Gates.Add(Gate);
    auto* Lamp=Box(Post+FVector(2,0,166),{24,42,20},TEXT("Gold"),true);
    Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);Lamps.Add(Lamp);
    auto* Sign=NewObject<UTextRenderComponent>(this);Sign->SetupAttachment(GetRootComponent());
    Sign->SetWorldLocation(Crossing+FVector(0,0,263));Sign->SetWorldRotation(Frame.Rotator()+FRotator(0,90,0));
    Sign->SetText(FText::FromString(Broken?TEXT("CROSSING / OUT OF SERVICE"):TEXT("RAIL CROSSING")));
    Sign->SetHorizontalAlignment(EHTA_Center);Sign->SetWorldSize(17);Sign->SetCullDistance(14000);Sign->RegisterComponent();
}

void AETRingLine::UpdateWarnings(FVector Previous,float Delta)
{
    auto* P=Cast<AETCharacter>(UGameplayStatics::GetPlayerPawn(this,0));if(!P)return;
    const FVector Car=Deck->GetComponentLocation(),Here=P->GetActorLocation();
    const double Feet=Here.Z-P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    ContactTime=FMath::Max(0.f,ContactTime-Delta);
    // Test the swept car footprint so a dropped frame cannot skip a pedestrian.
    if(!Riding(*P)&&!Phase.Docked&&Phase.Speed>95.&&ContactTime<=0){
        const auto Dir=Deck->GetForwardVector()*Phase.Direction;
        const auto Pass=FMath::ClosestPointOnSegment(Here,Previous-Dir*1150.,Car+Dir*1150.);
        if(FVector::DistSquared2D(Pass,Here)<FMath::Square(332.)&&Feet<Pass.Z+18.&&Here.Z>Pass.Z-145.){
            if(P->Hurt(Phase.Speed>=2200.?9999.f:float(FMath::Clamp(Phase.Speed*.032,8.,68.)),TEXT("struck by a freight train"))>0)
                P->LaunchCharacter(Dir*760.+Deck->GetRightVector()*(FVector::DotProduct(Here-Pass,Deck->GetRightVector())>=0?420.:-420.)+FVector(0,0,240),true,true);
            ContactTime=1.4f;
        }
    }
    WarningTick-=Delta;BellTime-=Delta;HornTime-=Delta;
    if(WarningTick>0)return;WarningTick=.12f;
    for(int I=0;I<Crossings.Num();++I){
        const auto At=Crossings[I];if(FVector::DistSquared2D(Here,At)>FMath::Square(34000.))continue;
        const double Distance=FVector::Dist2D(Car,At);
        const bool Broken=(ETRing::CityAt(Service,I)+Service)%4==3;
        const bool Approach=!Phase.Docked&&Phase.Stop==I&&Phase.Seconds<8.;
        const bool Warn=Approach||Distance<4700.;
        const auto Frame=Platform(I);
        // The arm extends toward local -Y. Positive Unreal roll lifts that side above the post.
        const double TargetRoll=Broken?-28.:(Warn?0.:78.);
        auto* G=Gates[I];const double Roll=FMath::FInterpConstantTo(G->GetRelativeRotation().Roll,TargetRoll,.12f,52.f);
        const FRotator Rotation(0,Frame.Rotator().Yaw,Roll);
        G->SetWorldLocationAndRotation(At+FVector(0,0,92)+Rotation.RotateVector({0,-85,0}),Rotation);
        Lamps[I]->SetVisibility(!Broken&&Warn&&FMath::Fmod(GetWorld()->GetTimeSeconds(),.72f)<.36f);
        if(!Broken&&Warn&&BellTime<=0){Zone->SpatialSound(TEXT("CrossingBell"),At,.59f,1.f,9000);BellTime=.82f;}
        if(Approach&&HornTime<=0){Zone->SpatialSound(TEXT("RailHorn"),Car,.82f,1.f,82000);HornTime=12.f;}
    }
}
