#pragma once

#include "CoreMinimal.h"

// Match-local map samples. No replay stream or per-frame network traffic.
struct FCircuitReplay
{
    struct FFrame
    {
        float Time=0;
        FVector2f Center=FVector2f::ZeroVector;
        float Radius=0;
        TArray<FVector2f,TInlineAllocator<10>> Positions;
        uint16 Alive=0;
        int32 Crates=0, Kills=0;
    };
    TArray<FFrame> Frames;
    float Cursor=0;
    float BarLeft=0, BarWidth=0;
    double LastUpdate=0;
    bool Complete=false, Playing=false, CheckedControls=false;
    void Record(const struct FCircuitRaceView& Race);
    void Update();
    void Seek(float Time);
    void PlayPause();
};
