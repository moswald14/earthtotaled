#include "ETGame.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

void AETAgent::FitHeadFans()
{
    auto* FanMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/EARTHtotaled/Art/SM_WardenFan.SM_WardenFan"));
    for(int Side:{-1,1}){
        auto* Fan=NewObject<UStaticMeshComponent>(this);
        AddInstanceComponent(Fan);Fan->SetupAttachment(Pivot);Fan->SetStaticMesh(FanMesh);
        Fan->SetCollisionEnabled(ECollisionEnabled::NoCollision);Fan->SetCanEverAffectNavigation(false);
        World->DressMesh(Fan,TEXT("Steel"));Fan->SetRelativeLocation(FVector(3,Side*26,-4));
        Fan->RegisterComponent();HeadFans.Add(Fan);
    }
}

bool AETAgent::LiftHead(float Delta)
{
    if(HeadFans.Num()!=2)return false;
    const bool Releasing=HeadRelease>=0;
    constexpr float Duration=1.05f;
    const float Prior=FMath::Clamp(HeadRelease/Duration,0.f,1.f);
    const float Now=Releasing?FMath::Clamp((HeadRelease+Delta)/Duration,0.f,1.f):1.f;
    const float Open=FMath::SmoothStep(.13f,.76f,Now);
    for(int I=0;I<2;++I){
        const int Side=I?1:-1;
        auto* Fan=HeadFans[I];
        Fan->SetRelativeLocation(FVector(3,Side*(10+17*Open),-4));
        Fan->SetRelativeScale3D(FVector(.12f+.88f*Open));
        Fan->SetRelativeRotation(FRotator(0,Side*FMath::Fmod(GetWorld()->GetTimeSeconds()*780.f,360.f),Side*(1-Open)*80));
    }
    if(!Releasing)return false;
    auto Rise=[](float T){return 102.f*FMath::SmoothStep(.04f,1.f,T);};
    const FVector From=GetActorLocation(),To=From+FVector(0,0,Rise(Now)-Rise(Prior));
    FHitResult Obstacle;FCollisionQueryParams Query(SCENE_QUERY_STAT(ETHeadLift),false,this);
    if(!From.Equals(To)&&!GetWorld()->SweepSingleByChannel(Obstacle,From,To,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(9.f),Query))
        SetActorLocation(To);
    HeadRelease=Now>=1?-1.f:Now*Duration;
    return true;
}

void AETAgent::FitMotion()
{
    static const TMap<FString,int32> Rigs={{"robot",1},{"walker",2},{"runner",3},{"spitter",4},{"bulwark",5},{"skimmer",6},{"drone",7},{"wolf",8},{"boar",8},{"hive",9}};
    MotionRig=Rigs.FindRef(Kind);if(!MotionRig||Parts.IsEmpty())return;
    auto* Mesh=Parts[0];
    for(int I=0;I<Mesh->GetNumMaterials();++I){
        if(auto* Existing=Mesh->GetMaterial(I)){
            const FString Name=Existing->GetName();
            if(auto* Variant=LoadObject<UMaterialInterface>(nullptr,*(TEXT("/Game/EARTHtotaled/Materials/Motion/")+Name+TEXT(".")+Name)))Mesh->SetMaterial(I,Variant);
        }
    }
    GaitPhase=(GetTypeHash(Id)%628)*.01f;
    Mesh->SetEvaluateWorldPositionOffset(true);Mesh->SetBoundsScale(1.33f);
    PoseMotion(0,GetActorLocation());
}
void AETAgent::PoseMotion(float Delta,FVector Before)
{
    if(!MotionRig||Parts.IsEmpty())return;
    const float Travel=FVector::Dist2D(Before,GetActorLocation());
    const float Drive=Delta>.0001f?FMath::Clamp(Travel/(Delta*(MotionRig==2?165:280)),0.f,1.f):0;
    GaitStrength=FMath::FInterpTo(GaitStrength,Drive,Delta,12.f);
    const bool Flying=MotionRig==6||MotionRig==7;
    GaitPhase=FMath::Fmod(GaitPhase+(Flying?Delta*(MotionRig==7?17:10):MotionRig==9?Delta*2:Travel*(MotionRig==2?.060f:.043f)),2*PI);
    AttackPose=FMath::Max(0.f,AttackPose-Delta);
    const float Brace=DroneWindup>0?1.f-DroneWindup/.7f:GroundWindup>0?.75f:0;
    const float Strike=AttackPose>0?FMath::Sin(PI*FMath::Clamp(AttackPose/.34f,0.f,1.f)):-Brace;
    const float Scale=MotionRig==3?100.f/110:MotionRig==4?113.f/110:MotionRig==5?158.f/110:MotionRig==6?91.f/110:MotionRig==9?2.4f:1.f;
    const auto Ahead=GetActorForwardVector();
    Parts[0]->SetCustomPrimitiveDataVector4(0,FVector4(GaitPhase,GaitStrength,Strike,MotionRig));
    Parts[0]->SetCustomPrimitiveDataVector4(4,FVector4(Ahead.X,Ahead.Y,Scale,0));
}
