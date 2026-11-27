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
    UTextureRenderTarget2D* Portrait(double Now,bool Paused);
private:
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Rig;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BodyPanels;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Operator;
    UPROPERTY() TObjectPtr<class UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Floor;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Target;
    double Start=-1, LastFrame=-1;
    bool Checked=false, Lit=false;
};
