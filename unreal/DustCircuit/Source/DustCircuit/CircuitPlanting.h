#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CircuitPlanting.generated.h"

class UHierarchicalInstancedStaticMeshComponent;

// One serialized, cullable cluster tree per scenery type. No runtime scatter
// or gameplay references. All transforms are fitted to the level at bake time.
UCLASS(NotBlueprintable)
class ACircuitPlanting final : public AActor
{
    GENERATED_BODY()

public:
    ACircuitPlanting();
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category="Scenery")
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;
};
