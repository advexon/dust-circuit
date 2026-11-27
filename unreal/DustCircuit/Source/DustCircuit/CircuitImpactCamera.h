#pragma once
#include "Camera/CameraModifier.h"
#include "CircuitImpactCamera.generated.h"

UCLASS()
class UCircuitImpactCamera : public UCameraModifier
{
    GENERATED_BODY()
public:
    void Kick(float Strength,float Side);
    virtual bool ModifyCamera(float Dt,FMinimalViewInfo& View) override;
private:
    float Power=0, Direction=0, Age=0;
};
