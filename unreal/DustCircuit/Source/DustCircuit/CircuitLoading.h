#pragma once
#include "CoreMinimal.h"
#include "CircuitInterface.h"

// Keep the same moving trail through blocking map travel and the live grid.
// This is an activity indicator. The engine doesn't report load percentages.
struct FCircuitLoading
{
    template<typename DrawBox>
    static void Trail(float X,float Y,float Width,double Now,DrawBox Box)
    {
        using namespace CircuitInterface;
        Box(X,Y,Width,2,Rail);
        const float Pitch=Width/68.f;
        const float Head=68.f*float(FMath::Fmod(Now,2.2)/2.2);
        for(int32 I=0;I<14;++I)
        {
            const float Pos=FMath::Fmod(Head+68.f-I,68.f)*Pitch;
            const float Length=Pitch*.80f;
            const auto Tint=I==0 ? Amber : Mint.CopyWithNewOpacity(FMath::Square(1.f-I/14.f));
            Box(X+Pos,Y-1,FMath::Min(Length,Width-Pos),4,Tint);
            if(Pos+Length>Width) Box(X,Y-1,Pos+Length-Width,4,Tint);
        }
    }

#if !WITH_EDITOR
    void Startup();
    void Shutdown();
private:
    FDelegateHandle PrepareHandle,FinishedHandle;
#endif
};
