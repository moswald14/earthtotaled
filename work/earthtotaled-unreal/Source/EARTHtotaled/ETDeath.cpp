#include "ETDeath.h"
#include "ETGame.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace {
    float Ease(float Value){const float T=FMath::Clamp(Value,0.f,1.f);return T*T*(3-2*T);}
}

AETFall::AETFall()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FallPivot")));
    SetActorEnableCollision(false);
}

AETFall* ETDeath::Fall(AActor& Source,const FString& Kind,FVector Impact)
{
    auto* Body=Source.GetWorld()->SpawnActor<AETFall>(Source.GetActorLocation(),Source.GetActorRotation());
    if(Body)Body->Capture(Source,Kind,Impact);
    return Body;
}

void AETFall::Capture(AActor& Source,const FString& Kind,FVector Impact)
{
    Start=Source.GetActorLocation();
    Heading=Source.GetActorRotation().Yaw;
    SetActorRotation(FRotator(0,Heading,0));
    const auto* Agent=Cast<AETAgent>(&Source);
    const uint32 Seed=GetTypeHash(Agent?Agent->Id:Source.GetName());
    const double Side=FVector::DotProduct(Impact,GetActorRightVector());
    Sign=FMath::Abs(Side)>1?FMath::Sign(Side):((Seed&1)?1.f:-1.f);
    Twist=float((Seed>>1)%21)-10;
    if(Kind==TEXT("walker")){Kneel=.39f;Duration=1.13f;Pitch=-27;Slide=31;}
    else if(Kind==TEXT("robot")){Kneel=.30f;Duration=.82f;Pitch=-19;Slide=13;}
    else if(Kind==TEXT("soldier")){Kneel=.33f;Duration=1.03f;Pitch=-16;Slide=24;}
    else if(Kind==TEXT("drone")||Kind==TEXT("skimmer")){Airborne=true;Tip=127;Twist=180;Kneel=.04f;Duration=.92f;}
    else if(Kind==TEXT("hive")){Kneel=.52f;Tip=28;Duration=1.35f;}
    else if(Agent&&Agent->IsBrood()){Kneel=.40f;Tip=103;Duration=.88f;}
    else {Kneel=.27f;Tip=78;Pitch=9;Duration=1.04f;}
    Duration+=float((Seed>>7)%12)*.01f;

    TInlineComponentArray<UStaticMeshComponent*> Parts(&Source);
    for(auto* Original:Parts){
        UStaticMesh* Mesh=Original->GetStaticMesh();
        if(!Mesh||!Original->IsVisible())continue;
        auto* Part=NewObject<UStaticMeshComponent>(this);
        AddInstanceComponent(Part);
        Part->SetupAttachment(GetRootComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        const bool Shell=Agent&&Kind==TEXT("robot")&&Agent->Parts.Num()&&Original==Agent->Parts[0];
        if(Shell)Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/EARTHtotaled/Art/SM_WardenShell.SM_WardenShell"));
        if(!Mesh){Part->DestroyComponent();continue;}
        Part->SetStaticMesh(Mesh);
        Part->SetRelativeTransform(Original->GetComponentTransform().GetRelativeTransform(GetActorTransform()));
        if(Shell)Agent->World->DressMesh(Part,TEXT("AlloyHull"));
        else for(int I=0;I<Original->GetNumMaterials();++I)Part->SetMaterial(I,Original->GetMaterial(I));
        Part->RegisterComponent();
        if(Agent&&Kind==TEXT("walker")&&Original==Agent->Parts[0]){
            BracingWalker=Part;
            Part->SetEvaluateWorldPositionOffset(true);Part->SetBoundsScale(1.33f);
            Part->SetCustomPrimitiveDataVector4(0,FVector4(0,0,0,2));
        }
        Shape+=Mesh->GetBoundingBox().TransformBy(Part->GetRelativeTransform());
    }
    if(!Shape.IsValid){Destroy();return;}
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ETBodyLanding),false,&Source);
    FHitResult Hit;
    Floor=GetWorld()->LineTraceSingleByChannel(Hit,Start+FVector(0,0,24),Start-FVector(0,0,10000),ECC_WorldStatic,Query)
        ?Hit.ImpactPoint.Z:Start.Z+(Airborne?-330:Shape.Min.Z);
    SetLifeSpan(9.f);
}

void AETFall::Tick(float Delta)
{
    Super::Tick(Delta);
    if(!Shape.IsValid)return;
    Age+=Delta;
    const float T=FMath::Clamp(Age/Duration,0.f,1.f);
    const float Drop=Ease((T-.13f)/.80f);
    const float Crumple=Ease(T/.30f)*(1.f-.70f*Drop);
    const float Bounce=FMath::Sin(PI*FMath::Clamp((T-.78f)/.22f,0.f,1.f))*(1.f-T)*23;
    const FQuat Turn=FRotator(0,Heading,0).Quaternion();
    if(BracingWalker){
        const FVector Front=Turn.GetForwardVector();
        BracingWalker->SetCustomPrimitiveDataVector4(4,FVector4(Front.X,Front.Y,1,T));
    }
    const FQuat Pose=FRotator(Pitch*Drop-9*Crumple,Twist*Drop,Sign*(Tip*Drop-Bounce)).Quaternion();
    const FVector Scale(1+.06f*Crumple,1,1-Kneel*Crumple);
    const FTransform Offset(Pose,FVector::ZeroVector,Scale);
    const float Bottom=Shape.TransformBy(Offset).Min.Z;
    const float Landing=Floor-Bottom+1.f;
    const float Height=Airborne?FMath::Max(Landing,float(Start.Z)-490*Age*Age)
        :FMath::Lerp(float(Start.Z),Landing,Ease(T/.22f));
    const FVector Drift=Turn.RotateVector(FVector(-Slide*.32f,Sign*Slide,0))*Drop;
    // Apply one shared pose to all parts; their original offsets stay intact.
    SetActorLocationAndRotation(FVector(Start.X+Drift.X,Start.Y+Drift.Y,Height-FMath::Max(0,Age-8.f)*40),Turn*Pose);
    SetActorScale3D(Scale);
}
