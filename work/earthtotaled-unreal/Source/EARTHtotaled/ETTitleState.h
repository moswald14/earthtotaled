#pragma once
#include "CoreMinimal.h"
#include "ETTitleMath.h"

struct FETTitleSlot
{
    int32 Number=1,Seed=0,Level=1,Minutes=0,Builds=0;
    bool Occupied=false,Readable=false;
    FString Name,Summary;
    ETTitle::Geo Location;
};

struct FETTitleState
{
    bool Loaded=false,AssetsTried=false,OptionsLoaded=false,Active=false,MusicActive=false;
    bool Rotate=true,ReduceMotion=false,MusicMuted=false,HasTarget=false,Dragging=false,PointerDown=false,PointerMoved=false;
    int32 Page=0,Volume=65,Selected=1,DraftSlot=1,DraftSeed=1;
    bool DraftExplore=false;
    FString DraftName,TextEdit,TextKind,Notice,LastPanel;
    ETTitle::Geo Camera{10,-35},Target{10,-35},DraftLocation{10,-35};
    double LastFrame=0,AnimationTime=0;
    FVector2D GlobeOrigin=FVector2D::ZeroVector,PointerOrigin=FVector2D::ZeroVector,PointerLast=FVector2D::ZeroVector;
    float GlobeSize=1,Zoom=1;
    TArray<FETTitleSlot> Slots;
    TMap<FString,FName> FocusHistory;
};
