#include "CircuitSoundscape.h"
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

void UCircuitSoundscape::Deinitialize()
{
    if(Music) Music->Stop();
    Music=nullptr;
    if(CurrentBed) CurrentBed->Stop();
    CurrentBed=nullptr;
    Super::Deinitialize();
}
