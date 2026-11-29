#include "ETGame.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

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
