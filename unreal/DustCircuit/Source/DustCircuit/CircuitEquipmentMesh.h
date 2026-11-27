#pragma once
#include "Components/StaticMeshComponent.h"
#include "CircuitEquipmentMesh.generated.h"

// Cosmetic gear uses the same collision and mesh registration path on both peers.
UCLASS()
class UCircuitEquipmentMesh : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    UCircuitEquipmentMesh();
    void SetEquipment(UStaticMesh* Mesh);
    UStaticMesh* GetEquipment() const {return Equipment.Get();}
    void PlayRecoil(UStaticMesh* ShotMesh,float Stroke);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
    UPROPERTY(ReplicatedUsing=ApplyEquipment) TObjectPtr<UStaticMesh> Equipment;
    UFUNCTION() void ApplyEquipment();
    double RecoilUntil=-1;
    FTimerHandle RecoilTimer;
};

