#include "ETGame.h"
#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"
#include "Sound/SoundWaveProcedural.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <sapi.h>
#include <wrl/client.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace {
    TArray<uint8> RenderWords(const FString& Speaker,const FString& Words)
    {
        TArray<uint8> PCM;
#if PLATFORM_WINDOWS
        using Microsoft::WRL::ComPtr;
        const HRESULT Init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(FAILED(Init)&&Init!=RPC_E_CHANGED_MODE)return PCM;
        ON_SCOPE_EXIT {if(SUCCEEDED(Init))CoUninitialize();};
        ComPtr<ISpVoice> Voice; ComPtr<ISpStream> Output; ComPtr<IStream> Memory;
        if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(Voice.GetAddressOf())))||
           FAILED(CoCreateInstance(CLSID_SpStream,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(Output.GetAddressOf())))||
           FAILED(CreateStreamOnHGlobal(nullptr,true,Memory.GetAddressOf())))return PCM;
        WAVEFORMATEX Format={WAVE_FORMAT_PCM,1,22050,44100,2,16,0};
        if(FAILED(Output->SetBaseStream(Memory.Get(),SPDFID_WaveFormatEx,&Format))||
           FAILED(Voice->SetOutput(Output.Get(),false)))return PCM;
        const bool Female=Speaker.Contains(TEXT("Mara"))||Speaker==TEXT("Nora")||Speaker==TEXT("Ada");
        ComPtr<ISpObjectTokenCategory> Cast;
        if(SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(Cast.GetAddressOf())))&&SUCCEEDED(Cast->SetId(SPCAT_VOICES,false))){
            ComPtr<IEnumSpObjectTokens> Voices;ComPtr<ISpObjectToken> Actor;
            if(SUCCEEDED(Cast->EnumTokens(Female?L"Gender=Female":L"Gender=Male",nullptr,Voices.GetAddressOf()))&&Voices&&Voices->Next(1,Actor.GetAddressOf(),nullptr)==S_OK)Voice->SetVoice(Actor.Get());
        }
        Voice->SetRate(Speaker.Contains(TEXT("SALT"))?1:Speaker==TEXT("Thrum")?-1:0);
        if(FAILED(Voice->Speak(*Words,SPF_IS_NOT_XML,nullptr)))return PCM;
        STATSTG Stat{}; LARGE_INTEGER Start{}; ULONG Read=0;
        if(FAILED(Memory->Stat(&Stat,STATFLAG_NONAME))||!Stat.cbSize.QuadPart||Stat.cbSize.QuadPart>8*1024*1024||FAILED(Memory->Seek(Start,STREAM_SEEK_SET,nullptr)))return PCM;
        PCM.SetNumUninitialized(int32(Stat.cbSize.QuadPart));
        if(FAILED(Memory->Read(PCM.GetData(),PCM.Num(),&Read))||Read!=ULONG(PCM.Num()))PCM.Reset();
#endif
        return PCM;
    }
}

void AETWorld::StopDialogue()
{
    ++SpeechGeneration;PreparingWords=false;SpeechQueue.Reset();
    if(DialogueAudio)DialogueAudio->Stop();
    SubtitleUntil=0;SubtitleText.Reset();VoiceId.Reset();
}

void AETWorld::QueueWords(FString Speaker,FString Words)
{
    TArray<FString> Paragraphs;
    Words.ParseIntoArrayLines(Paragraphs,true);
    for(auto Line:Paragraphs){
        Line.TrimStartAndEndInline();if(Line.IsEmpty())continue;
        FString Who=Speaker;
        for(const TCHAR* Name:{TEXT("Mara"),TEXT("Thrum"),TEXT("SALT-7"),TEXT("Kit"),TEXT("Nora"),TEXT("Ada"),TEXT("Malik"),TEXT("Ivo")}){
            const auto Prefix=FString(Name)+TEXT(":");
            if(Line.StartsWith(Prefix)){Who=Name;Line.RightChopInline(Prefix.Len());Line.TrimStartInline();break;}
        }
        while(Line.Len()>235){
            int Cut=235;while(Cut>70&&!FChar::IsWhitespace(Line[Cut]))--Cut;
            if(Cut==70)Cut=235;
            for(int I=Cut-1;I>=68;--I)if(Line[I]=='.'||Line[I]=='!'||Line[I]=='?'){Cut=I+1;break;}
            SpeechQueue.Emplace(Who,Line.Left(Cut));Line.RightChopInline(Cut);Line.TrimStartInline();
        }
        if(!Line.IsEmpty())SpeechQueue.Emplace(Who,Line);
    }
}

void AETWorld::TickWords()
{
    if(PreparingWords||SpeechQueue.IsEmpty()||HasSubtitle()||SelfTest)return;
    auto Entry=MoveTemp(SpeechQueue[0]);SpeechQueue.RemoveAt(0);
    if(Entry.Key.IsEmpty()){Speak(Entry.Value);return;}
    PreparingWords=true;
    const int Generation=SpeechGeneration;TWeakObjectPtr<AETWorld> Scene(this);
    Async(EAsyncExecution::ThreadPool,[Scene,Generation,Entry=MoveTemp(Entry)]() mutable {
        auto PCM=RenderWords(Entry.Key,Entry.Value);
        AsyncTask(ENamedThreads::GameThread,[Scene,Generation,Entry=MoveTemp(Entry),PCM=MoveTemp(PCM)]() mutable {
            auto* W=Scene.Get();if(!W||W->SpeechGeneration!=Generation)return;
            W->PreparingWords=false;W->VoiceId=TEXT("field-narration");W->VoiceStartedAt=FPlatformTime::Seconds();
            W->SubtitleSpeaker=Entry.Key;W->SubtitleText=Entry.Value;
            float Duration=FMath::Clamp(Entry.Value.Len()/14.f,2.f,22.f);
            if(!PCM.IsEmpty()){
                auto* Voice=NewObject<USoundWaveProcedural>(W);Voice->SetSampleRate(22050);Voice->NumChannels=1;
                Voice->Duration=Duration=PCM.Num()/44100.f;Voice->QueueAudio(PCM.GetData(),PCM.Num());W->PlaySpokenSound(Voice);
            }
            W->SubtitleUntil=W->VoiceStartedAt+Duration+.22;
        });
    });
}
