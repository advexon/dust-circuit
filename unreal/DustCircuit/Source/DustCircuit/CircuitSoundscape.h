#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CircuitSoundscape.generated.h"

class UAudioComponent;
class USoundWave;

enum class ECircuitMusic { Silent, Briefing, Race };

UCLASS()
class UCircuitSoundscape : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    UCircuitSoundscape();
    void SetDistrict(int32 Venue);
    void Panel(bool Confirm);
    void SetMusic(ECircuitMusic State);
    void SetMusicVolume(float Volume);
    virtual void Deinitialize() override;
private:
    void StartMusic();
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Beds;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> CurrentBed;
    UPROPERTY() TObjectPtr<USoundWave> Theme;
    UPROPERTY() TObjectPtr<USoundWave> RaceTrack;
    UPROPERTY() TObjectPtr<USoundWave> SelectCue;
    UPROPERTY() TObjectPtr<USoundWave> ConfirmCue;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
    ECircuitMusic CurrentMusic=ECircuitMusic::Silent;
    float MusicVolume=.7f;
    int32 ActiveBed=INDEX_NONE;
};
