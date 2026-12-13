#pragma once
#include "CoreMinimal.h"
#include "CircuitDamageCue.generated.h"

UENUM()
enum class ECircuitDamageCause : uint8 { Storm, Gun, Missile, Ram, Wall, Tree, Rock };

USTRUCT()
struct FCircuitDamageCue
{
    GENERATED_BODY()
    static constexpr uint8 NoBearing=255;
    static constexpr int32 SectorCount=16;
    UPROPERTY() float At=-10.f;
    UPROPERTY() ECircuitDamageCause Cause=ECircuitDamageCause::Storm;
    UPROPERTY() uint8 WorldSector=NoBearing;

    void Set(float Now,ECircuitDamageCause NewCause,const FVector& Incoming)
    {
        At=Now;
        Cause=NewCause;
        WorldSector=NoBearing;
        if(Incoming.SizeSquared2D()>UE_SMALL_NUMBER) {
            const float Heading=FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Incoming.Y,Incoming.X)));
            WorldSector=uint8(FMath::RoundToInt(Heading*(SectorCount/360.f))%SectorCount);
        }
    }
};
