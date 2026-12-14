#include "CircuitRoyale.h"
#include "CircuitHUD.h"
#include "CircuitDriveAudio.h"
#include "CircuitField.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

// Repeat the same rolling start on Tidebreak's long freight road. Compare
// throttle alone, a keyboard burst, an empty tank recovery and a drift.
void ACircuitRoyale::TickBoostCheck(float Dt)
{
    if(HandlingCase==4)
    {
        if(!PendingCaptures.IsEmpty()) return;
        const auto Output=MakeShared<FJsonObject>();
        Output->SetArrayField(TEXT("trials"),HandlingTrials);
        Output->SetNumberField(TEXT("jetFrames"),Field->RenderedBoostFrames);
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName);
        IFileManager::Get().MakeDirectory(*Dir,true);
        FString Json;
        FJsonSerializer::Serialize(Output,TJsonWriterFactory<>::Create(&Json));
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("boost.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto& R=Rigs[0];
    auto* Car=R.Car.Get();
    auto* Move=CastChecked<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent());
    auto* PC=CastChecked<ACircuitDriver>(GetWorld()->GetFirstPlayerController());
    const bool Keys=HandlingCase==1, Pad=HandlingCase==2, Drift=HandlingCase==3;
    const FVector2D Axis=FVector2D(-65100,-41000).GetSafeNormal();
    const FVector Heading(Axis,0.);
    if(HandlingAge==0)
    {
        FVector Start;
        if(Venue!=2 || !BareRoad(FVector2D(4500,-3500)+Axis*12500.,Start))
        {
            FPlatformMisc::RequestExitWithStatus(false,2);
            return;
        }
        Car->SetActorLocationAndRotation(Start+FVector(0,0,80),Heading.Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
        Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        Move->SetUseAutomaticGears(true);
        Move->SetTargetGear(1,true);
        R.BoostActive=R.BoostLocked=false;
        R.BoostCharge=Pad?25.f:Drift?40.f:100.f;
        R.BoostRamp=R.BoostReadyAt=R.BoostSpent=R.BoostSeconds=R.BoostFromRoad=R.BoostFromDrift=0.f;
        R.BoostStarts=0;
        R.RearSlide=0.f;
        R.RecentContacts.Reset();
        auto Row=MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("control"),Keys?TEXT("Shift"):Pad?TEXT("L3"):Drift?TEXT("drift"):TEXT("throttle"));
        Row->SetNumberField(TEXT("startingCharge"),R.BoostCharge);
        Row->SetBoolField(TEXT("lockedAtEmpty"),false);
        Row->SetBoolField(TEXT("pushedWithHandbrake"),false);
        Row->SetNumberField(TEXT("peakIntake"),0);
        HandlingTrials.Add(MakeShared<FJsonValueObject>(Row));
    }
    auto Row=HandlingTrials.Last()->AsObject();
    const float Prev=HandlingAge;
    HandlingAge+=Dt;
    Clock+=Dt;
    const auto Crossed=[&](float T){return Prev<T && HandlingAge>=T;};
    const bool Brake=Drift && HandlingAge>1.5f && HandlingAge<2.25f;
    if(Crossed(.75f)) Car->GetMesh()->SetPhysicsLinearVelocity(Heading*(Drift?1650.:840.));
    SetTestKey(EKeys::W,HandlingAge>=.75f);
    SetTestKey(EKeys::LeftShift,(Keys && HandlingAge>=.75f && HandlingAge<3.4f) || Brake);
    if(Pad && (Crossed(.75f) || Crossed(1.68f)))
    {
        const bool Pressed=HandlingAge<1.68f;
        PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftThumbstick,Pressed?IE_Pressed:IE_Released,Pressed?1.:0.,true));
    }
    Move->SetHandbrakeInput(HandlingAge<.75f || Brake);
    const float Error=FMath::FindDeltaAngleDegrees(Car->GetActorRotation().Yaw,Heading.Rotation().Yaw);
    Move->SetSteeringInput(Brake?.79f:FMath::Clamp(Error*.034f,-.35f,.35f));
    SampleTires();
    R.BoostRequest=PC->BoostHeld();
    const float BeforePush=R.BoostCharge;
    UpdateBoost(R,Dt);
    if(R.BoostActive && !Row->HasField(TEXT("chargeAtActivation")))
        Row->SetNumberField(TEXT("chargeAtActivation"),BeforePush);
    if(Brake && R.BoostActive) Row->SetBoolField(TEXT("pushedWithHandbrake"),true);
    if(R.BoostLocked) Row->SetBoolField(TEXT("lockedAtEmpty"),true);
    if(R.DriveAudio.IsValid())
        Row->SetNumberField(TEXT("peakIntake"),FMath::Max(Row->GetNumberField(TEXT("peakIntake")),double(R.DriveAudio->VoiceGain(8))));
    if(Crossed(1.96f)) Row->SetNumberField(TEXT("speedKmh"),Car->GetVelocity().Size2D()*.036);
    if(Keys && Crossed(1.85f)) TestCapture(TEXT("boosting"));
    if(Pad && Crossed(1.62f)) TestCapture(TEXT("recharge"));
    if(Drift && Crossed(2.1f)) TestCapture(TEXT("drift"));
    if(HandlingAge<(Pad?5.8f:Drift?2.9f:3.75f)) return;
    SetTestKey(EKeys::W,false);
    SetTestKey(EKeys::LeftShift,false);
    Row->SetNumberField(TEXT("boostSeconds"),R.BoostSeconds);
    Row->SetNumberField(TEXT("spent"),R.BoostSpent);
    Row->SetNumberField(TEXT("fromRoad"),R.BoostFromRoad);
    Row->SetNumberField(TEXT("fromDrift"),R.BoostFromDrift);
    Row->SetNumberField(TEXT("endCharge"),R.BoostCharge);
    Row->SetBoolField(TEXT("endLocked"),R.BoostLocked);
    Row->SetBoolField(TEXT("endActive"),R.BoostActive);
    HandlingAge=0;
    ++HandlingCase;
}
