#pragma once
#include "Components/ActorComponent.h"
#include "CircuitBodyDamage.generated.h"

USTRUCT()
struct FCircuitBodyWear
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize Front=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize Rear=FVector::ZeroVector;
    UPROPERTY() uint8 FrontRadius=0;
    UPROPERTY() uint8 RearRadius=0;
    // Packed in half hull points, independent of the visible scuff radii.
    UPROPERTY() uint8 FrontCrush=0;
    UPROPERTY() uint8 RearCrush=0;
    UPROPERTY() uint8 Smoke=0;
};

UCLASS()
class UCircuitBodyDamage : public UActorComponent
{
    GENERATED_BODY()
public:
    UCircuitBodyDamage();
    virtual void BeginPlay() override;
    void SetLampInputs(bool Braking,bool Reversing);
    static UCircuitBodyDamage* Install(class AWheeledVehiclePawn* Car,int32 Index);
    int32 GetLivery() const { return Livery; }
    void SetLivery(int32 Index);
    bool HasExpectedLivery() const;
    void Mark(const FVector& Point,float Damage,float Abrasion=0.f);
    void SetHull(float Hull,float Repaired=0.f);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void TickComponent(float Dt,ELevelTick Kind,FActorComponentTickFunction* Tick) override;
    UPROPERTY(ReplicatedUsing=Refresh) FCircuitBodyWear Wear;
    bool HasVisibleWear() const;
    static class UStaticMeshComponent* FindChassis(const class AWheeledVehiclePawn* Car);
private:
    enum ELamp : uint8 { StopLamp=1, ReverseLamp=2, PowerOff=4 };
    UPROPERTY(ReplicatedUsing=RefreshLamps) uint8 Lamps=0;
    UFUNCTION() void RefreshLamps();
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> TrimShapes;
    TWeakObjectPtr<class UStaticMeshComponent> Trim;
    UPROPERTY(ReplicatedUsing=RefreshLivery) uint8 Livery=0;
    UFUNCTION() void RefreshLivery();
    UFUNCTION() void Refresh();
    UPROPERTY() TObjectPtr<UMaterialInterface> WearMaterial;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> BodyShapes;
    TWeakObjectPtr<class UStaticMeshComponent> ChassisBody;
    TWeakObjectPtr<class ACircuitField> Field;
};
