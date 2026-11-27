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
protected:
    virtual void UpdateViewTargetInternal(FTViewTarget& Target,float DeltaTime) override;
private:
    bool SurveyHeight(const FVector& Point,double& Height) const;
    bool MountainLevel=false, CheckedLevel=false, MeasureCamera=false;
    TWeakObjectPtr<UStaticMeshComponent> Terrain;
    TWeakObjectPtr<AActor> Followed;
    TWeakObjectPtr<UCameraComponent> Rear;
    double LastRise=0, MinClearance=DBL_MAX, MinBodyRange=DBL_MAX;
    int32 ChaseSamples=0, SpectatorSamples=0, HoodSamples=0, OccludedSamples=0, LowSamples=0;
};
