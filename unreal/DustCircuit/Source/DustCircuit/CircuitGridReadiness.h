#pragma once

#include "CoreMinimal.h"

class ACircuitField;
class AWheeledVehiclePawn;

// Each rendering machine owns its own starting-grid reveal.
struct FCircuitGridReadiness
{
    bool Update(const AWheeledVehiclePawn* Car, const ACircuitField* Field);
    bool Ready=false, BodyVisible=false, GroundVisible=false, UsedFallback=false;
    double WaitSeconds=0;

private:
    double StartedAt=-1, StableSince=-1;
    int32 StableFrames=0;
    TWeakObjectPtr<class UStaticMeshComponent> Body;
};