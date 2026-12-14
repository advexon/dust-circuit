#include "CircuitDriveAudio.h"
#include "Camera/PlayerCameraManager.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "WheeledVehiclePawn.h"

namespace
{
constexpr float ListenRadius=5200.f;
uint8 PackUnit(float Value)
{
    return uint8(FMath::RoundToInt(FMath::Clamp(Value,0.f,1.f)*255.f));
}
}

UCircuitDriveAudio::UCircuitDriveAudio()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
    PrimaryComponentTick.TickInterval=1.f/30.f;
    const TCHAR* Names[]={TEXT("S_EngineIdle"),TEXT("S_EngineLoad"),TEXT("S_TireSandRoll"),TEXT("S_TireSnowRoll"),
        TEXT("S_TirePavementRoll"),TEXT("S_TireSandSlide"),TEXT("S_TireSnowSlide"),TEXT("S_TirePavementSlide")};
    static_assert(UE_ARRAY_COUNT(Names)==Intake);
    for(const auto* Name:Names){
        const FString Path=FString(TEXT("/Game/DustCircuit/DrivingAudio/"))+Name;
        ConstructorHelpers::FObjectFinder<USoundWave> Clip(*Path);
        Clips.Add(Clip.Object);
    }
    // Reuse this seamless broadband noise bed through a separate bandpass.
    Clips.Add(Clips[SandSlide].Get());
    static ConstructorHelpers::FObjectFinder<USoundWave> Shift(TEXT("/Game/DustCircuit/DrivingAudio/S_EngineShift"));
    ShiftClip=Shift.Object;
    Attenuation=CreateDefaultSubobject<USoundAttenuation>(TEXT("BuggyAttenuation"));
    Attenuation->Attenuation.bSpatialize=true;
    Attenuation->Attenuation.AttenuationShapeExtents=FVector(1050,0,0);
    Attenuation->Attenuation.FalloffDistance=ListenRadius-1050.f;
    Voices.SetNum(VoiceCount);
}

UCircuitDriveAudio* UCircuitDriveAudio::Install(AWheeledVehiclePawn* Car)
{
    if(auto* Existing=Car->FindComponentByClass<UCircuitDriveAudio>()) return Existing;
    auto* Audio=NewObject<UCircuitDriveAudio>(Car);
    Car->AddInstanceComponent(Audio);
    Audio->RegisterComponent();
    return Audio;
}

void UCircuitDriveAudio::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCircuitDriveAudio,State);
}

void UCircuitDriveAudio::Sample(UChaosWheeledVehicleMovementComponent& Wheels,int32 Venue,float Speed,
    float Contact,float Coverage,float Slip)
{
    State.Rpm=uint16(FMath::Clamp(FMath::RoundToInt(Wheels.GetEngineRotationSpeed()),0,65535));
    State.SpeedCm=uint16(FMath::Clamp(FMath::RoundToInt(Speed),0,65535));
    State.Gear=int8(FMath::Clamp(Wheels.GetCurrentGear(),-1,100));
    const float Pedal=State.Gear<0 ? FMath::Max(Wheels.GetBrakeInput(),Wheels.GetThrottleInput()) : Wheels.GetThrottleInput();
    State.Throttle=PackUnit(Pedal);
    State.Contact=PackUnit(Contact);
    State.Slip=PackUnit(Slip);
    State.Snow=Venue==1;
    // Whiteout has packed and loose snow. Tidebreak is industrial asphalt. Pavel's
    // sealed track gives way to a loose verge; the other districts have granular trails.
    float Hard=.35f*Coverage;
    if(Venue==2) Hard=.90f+.10f*Coverage;
    if(Venue==7) Hard=Coverage;
    State.HardSurface=PackUnit(Hard);
}

void UCircuitDriveAudio::StopVoices()
{
    for(int32 I=0;I<Voices.Num();++I){
        if(Voices[I] && Voices[I]->IsPlaying()) Voices[I]->Stop();
        Gains[I]=0.f;
    }
    InRange=false;
    LastForwardGear=0;
    ShiftDip=0.f;
    Pressure=0.f;
    BoostDemand=0.f;
}

void UCircuitDriveAudio::StopDriving()
{
    State.Running=false;
    StopVoices();
    SetComponentTickEnabled(false);
}

void UCircuitDriveAudio::EndPlay(const EEndPlayReason::Type Reason)
{
    StopVoices();
    for(auto& Voice:Voices) if(Voice){Voice->DestroyComponent();Voice=nullptr;}
    Super::EndPlay(Reason);
}

void UCircuitDriveAudio::MixVoice(EVoice Slot,float Volume,float Pitch,float Blend)
{
    float& Gain=Gains[Slot];
    Gain=FMath::Lerp(Gain,Volume,Blend);
    Pitches[Slot]=Pitch;
    auto& Voice=Voices[Slot];
    if(Gain<.004f){
        if(Voice && Voice->IsPlaying()) Voice->Stop();
        return;
    }
    if(!Clips[Slot]) return;
    if(!Voice){
        Voice=NewObject<UAudioComponent>(GetOwner());
        Voice->bAutoActivate=false;
        Voice->bAutoDestroy=false;
        Voice->bStopWhenOwnerDestroyed=true;
        Voice->SetupAttachment(GetOwner()->GetRootComponent());
        Voice->SetRelativeLocation(Slot<=Load || Slot==Intake ? FVector(-70,0,68) : FVector(0,0,25));
        Voice->AttenuationSettings=Attenuation;
        Voice->SetSound(Clips[Slot]);
        Voice->RegisterComponent();
        if(Slot==Intake){
            Voice->SetHighPassFilterEnabled(true);
            Voice->SetHighPassFilterFrequency(720.f);
            Voice->SetLowPassFilterEnabled(true);
            Voice->SetLowPassFilterFrequency(4850.f);
        }
    }
    Voice->SetVolumeMultiplier(Gain);
    Voice->SetPitchMultiplier(Pitch);
    if(!Voice->IsPlaying()){
        // Offset each vehicle's loop so nearby idling engines do not all fire in phase.
        const float Phase=(GetTypeHash(GetOwner()->GetUniqueID()*2654435761u+uint32(Slot)*97u)&1023u)/1024.f;
        Voice->Play(Phase*Clips[Slot]->Duration);
    }
}

