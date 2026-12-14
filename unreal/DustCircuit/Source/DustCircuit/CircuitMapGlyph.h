#pragma once

#include "CoreMinimal.h"

// One sealed parcel silhouette for the rotating dial, full map and key.
// Keep the tape screen-aligned, even as the underlying road turns.
namespace CircuitMapGlyph
{
template<class DrawBox>
void Parcel(FVector2D P,double Scale,FLinearColor Ink,FLinearColor Outline,DrawBox&& Box)
{
    Box(P-FVector2D(6,5.5)*Scale,FVector2D(12,11)*Scale,Outline);
    Box(P-FVector2D(4.5,4)*Scale,FVector2D(9,8)*Scale,Ink);
    Box(P-FVector2D(4.5,1.5)*Scale,FVector2D(9,1.3)*Scale,Outline);
    Box(P-FVector2D(1,4)*Scale,FVector2D(2,5.4)*Scale,Outline);
}
}
