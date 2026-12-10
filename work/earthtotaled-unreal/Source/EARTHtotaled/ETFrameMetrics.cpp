#include "CoreMinimal.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "RenderTimer.h"
#include "HAL/PlatformMemory.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Captured only by the existing opt-in timing run, after warm-up. Write outside the sampling window.
void ETRecordFrame(double WallMs,bool Finish)
{
    struct FSample {double Wall,Game,Render,GPU;int32 Draws;uint64 Resident;};
    static TArray<FSample> Samples;
    static uint64 Resident=0;
    if(WallMs>0.){
        if(Samples.Num()%30==0)Resident=FPlatformMemory::GetStats().UsedPhysical;
        Samples.Add({WallMs,FPlatformTime::ToMilliseconds(GGameThreadTime),FPlatformTime::ToMilliseconds(GRenderThreadTime),
            FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),GNumDrawCallsRHI[0],Resident});
    }
    if(!Finish)return;
    FString Text=TEXT("frame_ms,game_ms,render_ms,gpu_ms,draw_calls,resident_bytes\n");
    for(const auto& S:Samples)Text+=FString::Printf(TEXT("%.4f,%.4f,%.4f,%.4f,%d,%llu\n"),S.Wall,S.Game,S.Render,S.GPU,S.Draws,S.Resident);
    FFileHelper::SaveStringToFile(Text,*(FPaths::ProjectSavedDir()/TEXT("frame-metrics.csv")));
    Samples.Reset();
}
