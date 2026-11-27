#include "CircuitGridReadiness.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/App.h"
#include "PipelineStateCache.h"
#include "RHI.h"

bool FCircuitGridReadiness::Update(const AWheeledVehiclePawn* Car,const ACircuitField* Field)
{
    if(Ready)return true;
    if(!FApp::CanEverRender() || GUsingNullRHI){Ready=true;return true;}

    const double Now=FPlatformTime::Seconds();
    if(StartedAt<0)StartedAt=Now;
    WaitSeconds=Now-StartedAt;
    if(!Body.IsValid() && Car)Body=UCircuitBodyDamage::FindChassis(Car);
    const auto* Ground=Field ? Field->Ground.Get() : nullptr;

    // A completed material request alone does not mean its primitive has a proxy
    // or has appeared in the local view. The world renders beneath the opaque HUD.
    auto Submitted=[](const UStaticMeshComponent* Mesh) {
        return Mesh && Mesh->GetSceneProxy() && !Mesh->IsPSOPrecaching()
            && Mesh->GetLastRenderTimeOnScreen()>0.f;
    };
    BodyVisible=Submitted(Body.Get());
    GroundVisible=Submitted(Ground);
    // Once the two essential primitives have drawn, unrelated optional meshes
    // may continue warming in the background on slower CPUs.
    const bool QueueReady=WaitSeconds>=10. || PipelineStateCache::NumActivePrecacheRequests()==0;
    if(BodyVisible && GroundVisible && QueueReady){
        if(StableSince<0)StableSince=Now;
        ++StableFrames;
        Ready=StableFrames>=3 && Now-StableSince>=.35;
    }else{
        StableSince=-1;
        StableFrames=0;
    }
    // A minimized/occluded viewport may never receive an on-screen timestamp.
    // Only use this escape when both pieces have valid draw proxies.
    if(!Ready && WaitSeconds>=20. && Body.IsValid() && Ground &&
       Body->GetSceneProxy() && Ground->GetSceneProxy() && !Body->IsPSOPrecaching() && !Ground->IsPSOPrecaching()){
        Ready=true;
        UsedFallback=true;
    }
    return Ready;
}