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
inline const auto Carbon=Color(0x101819), Panel=Color(0x182324,.96f), Rail=Color(0x334242);
inline const auto Paper=Color(0xfff8e9), Muted=Color(0xb4c3bf), Amber=Color(0xffbd56);
inline const auto Mint=Color(0x77e4c5), Ice=Color(0x82ddff), Danger=Color(0xff795f);
}

