#include "ETMix.h"
#include "ETGame.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Misc/ConfigCacheIni.h"

namespace ETMix {
    static const TCHAR* Keys[]={TEXT("Master"),TEXT("Music"),TEXT("Combat"),TEXT("Environment"),TEXT("Vehicles"),TEXT("Dialogue"),TEXT("MenuFX"),TEXT("MenuNarration")};
    static const TCHAR* Labels[]={TEXT("Master"),TEXT("Music"),TEXT("Weapons & combat"),TEXT("Environment"),TEXT("Vehicles, rail & machines"),TEXT("Character dialogue"),TEXT("Menu effects"),TEXT("Menu narration")};
    struct FLevels {
        int Numbers[Count]={100,100,100,100,85,100,75,0};
        FLevels(){for(int I=0;I<Count;++I){GConfig->GetInt(TEXT("EARTHtotaled.Audio"),Keys[I],Numbers[I],GGameUserSettingsIni);Numbers[I]=FMath::Clamp(Numbers[I],0,100);}}
    };
    static FLevels& Levels(){static FLevels State;return State;}
    const TCHAR* Name(int Index){return Labels[FMath::Clamp(Index,0,int(Count)-1)];}
    int Value(int Index){return Levels().Numbers[FMath::Clamp(Index,0,int(Count)-1)];}
    void Adjust(int Index,int Step){
        if(Index<0||Index>=Count)return;
        int& N=Levels().Numbers[Index];N=FMath::Clamp(N+Step,0,100);
        GConfig->SetInt(TEXT("EARTHtotaled.Audio"),Keys[Index],N,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);
    }
    float Gain(Bus B){return Value(Master)*.01f*(B==Master?1.f:Value(B)*.01f);}
    Bus ForCue(const FString& N){
        if(N==TEXT("RailHorn")||N==TEXT("CrossingBell")||N==TEXT("JetThrust")||N==TEXT("FieldLatch")||N==TEXT("BorerPulse"))return Vehicles;
        if(N==TEXT("Pickup")||N==TEXT("Switch")||N==TEXT("OreChime"))return Menu;
        if(N.Contains(TEXT("Wind"))||N.StartsWith(TEXT("Forest")))return Environment;
        return Combat;
    }
    bool MenuContext(const FString& Panel){
        return !Panel.IsEmpty()&&Panel!=TEXT("contact")&&Panel!=TEXT("wake")&&Panel!=TEXT("arrival")&&Panel!=TEXT("rail-victory");
    }
}
void AETWorld::SpatialSound(const FString& Name,FVector At,float Volume,float Pitch,float Reach)
{
    auto* Cue=Sounds.FindRef(Name);if(!Cue)return;
    const int Key=FMath::RoundToInt(Reach);
    auto*& Settings=SpatialRanges.FindOrAdd(Key);
    if(!Settings){
        Settings=NewObject<USoundAttenuation>(this);auto& A=Settings->Attenuation;
        A.bSpatialize=true;A.bAttenuate=true;A.AttenuationShapeExtents=FVector(160);A.FalloffDistance=Reach;
        A.DistanceAlgorithm=EAttenuationDistanceModel::Logarithmic;A.bEnableOcclusion=true;
        A.OcclusionLowPassFilterFrequency=2600;A.OcclusionVolumeAttenuation=.62f;A.OcclusionInterpolationTime=.18f;
    }
    UGameplayStatics::PlaySoundAtLocation(this,Cue,At,Volume*ETMix::Gain(ETMix::ForCue(Name)),Pitch,0,Settings);
}
