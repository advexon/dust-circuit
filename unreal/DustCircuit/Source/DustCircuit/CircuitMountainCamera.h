#pragma once
#include "Camera/PlayerCameraManager.h"
#include "CircuitMountainCamera.generated.h"

class UCameraComponent;
class UStaticMeshComponent;

UCLASS()
class ACircuitMountainCamera : public APlayerCameraManager
{
    GENERATED_BODY()
public:
    void Report(class FJsonObject& Output) const;
    double VerticalLook() const { return AppliedPitch; }
protected:
    virtual void UpdateViewTargetInternal(FTViewTarget& Target,float DeltaTime) override;
private:
    bool SurveyHeight(const FVector& Point,double& Height) const;
    void PlaceMountainCamera(FTViewTarget& Target,AActor* Car,float Dt);
    void ApplyMouseLook(FMinimalViewInfo& View,AActor* Car,bool Chase);
    double LookPitch=0., AppliedPitch=0.;
    uint64 LastInputFrame=MAX_uint64;
    bool WasChase=false, LookEnabled=false;
    bool MountainLevel=false, CheckedLevel=false, MeasureCamera=false;
    TWeakObjectPtr<UStaticMeshComponent> Terrain;
    TWeakObjectPtr<AActor> Followed;
    float BoostLens=0.f;
    TWeakObjectPtr<UCameraComponent> Rear;
    TWeakObjectPtr<UCameraComponent> BonnetLens;
    double LastRise=0, MinClearance=DBL_MAX, MinBodyRange=DBL_MAX;
    int32 ChaseSamples=0, SpectatorSamples=0, HoodSamples=0, OccludedSamples=0, LowSamples=0;
};
