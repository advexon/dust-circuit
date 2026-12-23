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

// What a driver has just done to a rival. Rapid hits on one buggy build a
// single running figure instead of a column of small ones.
USTRUCT()
struct FCircuitStrike
{
    GENERATED_BODY()
    static constexpr uint8 Nobody=255;
    static constexpr float Chain=.9f;
    UPROPERTY() float At=-10.f;
    UPROPERTY() float Damage=0.f;
    UPROPERTY() float KillAt=-10.f;
    UPROPERTY() uint8 Victim=Nobody;
    UPROPERTY() uint8 KillVictim=Nobody;

    void Add(float Now,int32 Rival,float Amount,bool Kill)
    {
        if(Victim!=Rival || Now-At>Chain) Damage=0.f;
        Victim=uint8(Rival);
        Damage+=Amount;
        At=Now;
        if(Kill) {KillAt=Now;KillVictim=uint8(Rival);}
    }
};
