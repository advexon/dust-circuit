#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "CircuitHUD.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "WheeledVehiclePawn.h"

bool ACircuitDriver::BoostHeld() const
{
    return IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift) ||
        IsInputKeyDown(EKeys::Gamepad_LeftThumbstick);
}

float FCircuitRig::AddBoost(float Points)
{
    const float Before=BoostCharge;
    BoostCharge=FMath::Clamp(Before+Points,0.f,100.f);
    if(BoostCharge>=25.f) BoostLocked=false;
    return BoostCharge-Before;
}

// Only the authoritative game mode spends charge and changes physics.
// A guest sends the held input with its ordinary steering and pedal packet.
void ACircuitRoyale::UpdateBoost(FCircuitRig& Rig,float Dt)
{
    const bool WasActive=Rig.BoostActive;
    Rig.BoostActive=false;
    auto* Car=Rig.Car.Get();
    if(!Rig.Alive() || Stage!=ECircuitStage::Racing || Dt<=0.f) return;
    auto* DriveUnit=Cast<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent());
    if(!DriveUnit || DriveUnit->GetNumWheels()<2) return;
    const FVector Velocity=Car->GetVelocity();
    const FVector Forward=Car->GetActorForwardVector().GetSafeNormal2D();
    const float Ahead=FVector::DotProduct(Velocity,Forward);
    const float Speed=Velocity.Size2D();
    // Sample the actual contact flags for this step, even between surface
    // updates. A jump or rollover must cut the thrust immediately.
    int32 Grounded=0;
    for(int32 I=0;I<DriveUnit->GetNumWheels();++I)
        Grounded+=DriveUnit->GetWheelState(I).bInContact ? 1 : 0;
    const bool Rolling=Grounded>=2 && Car->GetActorUpVector().Z>.52 && Ahead>220.f;
    constexpr float Ceiling=3250.f;
    const bool CanPush=Rolling && DriveUnit->GetCurrentGear()>0 &&
        DriveUnit->GetThrottleInput()>.1f && DriveUnit->GetBrakeInput()<.12f &&
        !DriveUnit->GetHandbrakeInput() && Rig.RearSlide<.16f && Ahead>Speed*.78f && Speed<Ceiling;
    if(Rig.BoostRequest && !Rig.BoostLocked && Rig.BoostCharge>0.f && CanPush)
    {
        // A soft roll-off near the speed limit prevents a hard speed clamp.
        // The impulse lies in the road plane's horizontal projection so it
        // cannot launch a pitching buggy from a crest.
        constexpr float Drain=100.f/2.3f;
        const float Burn=FMath::Min(Rig.BoostCharge,Drain*Dt);
        const float Seconds=Burn/Drain;
        Rig.BoostRamp=FMath::Min(1.f,Rig.BoostRamp+Seconds*5.f);
        const float Load=FMath::Lerp(.65f,1.f,float(Grounded)/DriveUnit->GetNumWheels());
        const float Gain=FMath::Clamp((Ceiling-Speed)/620.f,0.f,1.f);
        const float Accel=740.f*Load*Gain*FMath::Lerp(.54f,1.f,Rig.BoostRamp);
        Car->GetMesh()->AddImpulse(Forward*FMath::Min(Accel*Seconds,Ceiling-Speed),NAME_None,true);
        if(!WasActive) ++Rig.BoostStarts;
        Rig.BoostActive=true;
        Rig.BoostSpent+=Burn;
        Rig.BoostSeconds+=Seconds;
        Rig.BoostCharge-=Burn;
        Rig.BoostLocked=Rig.BoostCharge<=0.f;
        Rig.BoostReadyAt=Clock+.75f;
        if(Field) Field->BoostWake(Car,Rig.BoostRamp);
        return;
    }

    Rig.BoostRamp=FMath::Max(0.f,Rig.BoostRamp-Dt*8.f);
    if(!Rolling || Rig.BoostCharge>=100.f) return;
    // Reward real sideways movement, not holding the parking brake at rest.
    const float Slip=FMath::Abs(FVector::DotProduct(Velocity,Car->GetActorRightVector()))/Speed;
    if(Speed>700.f && Rig.RearSlide>.16f && Slip>.12f && Ahead>.35f*Speed)
        Rig.BoostFromDrift+=Rig.AddBoost(Dt*24.f*FMath::Clamp(Slip*3.f,.4f,1.f));
    else if(Clock>=Rig.BoostReadyAt)
        Rig.BoostFromRoad+=Rig.AddBoost(8.f*Dt*FMath::Clamp(Ahead/950.f,.32f,1.f));
}
