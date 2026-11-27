#include "CircuitTransitSound.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

UCircuitSoundscape::UCircuitSoundscape()
{
    static ConstructorHelpers::FObjectFinder<USoundWave> EngineLoop(TEXT("/Game/DustCircuit/Soundscape/S_CoachEngine"));
    CoachLoop=EngineLoop.Object;
    static ConstructorHelpers::FObjectFinder<USoundWave> Score(TEXT("/Game/DustCircuit/Soundscape/S_DispatchTheme"));
    Theme=Score.Object;
    for(const TCHAR* Clip:{TEXT("/Game/DustCircuit/Soundscape/S_BootLeft"), TEXT("/Game/DustCircuit/Soundscape/S_BootRight")}){
        ConstructorHelpers::FObjectFinder<USoundWave> Foot(Clip);
        Boots.Add(Foot.Object);
    }
    for(const TCHAR* Name:{TEXT("S_CinderAir"),TEXT("S_RelayWind"),TEXT("S_PortAir"),TEXT("S_Select"),TEXT("S_Confirm"),TEXT("S_DoorOpen"),TEXT("S_DoorClose")}) {
        const FString Path=FString(TEXT("/Game/DustCircuit/Soundscape/"))+Name;
        ConstructorHelpers::FObjectFinder<USoundWave> Asset(*Path);
        if(Beds.Num()<3) Beds.Add(Asset.Object);
        else Cues.Add(Asset.Object);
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

void UCircuitSoundscape::BriefingMusic(bool InBriefing)
{
    if(InMusicScreen==InBriefing) return;
    InMusicScreen=InBriefing;
    if(Music){ Music->FadeOut(.48f,0.f); Music=nullptr; }
    if(InBriefing && Theme){
        Music=UGameplayStatics::CreateSound2D(GetWorld(),Theme,1.f,1.f,0,nullptr,false,true);
        if(Music) Music->FadeIn(1.1f,.19f);
    }
}

void UCircuitSoundscape::Footstep(const FVector& Position,bool Right,bool Running)
{
    const int32 Index=Right?1:0;
    if(Boots.IsValidIndex(Index) && Boots[Index])
        UGameplayStatics::PlaySoundAtLocation(GetWorld(),Boots[Index],Position,Running?.5f:.37f,Running?1.06f:1.f);
}

void UCircuitSoundscape::Panel(bool Confirm)
{
    const int32 Index=Confirm?1:0;
    if(!Cues.IsValidIndex(Index) || !Cues[Index]) return;
    if(Confirm) UGameplayStatics::SpawnSound2D(GetWorld(),Cues[Index],.33f,1.f,0.f,nullptr,true,true);
    else UGameplayStatics::PlaySound2D(GetWorld(),Cues[Index],.33f);
}

void UCircuitSoundscape::Door(bool Open)
{
    const int32 Index=Open?2:3;
    if(Cues.IsValidIndex(Index) && Cues[Index]) UGameplayStatics::PlaySound2D(GetWorld(),Cues[Index],.72f);
}

void UCircuitSoundscape::Engine(AActor* Bus,float SpeedKmh,bool Interior,bool Occupied)
{
    if(!Bus || !CoachLoop || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    if(!Motor || Emitter.Get()!=Bus){
        if(Motor) Motor->Stop();
        Emitter=Bus;
        Motor=NewObject<UAudioComponent>(Bus);
        Motor->bAutoActivate=false;
        Motor->bOverrideAttenuation=true;
        Motor->AttenuationOverrides.AttenuationShape=EAttenuationShape::Sphere;
        Motor->AttenuationOverrides.AttenuationShapeExtents=FVector(400,0,0);
        Motor->AttenuationOverrides.FalloffDistance=4500;
        Motor->SetupAttachment(Bus->GetRootComponent());
        Motor->SetRelativeLocation({200,0,50});
        Motor->SetSound(CoachLoop);
        Motor->SetVolumeMultiplier(.36f);
        Motor->RegisterComponent();
        Motor->Play();
    }
    const float Speed=FMath::Abs(SpeedKmh);
    const float Load=FMath::Clamp(Speed/44.f,0.f,1.f);
    const float Dt=GetWorld()->GetDeltaSeconds();
    const float DesiredPitch=1.f+Load*.68f;
    const float DesiredGain=(Occupied?.46f:.32f)+Load*.09f;
    MotorPitch=FMath::FInterpTo(MotorPitch,DesiredPitch,Dt,3.3f);
    MotorGain=FMath::FInterpTo(MotorGain,DesiredGain,Dt,3.f);
    Motor->SetPitchMultiplier(MotorPitch);
    Motor->SetVolumeMultiplier(MotorGain);
    Motor->SetLowPassFilterEnabled(Interior);
    if(Interior) Motor->SetLowPassFilterFrequency(1300.f);
}

void UCircuitSoundscape::Deinitialize()
{
    if(Music) Music->Stop();
    Music=nullptr;
    if(Motor) Motor->Stop();
    Motor=nullptr;
    if(CurrentBed) CurrentBed->Stop();
    CurrentBed=nullptr;
    Super::Deinitialize();
}

void CircuitTransitSound::Engine(AActor* Bus,float SpeedKmh,bool Interior,bool Occupied)
{
    if(Bus && Bus->GetWorld())
        if(auto* Sounds=Bus->GetWorld()->GetSubsystem<UCircuitSoundscape>()) Sounds->Engine(Bus,SpeedKmh,Interior,Occupied);
}

void CircuitTransitSound::Door(UWorld* World,bool Open)
{
    if(World)
        if(auto* Sounds=World->GetSubsystem<UCircuitSoundscape>()) Sounds->Door(Open);
}
