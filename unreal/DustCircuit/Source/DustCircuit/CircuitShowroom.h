#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CircuitShowroom.generated.h"

class UTextureRenderTarget2D;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class ACircuitShowroom : public AActor
{
    GENERATED_BODY()
public:
    ACircuitShowroom();
    static bool Baking();
    bool IsShowingLivery(int32 Index) const { return Lit && PaintedLivery==Index && CapturesSinceSelection>=2; }
    UTextureRenderTarget2D* Portrait(double Now,bool Paused,int32 Livery);
private:
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Rig;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Chassis;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BodyPanels;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Floor;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Target;
    double Start=-1, LastFrame=-1;
    int32 PaintedLivery=INDEX_NONE;
    int32 CapturesSinceSelection=0;
    double NextRead=0;
#if WITH_EDITOR
    int32 BakeIndex=0;
#endif
    bool Checked=false, Lit=false;
};
