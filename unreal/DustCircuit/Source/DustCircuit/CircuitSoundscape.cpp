#include "CircuitSoundscape.h"
#include "CircuitRaceView.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

UCircuitSoundscape::UCircuitSoundscape()
{
    static ConstructorHelpers::FObjectFinder<USoundWave> Score(TEXT("/Game/DustCircuit/Soundscape/S_DispatchTheme"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Select(TEXT("/Game/DustCircuit/Soundscape/S_Select"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Confirm(TEXT("/Game/DustCircuit/Soundscape/S_Confirm"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Track(TEXT("/Game/DustCircuit/RaceAudio/S_DarknessRoad"));
    static ConstructorHelpers::FObjectFinder<USoundWave> TickSound(TEXT("/Game/DustCircuit/Soundscape/S_GridTick"));
    static ConstructorHelpers::FObjectFinder<USoundWave> GoSound(TEXT("/Game/DustCircuit/Soundscape/S_GridGo"));
    static ConstructorHelpers::FObjectFinder<USoundWave> WarningSound(TEXT("/Game/DustCircuit/Soundscape/S_StormWarning"));
    static ConstructorHelpers::FObjectFinder<USoundWave> WinSound(TEXT("/Game/DustCircuit/Soundscape/S_Victory"));
    static ConstructorHelpers::FObjectFinder<USoundWave> FinishSound(TEXT("/Game/DustCircuit/Soundscape/S_Finish"));
    // Ordered as ECircuitCue.
    for(const TCHAR* Name : {TEXT("S_HitConfirm"),TEXT("S_Elimination"),TEXT("S_HullLow"),TEXT("S_LevelUp")}){
        ConstructorHelpers::FObjectFinder<USoundWave> Cue(*(FString(TEXT("/Game/DustCircuit/Soundscape/"))+Name));
        CombatCues.Add(Cue.Object);
    }
    GridTick=TickSound.Object;
    GridGo=GoSound.Object;
    StormWarning=WarningSound.Object;
    Victory=WinSound.Object;
    Finish=FinishSound.Object;
    RaceTrack=Track.Object;
    Theme=Score.Object;
    SelectCue=Select.Object;
    ConfirmCue=Confirm.Object;
    for(const TCHAR* Name : {TEXT("S_CinderAir"),TEXT("S_RelayWind"),TEXT("S_PortAir")}){
        const FString Path=FString(TEXT("/Game/DustCircuit/Soundscape/"))+Name;
        ConstructorHelpers::FObjectFinder<USoundWave> Bed(*Path);
        Beds.Add(Bed.Object);
    }
}

void UCircuitSoundscape::SetDistrict(int32 Venue)
{
    const int32 Bed=Venue==1 || Venue==5?1:Venue==2?2:0;
    if(Bed==ActiveBed || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    ActiveBed=Bed;
    if(CurrentBed) CurrentBed->FadeOut(.65f,0.f);
    CurrentBed=nullptr;
    if(!Beds.IsValidIndex(Bed) || !Beds[Bed]) return;
    CurrentBed=UGameplayStatics::CreateSound2D(GetWorld(),Beds[Bed],1.f,1.f,0,nullptr,false,true);
    if(CurrentBed) CurrentBed->FadeIn(.8f,.21f);
}

void UCircuitSoundscape::SetMusic(ECircuitMusic State)
{
    if(State==CurrentMusic || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    CurrentMusic=State;
    if(Music){ Music->FadeOut(.48f,0.f); Music=nullptr; }
    StartMusic();
}

void UCircuitSoundscape::StartMusic()
{
    USoundWave* Track=CurrentMusic==ECircuitMusic::Briefing ? Theme.Get() :
        CurrentMusic==ECircuitMusic::Race ? RaceTrack.Get() : nullptr;
    if(Track && MusicVolume>0.f){
        Music=UGameplayStatics::CreateSound2D(GetWorld(),Track,MusicVolume,1.f,0,nullptr,false,true);
        if(Music) Music->FadeIn(1.1f,CurrentMusic==ECircuitMusic::Race ? .20f : .27f);
    }
}

void UCircuitSoundscape::SetMusicVolume(float Volume)
{
    MusicVolume=FMath::Clamp(Volume,0.f,1.f);
    if(Music && MusicVolume==0.f){ Music->Stop(); Music=nullptr; }
    else if(Music) Music->SetVolumeMultiplier(MusicVolume);
    else StartMusic();
}

void UCircuitSoundscape::Panel(bool Confirm)
{
    USoundWave* Cue=Confirm ? ConfirmCue.Get() : SelectCue.Get();
    if(!Cue) return;
    if(Confirm) UGameplayStatics::SpawnSound2D(GetWorld(),Cue,.33f,1.f,0.f,nullptr,true,true);
    else UGameplayStatics::PlaySound2D(GetWorld(),Cue,.33f);
}

void UCircuitSoundscape::Combat(ECircuitCue Cue,float Pitch)
{
    const int32 Index=int32(Cue);
    if(!CombatCues.IsValidIndex(Index) || !CombatCues[Index]) return;
    constexpr float Gains[]={.20f,.40f,.34f,.42f};
    UGameplayStatics::PlaySound2D(GetWorld(),CombatCues[Index],Gains[Index],Pitch);
}

void UCircuitSoundscape::MatchCues(const FCircuitRaceView& Race)
{
    // One world per match. Sample the replicated clock so a pause, late join
    // or dropped frame never replays earlier lights or a completed phase.
    auto Play=[&](USoundWave* Cue,float Gain,float Pitch=1.f) {
        if(!Cue) return;
        UGameplayStatics::PlaySound2D(GetWorld(),Cue,Gain,Pitch);
        UE_LOG(LogTemp,Verbose,TEXT("Race cue %s at %.2f, phase %d (%.2f left), grid %.2f"),
            *Cue->GetName(),Race.Clock,Race.Zone.Phase,Race.Zone.Seconds,Race.Countdown);
    };
    if(Race.Stage==ECircuitStage::Countdown) {
        const int32 Count=FMath::CeilToInt(Race.Countdown);
        if(Count>0 && Count<LastGridCount) {
            LastGridCount=Count;
            Play(GridTick,.38f,1.f+.025f*(3-Count));
        }
    } else if(Race.Stage==ECircuitStage::Racing) {
        if(!RaceStarted) {
            RaceStarted=true;
            if(Race.Clock<.85f) Play(GridGo,.52f);
        }
        const auto& Zone=Race.Zone;
        if(!Zone.Closing && Zone.Seconds>0.f && Zone.Seconds<=5.f && Zone.Phase>WarnedPhase) {
            WarnedPhase=Zone.Phase;
            Play(StormWarning,.31f);
        }
    } else if(Race.Stage==ECircuitStage::Results && !ResultsPlayed && Race.Rigs.IsValidIndex(Race.Winner)) {
        ResultsPlayed=true;
        const bool Won=Race.Allied(Race.LocalId,Race.Winner);
        Play(Won?Victory.Get():Finish.Get(),Won?.44f:.36f);
    }
}

void UCircuitSoundscape::Deinitialize()
{
    if(Music) Music->Stop();
    Music=nullptr;
    if(CurrentBed) CurrentBed->Stop();
    CurrentBed=nullptr;
    Super::Deinitialize();
}
