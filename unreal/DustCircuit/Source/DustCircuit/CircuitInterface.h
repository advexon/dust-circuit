#pragma once
#include "CoreMinimal.h"

namespace CircuitInterface
{
inline FLinearColor Color(uint32 RGB,float Alpha=1.f)
{
    FLinearColor C=FLinearColor::FromSRGBColor(FColor((RGB>>16)&255,(RGB>>8)&255,RGB&255));
    C.A=Alpha;
    return C;
}
inline const auto Carbon=Color(0x0c1116), Panel=Color(0x161e26,.96f), Rail=Color(0x39444d);
inline const auto Paper=Color(0xf0eee8), Muted=Color(0xaeb9c2), Amber=Color(0xeda94d);
inline const auto Mint=Color(0x77c9bd), Ice=Color(0x95c8de), Danger=Color(0xeb735a);
}

