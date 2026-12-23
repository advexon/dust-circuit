#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CircuitSoundscape.generated.h"

class UAudioComponent;
class USoundWave;

enum class ECircuitCue { Hit, Elimination, HullLow, LevelUp };
enum class ECircuitMusic { Silent, Briefing, Race };

UCLASS()
class UCircuitSoundscape : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    UCircuitSoundscape();
    void SetDistrict(int32 Venue);
    void Panel(bool Confirm);
    void Combat(ECircuitCue Cue,float Pitch=1.f);
    void SetMusic(ECircuitMusic State);
    void SetMusicVolume(float Volume);
    void MatchCues(const struct FCircuitRaceView& Race);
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
    UPROPERTY() TObjectPtr<USoundWave> GridTick;
    UPROPERTY() TObjectPtr<USoundWave> GridGo;
    UPROPERTY() TObjectPtr<USoundWave> StormWarning;
    UPROPERTY() TObjectPtr<USoundWave> Victory;
    UPROPERTY() TObjectPtr<USoundWave> Finish;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> CombatCues;
    int32 LastGridCount=4;
    int32 WarnedPhase=0;
    bool RaceStarted=false;
    bool ResultsPlayed=false;
    ECircuitMusic CurrentMusic=ECircuitMusic::Silent;
    float MusicVolume=.7f;
    int32 ActiveBed=INDEX_NONE;
};
