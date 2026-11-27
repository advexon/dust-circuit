#include "CircuitRoyale.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

void ACircuitRoyale::TickHandlingCheck(float Dt)
{
    // Four coasting runs on two surveyed, nearly flat Whiteout strips. Opposite
    // headings cancel grade. Two steering runs compare the rear axle with/without
    // the handbrake. The final drop checks that terrain drag stops in the air.
    if(HandlingCase==7) {
        auto Report=MakeShared<FJsonObject>();
        Report->SetArrayField(TEXT("trials"),HandlingTrials);
        FString Json;
        FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName);
        IFileManager::Get().MakeDirectory(*Dir,true);
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("handling.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto& Rig=Rigs[1];
    auto* Car=Rig.Car.Get();
    auto* Move=CastChecked<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent());
    const bool Snow=HandlingCase==1 || HandlingCase==3 || HandlingCase==6;
    const bool Turn=HandlingCase==4 || HandlingCase==5;
    const bool Handbrake=HandlingCase==5;
    const bool Air=HandlingCase==6;
    const int Direction=(HandlingCase==2 || HandlingCase==3)?-1:1;
    const FVector Heading=FVector(-.721065,.692868,0)*Direction;
    const FVector2D Strip=Snow?FVector2D(41981,56253):FVector2D(39764,53945);
    if(HandlingAge==0) {
        FVector Floor;
        if(!BareRoad(Strip-FVector2D(Heading)*1800.,Floor)) { FPlatformMisc::RequestExitWithStatus(false,1);return; }
        Move->SetSteeringInput(0);
        Move->SetThrottleInput(0);
        Move->SetUseAutomaticGears(false); Move->SetTargetGear(0,true);
        Car->SetActorLocationAndRotation(Floor+FVector(0,0,85),Heading.Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
        Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        Rig.RearSlide=0; Rig.AppliedGrip.Reset(); Rig.AirDescent=0; Rig.LastContactTime=-1;
        CoastEntry=PeakSideslip=PeakRearSlide=LastRearSlide=0; DragSum=0;
        MinFrontGrip=MinRearGrip=2.f;
    }
    const float Previous=HandlingAge;
    HandlingAge+=Dt; Clock+=Dt;
    Move->SetThrottleInput(0); Move->SetBrakeInput(HandlingAge<.74f?1.f:0.f);
    Move->SetSteeringInput(Turn && HandlingAge>1.15f && HandlingAge<1.9f?.82f:0.f);
    Move->SetHandbrakeInput(Handbrake && HandlingAge>1.2f && HandlingAge<1.86f);
    if(Previous<.75f && HandlingAge>=.75f) {
        if(Air) Car->SetActorLocation(Car->GetActorLocation()+FVector(0,0,600),false,nullptr,ETeleportType::TeleportPhysics);
        Car->GetMesh()->SetPhysicsLinearVelocity(Heading*1500.);
    }
    SampleTires();
    const float Speed=Car->GetVelocity().Size2D()*.036f;
    if(Previous<1.f && HandlingAge>=1.f) CoastEntry=Speed;
    if(HandlingAge>1.f) {
        DragSum+=Rig.LooseDrag*Dt;
        const auto Local=Car->GetActorTransform().InverseTransformVectorNoScale(Car->GetVelocity());
        if(Speed>7) PeakSideslip=FMath::Max(PeakSideslip,float(FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Local.Y,Local.X)))));
        PeakRearSlide=FMath::Max(PeakRearSlide,Rig.RearSlide);
        if(HandlingAge<1.86f) LastRearSlide=Rig.RearSlide;
        for(int I=0;I<Rig.AppliedGrip.Num();++I) {
            const auto& Wheel=Move->GetWheelState(I);
            if(!Wheel.bInContact || Rig.AppliedGrip[I]<0) continue;
            const auto Contact=Car->GetActorTransform().InverseTransformPositionNoScale(Wheel.ContactPoint);
            auto& MinGrip=Contact.X<0?MinRearGrip:MinFrontGrip;
            MinGrip=FMath::Min(MinGrip,Rig.AppliedGrip[I]);
        }
    }
    const float End=Air?1.45f:3.f;
    if(HandlingAge<End) return;
    auto Row=MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("surface"),Snow?TEXT("loose snow"):TEXT("packed lane"));
    Row->SetStringField(TEXT("maneuver"),Air?TEXT("airborne"):Handbrake?TEXT("handbrake turn"):Turn?TEXT("rolling turn"):TEXT("coast"));
    Row->SetNumberField(TEXT("direction"),Direction);
    Row->SetNumberField(TEXT("entryKmh"),CoastEntry);
    Row->SetNumberField(TEXT("exitKmh"),Speed);
    Row->SetNumberField(TEXT("coastSeconds"),HandlingAge-1.f);
    Row->SetNumberField(TEXT("meanRollingResistanceMps2"),.01*DragSum/(HandlingAge-1.f));
    Row->SetNumberField(TEXT("peakSideslipDegrees"),PeakSideslip);
    if(!Air){
        Row->SetNumberField(TEXT("minFrontGripScale"),MinFrontGrip);
        Row->SetNumberField(TEXT("minRearGripScale"),MinRearGrip);
    }
    Row->SetNumberField(TEXT("peakRearSlide"),PeakRearSlide);
    Row->SetNumberField(TEXT("releaseStartRearSlide"),LastRearSlide);
    Row->SetNumberField(TEXT("endRearSlide"),Rig.RearSlide);
    HandlingTrials.Add(MakeShared<FJsonValueObject>(Row));
    ++HandlingCase; HandlingAge=0;
}
