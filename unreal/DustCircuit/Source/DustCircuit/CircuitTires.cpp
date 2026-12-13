#include "CircuitRoyale.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "CircuitDriveAudio.h"
#include "CircuitRoadRoute.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "WheeledVehiclePawn.h"
#include "Components/SkeletalMeshComponent.h"

void ACircuitRoyale::SampleTires()
{
    // Scale each axle's authored tire setup. The lane in Whiteout is still packed snow.
    constexpr float Loose[] = {.82f,.66f,.89f,.77f,.81f,.79f,.85f,.90f};
    constexpr float Packed[] = {1.03f,.92f,1.06f,1.f,1.01f,1.00f,1.02f,1.08f};
    // Soft shoulders scrub forward speed even with the pedals released. Values are the
    // extra rolling resistance relative to the packed surface already modeled by Chaos.
    constexpr float LooseResistance[]={.038f,.054f,.030f,.045f,.039f,.041f,.035f,.018f};
    const float Dt=LastTireSample<0 ? .05f : Clock-LastTireSample;
    if(Dt<.05f) return;
    LastTireSample=Clock;
    const float Step=FMath::Min(.15f,Dt);
    const bool EmitWake=Clock>=NextWakeAt;
    if(EmitWake) { NextWakeAt=Clock+.12f; ++TireSamples; }
    TArray<FTireWake> Events;
    for (auto& Rig : Rigs)
    {
        if (!Rig.Alive()) continue;
        const auto* Car = Rig.Car.Get();
        auto* Move = Cast<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent());
        if (!Move || Move->Wheels.Num()!=Move->GetNumWheels()) continue;
        if (Rig.AppliedGrip.Num()!=Move->GetNumWheels()) Rig.AppliedGrip.Init(-1.f,Move->GetNumWheels());
        int Contacts=0;
        float GripSum=0, CoverageSum=0, WheelCoverage=0;
        const FVector Velocity=Car->GetVelocity();
        const float Speed=Velocity.Size2D();
        const float Handbrake=Move->GetHandbrakeInput() ? FMath::Clamp((Speed-300.f)/850.f,0.f,1.f) : 0.f;
        // Entry is deliberate; rubber regains lateral bite more slowly after release.
        Rig.RearSlide=FMath::Lerp(Rig.RearSlide,Handbrake,1.f-FMath::Exp(-Step*(Handbrake>Rig.RearSlide?8.f:4.5f)));
        double BestWheel=-DBL_MAX;
        bool Sliding=false;
        float SlipSum=0.f;
        FVector Origin=FVector::ZeroVector;
        for (int I=0; I<Move->GetNumWheels(); ++I)
        {
            const auto& Wheel=Move->GetWheelState(I);
            if (!Wheel.bInContact || !Move->Wheels[I]) continue;
            const float Coverage=FCircuitRoadPlanner::RoadCoverage(Venue,FVector2D(Wheel.ContactPoint));
            const FVector Local=Car->GetActorTransform().InverseTransformPositionNoScale(Wheel.ContactPoint);
            const float BaseGrip=FMath::Lerp(Loose[Venue],Packed[Venue],Coverage);
            const float Target=Local.X<0 && Move->Wheels[I]->bAffectedByHandbrake ? BaseGrip*(1.f-.52f*Rig.RearSlide) : BaseGrip;
            const float Grip=Rig.AppliedGrip[I]<0.f ? Target :
                FMath::Lerp(Rig.AppliedGrip[I],Target,1.f-FMath::Exp(-Step*12.f));
            if (FMath::Abs(Grip-Rig.AppliedGrip[I])>=.003f)
            {
                Move->SetWheelFrictionMultiplier(I,Move->Wheels[I]->FrictionForceMultiplier*Grip);
                Rig.AppliedGrip[I]=Grip;
            }
            ++Contacts;
            GripSum+=BaseGrip;
            CoverageSum+=Coverage;
            LowestGrip=FMath::Min(LowestGrip,Rig.AppliedGrip[I]);
            HighestGrip=FMath::Max(HighestGrip,Rig.AppliedGrip[I]);
            if (Coverage>=.65f) ++RoadContacts; else ++LooseContacts;
            // Prefer the trailing axle and alternate sides without relying on wheel array order.
            const double Score=-Local.X+((TireSamples%2) ? Local.Y : -Local.Y)*.45;
            if (Score>BestWheel) { BestWheel=Score; Origin=Wheel.ContactPoint; WheelCoverage=Coverage; }
            Sliding |= Wheel.bIsSkidding || Wheel.bIsSlipping;
            const float Side=Wheel.bIsSkidding ? FMath::Abs(Wheel.SkidMagnitude) : 0.f;
            const float Spin=Wheel.bIsSlipping ? FMath::Abs(Wheel.SlipMagnitude) : 0.f;
            const float WheelSlip=FMath::Clamp(FMath::Max(Side,Spin)/500.f,0.f,1.f);
            SlipSum+=FMath::Max(WheelSlip,Local.X<0.f ? Rig.RearSlide : 0.f);
        }
        if(Rig.BodyDamage.IsValid()) {
            const bool Reverse=Move->GetCurrentGear()<0;
            // In automatic reverse the brake pedal doubles as the throttle.
            const bool Slowing=Move->GetHandbrakeInput() || (Reverse
                ? Move->GetThrottleInput()>.08f : Move->GetBrakeInput()>.08f);
            Rig.BodyDamage->SetLampInputs(Slowing,Reverse);
        }
        if(Rig.DriveAudio.IsValid())
            Rig.DriveAudio->Sample(*Move,Venue,Speed,float(Contacts)/FMath::Max(1,Move->GetNumWheels()),
                Contacts?CoverageSum/Contacts:0.f,Contacts?SlipSum/Contacts:0.f);
        Rig.LooseDrag=0.f;
        if (!Contacts)
        {
            Rig.AirDescent=FMath::Max(Rig.AirDescent,float(-Velocity.Z));
            continue;
        }
        Rig.ContactGrip=GripSum/Contacts;
        const bool Landing=Rig.LastContactTime>=0 && Clock-Rig.LastContactTime>.26f && Rig.AirDescent>285;
        Rig.LastContactTime=Clock;
        const float LoadFraction=float(Contacts)/Move->GetNumWheels();
        Rig.LooseDrag=LooseResistance[Venue]*(1.f-CoverageSum/Contacts)*LoadFraction*
            FMath::Clamp((Speed-75.f)/200.f,0.f,1.f)*FMath::Abs(GetWorld()->GetGravityZ());
        if(Rig.LooseDrag>.1f){
            // A mass-independent velocity impulse integrates only grounded rolling losses.
            // Limit it to the current planar speed so it cannot push a parked car backward.
            Car->GetMesh()->AddImpulse(-Velocity.GetSafeNormal2D()*FMath::Min(Speed,Rig.LooseDrag*Step),NAME_None,true);
        }
        if(!EmitWake && !Landing) continue;
        float Strength=FMath::GetMappedRangeValueClamped(FVector2D(350,2450),FVector2D(0,.7),Speed)*(1.f-WheelCoverage);
        if (Sliding && Speed>170) Strength=FMath::Max(Strength,.45f+FMath::Min(.45f,Speed/5000.f));
        if (Landing) { Strength=FMath::Clamp(Rig.AirDescent/800.f,.55f,1.f); ++HardLandings; }
        Rig.AirDescent=0;
        if (Strength<.09f) continue;
        FTireWake& Wake=Events.AddDefaulted_GetRef();
        Wake.Position=Origin;
        Wake.Surface=(WheelCoverage>.7f && Venue!=1) ? 4 : (Venue<4?Venue:(Venue==7?2:0));
        Wake.Strength=FMath::RoundToInt(Strength*255);
        Wake.Landing=Landing;
    }
    if (Field && !Events.IsEmpty()) Field->TireWakes(Events);
    if (IsPlaytest() && !TookSurfaceShot && !ShowAtlas && Field->RenderedTireClouds>12 && Clock>3)
    {
        TestCapture(TEXT("tire-wake"));
        TookSurfaceShot=true;
    }
}
