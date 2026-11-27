#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Character.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleWheel.h"
#include "CircuitTransit.generated.h"

class ACircuitRoyale;
class UCameraComponent;
class USpringArmComponent;
class UBoxComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class UCircuitRouteCard;
struct FHitResult;

UCLASS()
class UCoachFrontTire : public UChaosVehicleWheel {
    GENERATED_BODY()
public:
    UCoachFrontTire();
};
UCLASS()
class UCoachRearTire : public UCoachFrontTire {
    GENERATED_BODY()
public:
    UCoachRearTire();
};

UCLASS()
class ACircuitTransitBus : public AWheeledVehiclePawn {
    GENERATED_BODY()
public:
    ACircuitTransitBus();
    virtual void PostInitializeComponents() override;
    virtual void Tick(float Dt) override;
    void SetDrive(float Gas,float Brake,float Steering);
    void ToggleDoor();
    void ToggleView();
    void SetOperatorVisible(bool Occupied);
    float Speed() const;
    void OrbitCamera(float YawDelta,float PitchDelta);
    class UTextureRenderTarget2D* Mirror() const { return RearView.Get(); }
    FVector Entry() const;
    FVector BoardingGround() const;
    void RecordWheelContacts(const TCHAR* Stage) const;
    void SetContactSurface(UPrimitiveComponent* Terrain){ContactSurface=Terrain;}
    bool DoorOpen=false, Interior=false, Wipers=false, Headlamps=false, LeftSignal=false, RightSignal=false, Occupied=false;
    float DoorFraction=0, WheelTravel=0;
private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> OperatorMesh;
    UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<UCameraComponent> Chase;
    UPROPERTY() TObjectPtr<UCameraComponent> Cab;
    UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Lamps;
    UPROPERTY() TObjectPtr<class UPointLightComponent> CabinLight;
    UPROPERTY() TObjectPtr<UAnimSequence> Sit;
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> MirrorCamera;
    UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> RearView;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> SignalLights;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> BrakeLights;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> ContactShadows;
    TWeakObjectPtr<UPrimitiveComponent> ContactSurface;
    float ContactUpdateAt=0;
    void UpdateContactShadows();
    float MirrorAt=0,OrbitYaw=0,OrbitPitch=-14,BrakeDemand=0,ThrottleDemand=0;
    float Steering=0,LampCycle=0,WheelAngle=0;
};

UCLASS()
class ACircuitTransitOperator : public ACharacter {
    GENERATED_BODY()
public:
    ACircuitTransitOperator();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    void SetVisibleOnFoot(bool Value);
    bool ClimbingSteps=false;
private:
    UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> Run;
    UPROPERTY() TObjectPtr<UAnimSequence> JumpAnim;
    UPROPERTY() TObjectPtr<UAnimSequence> LandAnim;
    UPROPERTY() TObjectPtr<UAnimSequence> LookAnim;
    UPROPERTY() TObjectPtr<UAnimSequence> Motion;
    float IdleTime=0,LandTime=0;
    bool WasAirborne=false;
};

UCLASS()
class UCircuitTransitSession : public UGameInstanceSubsystem {
    GENERATED_BODY()
public:
    bool Dispatched=false,CompletedTest=false,Success=false;
    float MenuSeconds=0;
    FString Report;
};

UCLASS()
class ACircuitTransit : public AGameModeBase {
    GENERATED_BODY()
public:
    ACircuitTransit();
    static void Open(ACircuitRoyale& Menu);
    static bool CheckMenu(ACircuitRoyale& Menu);
    virtual void Tick(float Dt) override;
    virtual void BeginPlay() override;
    void ReturnToBriefing();
    FString StopName() const;
    FString Prompt() const;
    float Distance() const;
    UPROPERTY() TObjectPtr<ACircuitTransitBus> Bus;
    UPROPERTY() TObjectPtr<ACircuitTransitOperator> Operator;
    TArray<FVector> Stops;
    int32 Stop=0;
    bool OnFoot=true,Finished=false;
    float Dwell=0;
private:
    bool Setup();
    void BoardOrExit();
    void SampleControls(float Dt);
    void RunCheck(float Dt);
    void Capture(const TCHAR* Name);
    void SavePixels(int32 W,int32 H,const TArray<FColor>& Pixels);
    void FinishCheck(bool Passed);
    FString PendingShot;
    float StepThrough=0;
    bool GettingOn=false;
    FVector StepFrom=FVector::ZeroVector,StepTo=FVector::ZeroVector;
    void AdvanceBoarding(float Dt);
    float Age=0,StepAge=0,PeakSpeed=0,FootTravel=0,StartTime=0;
    float StepTravelCm=0.f;
    bool RightFoot=false;
    int32 CheckStep=0,SeenStops=0,DoorsOpened=0,CameraSwaps=0,Boardings=0,Exits=0;
    FVector LastFoot=FVector::ZeroVector,RouteForward=FVector::ForwardVector;
    bool IsTest=false,Film=false,Leaving=false;
};

UCLASS()
class ACircuitTransitHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    UPROPERTY() TObjectPtr<UCircuitRouteCard> Card;
};
