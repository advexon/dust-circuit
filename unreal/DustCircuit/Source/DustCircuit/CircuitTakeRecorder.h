#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"

class FCircuitTakeRecorder
{
public:
    void Startup();
    void Shutdown();
private:
    bool Sample(float);
    void OnPixels(int32 W,int32 H,const TArray<FColor>& Pixels);
    void Finish();
    FString Mode,Folder,Frames;
    FTSTicker::FDelegateHandle TickHandle;
    FDelegateHandle PixelHandle;
    TWeakObjectPtr<UWorld> RecordingWorld;
    double ReadyAt=-1,StartedAt=-1,NextAt=0,FinishedAt=-1,LastRequestAt=0;
    float Duration=12;
    int32 FrameCount=0,MissedReadbacks=0;
    bool Requested=false;
};