void UCircuitDriveAudio::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    if(GetNetMode()==NM_DedicatedServer){SetComponentTickEnabled(false);return;}
    if(!State.Running){StopVoices();SetComponentTickEnabled(false);return;}
    const auto* Player=GetWorld()->GetFirstPlayerController();
    if(!Player || !Player->PlayerCameraManager) return;
    const bool Focused=Player->GetViewTarget()==GetOwner();
    const float DistanceLimit=InRange ? ListenRadius+200.f : ListenRadius;
    const bool Audible=Focused || FVector::DistSquared(GetOwner()->GetActorLocation(),Player->PlayerCameraManager->GetCameraLocation())<FMath::Square(DistanceLimit);
    if(!Audible){
        if(InRange) StopVoices();
        return;
    }
    const float TargetRpm=FMath::Max(900.f,float(State.Rpm));
    if(!InRange){Rpm=TargetRpm;LastForwardGear=State.Gear;InRange=true;}
    const float Blend=1.f-FMath::Exp(-Dt*12.f);
    const float Perspective=Focused?1.f:.38f;
    if(State.Gear>0 && LastForwardGear>0 && State.Gear!=LastForwardGear){
        ++Shifts;
        ShiftDip=1.f;
        if(ShiftClip) UGameplayStatics::PlaySoundAtLocation(this,ShiftClip,GetOwner()->GetActorLocation(),
            FRotator::ZeroRotator,Perspective*.34f,State.Gear>LastForwardGear?1.f:.87f,0,Attenuation);
    }
    // Chaos briefly selects neutral while the clutch is disengaged.
    if(State.Gear!=0) LastForwardGear=State.Gear;
    ShiftDip=FMath::Max(0.f,ShiftDip-Dt/.19f);
    Rpm=FMath::Lerp(Rpm,TargetRpm,1.f-FMath::Exp(-Dt*16.f));
    LoadAmount=FMath::Lerp(LoadAmount,State.Throttle/255.f,Blend);
    const float LoadBand=FMath::SmoothStep(1250.f,2550.f,Rpm);
    const float Torque=1.f-.43f*ShiftDip;
    // Build pressure with the engine. When the driver lifts, let the intake
    // vent briefly while the engine note drops back towards its measured RPM.
    Pressure=FMath::Lerp(Pressure,BoostDemand,1.f-FMath::Exp(-Dt*(BoostDemand>Pressure?7.f:10.f)));
    const float Vent=FMath::Max(0.f,Pressure-BoostDemand);
    const float Flow=FMath::Clamp(State.SpeedCm/3200.f,0.f,1.f);
    MixVoice(Intake,Perspective*(.28f*Pressure+.34f*Vent),
        .65f+.45f*Pressure+.26f*Flow+.22f*Vent,Blend);
    MixVoice(Idle,Perspective*(.43f+.13f*LoadAmount)*FMath::Sqrt(1.f-LoadBand)*Torque,
        FMath::Clamp(Rpm/1200.f,.60f,2.25f),Blend);
    MixVoice(Load,Perspective*(.32f+.45f*LoadAmount+.12f*Pressure)*FMath::Sqrt(LoadBand)*Torque,
        FMath::Clamp(Rpm/3600.f,.35f,1.85f)*(1.f+.085f*Pressure),Blend);
    const float Speed=State.SpeedCm*.036f;
    const float Rolling=FMath::Sqrt(FMath::Clamp((Speed-1.f)/53.f,0.f,1.f))*(State.Contact/255.f);
    const float Slip=State.Slip/255.f;
    const float Hard=State.HardSurface/255.f;
    const float Materials[]={State.Snow?0.f:1.f-Hard,State.Snow?1.f:0.f,State.Snow?0.f:Hard};
    const float RoadPitch=FMath::Clamp(.76f+Speed*.0054f,.77f,1.25f);
    for(int32 I=0;I<3;++I){
        const float Base=Perspective*Rolling*FMath::Sqrt(Materials[I]);
        MixVoice(EVoice(SandRoll+I),Base*.45f*(1.f-.52f*Slip),RoadPitch,Blend);
        MixVoice(EVoice(SandSlide+I),Base*.55f*Slip,.90f+.19f*Slip,Blend);
    }
}

float UCircuitDriveAudio::VoiceGain(int32 Index) const { return Voices.IsValidIndex(Index)?Gains[Index]:0.f; }
float UCircuitDriveAudio::VoicePitch(int32 Index) const { return Voices.IsValidIndex(Index)?Pitches[Index]:0.f; }
bool UCircuitDriveAudio::IsVoicePlaying(int32 Index) const { return Voices.IsValidIndex(Index) && Voices[Index] && Voices[Index]->IsPlaying(); }
