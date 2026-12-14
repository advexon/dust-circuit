#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CircuitDriveAudio.generated.h"

class AWheeledVehiclePawn;
class UAudioComponent;
class UChaosWheeledVehicleMovementComponent;
class USoundAttenuation;
class USoundWave;

// The server samples Chaos once per tire update. Guests use the same powertrain
// and contact state as the host, even when their vehicle is a simulated proxy.
USTRUCT()
struct FCircuitDriveSoundState
{
    GENERATED_BODY()
    UPROPERTY() uint16 Rpm=1200;
    UPROPERTY() uint16 SpeedCm=0;
    UPROPERTY() int8 Gear=0;
    UPROPERTY() uint8 Throttle=0;
    UPROPERTY() uint8 Contact=0;
    UPROPERTY() uint8 Slip=0;
    UPROPERTY() uint8 HardSurface=0;
    UPROPERTY() bool Snow=false;
    UPROPERTY() bool Running=true;
};

UCLASS()
class UCircuitDriveAudio : public UActorComponent
{
    GENERATED_BODY()
public:
    UCircuitDriveAudio();
    static UCircuitDriveAudio* Install(AWheeledVehiclePawn* Car);
    void Sample(UChaosWheeledVehicleMovementComponent& Wheels,int32 Venue,float Speed,
        float Contact,float Coverage,float Slip);
    void StopDriving();
    void SetBoost(float Strength) { BoostDemand=Strength; }
    const FCircuitDriveSoundState& Powertrain() const { return State; }
    float LooseContact() const { return (State.Contact/255.f)*(State.Snow ? 1.f : 1.f-State.HardSurface/255.f); }
    float VoiceGain(int32 Index) const;
    float VoicePitch(int32 Index) const;
    bool IsVoicePlaying(int32 Index) const;
    int32 ShiftCount() const { return Shifts; }
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    enum EVoice { Idle, Load, SandRoll, SnowRoll, PavementRoll, SandSlide, SnowSlide, PavementSlide, Intake, VoiceCount };
    UPROPERTY(Replicated) FCircuitDriveSoundState State;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Clips;
    UPROPERTY() TObjectPtr<USoundWave> ShiftClip;
    UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
    UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Voices;
    float Gains[VoiceCount]{};
    float Pitches[VoiceCount]{};
    float Rpm=1200.f, LoadAmount=0.f, ShiftDip=0.f;
    float BoostDemand=0.f, Pressure=0.f;
    int32 LastForwardGear=0, Shifts=0;
    bool InRange=false;
    void MixVoice(EVoice Slot,float Volume,float Pitch,float Blend);
    void StopVoices();
};
