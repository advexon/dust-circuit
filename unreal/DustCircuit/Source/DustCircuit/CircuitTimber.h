#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CircuitTimber.generated.h"

class ACircuitField;
class AWheeledVehiclePawn;
class UProceduralMeshComponent;
class UStaticMeshComponent;

// One immutable record per snapped trunk. The level component and instance
// index identify exactly the same plant in every copy of the cooked district.
USTRUCT()
struct FCircuitFelledTree
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Source;
    UPROPERTY() int32 Index=INDEX_NONE;
    UPROPERTY() FVector_NetQuantize Point;
    UPROPERTY() FVector_NetQuantizeNormal Travel;
    UPROPERTY() int8 Side=1;
    UPROPERTY() float Time=0;
    UPROPERTY() float Strength=0;
};

UCLASS(NotBlueprintable)
class ACircuitTimber final : public AActor
{
    GENERATED_BODY()
public:
    ACircuitTimber();
    static int32 ResolveTree(UPrimitiveComponent* Part,int32 Index,FVector Point);
    static bool IsSmall(UPrimitiveComponent* Part,int32 Index);
    static bool TryBreak(UPrimitiveComponent* Part,int32 Index,FVector Point,FVector Approach,float Closing,
        AWheeledVehiclePawn* Car,ACircuitField* Field);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void Tick(float Dt) override;
    bool CrownDrawn() const;

private:
    UPROPERTY(ReplicatedUsing=OnRep_Fall) FCircuitFelledTree Fall;
    UFUNCTION() void OnRep_Fall();
    bool Fell(ACircuitField* Field);
    void MakeStump(float Width);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Stump;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Crown;
    FTransform Upright;
    FVector Axis=FVector::RightVector;
    FVector Throw=FVector::ZeroVector;
    float Age=0, Duration=0, RestAngle=0;
    bool Applied=false;
};
