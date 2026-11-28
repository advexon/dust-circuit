#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;

namespace CircuitLivery
{
    // Indices are stored in player settings and replicated on vehicle pawns.
    constexpr int32 Count = 5;

    int32 Clamp(int32 Index);
    const TCHAR* Name(int32 Index);
    FLinearColor Swatch(int32 Index);
    bool Apply(UStaticMeshComponent* Chassis, int32 Index);
    bool Matches(const UStaticMeshComponent* Chassis, int32 Index);
}
