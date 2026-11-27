#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CircuitTransitSound.generated.h"

class UAudioComponent;
class USoundWave;

UCLASS()
class UCircuitSoundscape : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    UCircuitSoundscape();
    void SetDistrict(int32 Venue);
    void Panel(bool Confirm);
    void BriefingMusic(bool InBriefing);
    void Footstep(const FVector& Position, bool Right, bool Running);
    void Door(bool Open);
    void Engine(AActor* Bus,float SpeedKmh,bool Interior,bool Occupied);
    virtual void Deinitialize() override;
private:
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Beds;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Cues;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> CurrentBed;
    UPROPERTY() TObjectPtr<USoundWave> CoachLoop;
    UPROPERTY() TObjectPtr<USoundWave> Theme;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Boots;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
    bool InMusicScreen=false;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Motor;
    TWeakObjectPtr<AActor> Emitter;
    float MotorPitch=1.f,MotorGain=.45f;
    int32 ActiveBed=INDEX_NONE;
};

namespace CircuitTransitSound
{
    void Door(UWorld* World,bool Open);
    void Engine(AActor* Bus,float SpeedKmh,bool Interior,bool Occupied);
}
