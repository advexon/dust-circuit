#include "CircuitMountainCamera.h"
#include "CircuitOnline.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "WheeledVehiclePawn.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarShadowLift(TEXT("dust.ShadowContrast"),.45f,
    TEXT("Local exposure contrast in shade. One leaves shade as lit; lower values open it up."));

bool ACircuitMountainCamera::SurveyHeight(const FVector& Point,double& Height) const
{
    auto* Surface=Terrain.Get();
    if(!Surface) return false;
    const auto& Bounds=Surface->Bounds;
    FHitResult Hit;
    const FVector Start(Point.X,Point.Y,Bounds.Origin.Z+Bounds.BoxExtent.Z+100.);
    const FVector End(Point.X,Point.Y,Bounds.Origin.Z-Bounds.BoxExtent.Z-100.);
    if(!Surface->LineTraceComponent(Hit,Start,End,FCollisionQueryParams(SCENE_QUERY_STAT(ChaseGround),true))) return false;
    Height=Hit.ImpactPoint.Z;
    return true;
}

void ACircuitMountainCamera::UpdateViewTargetInternal(FTViewTarget& Target,float Dt)
{
    Super::UpdateViewTargetInternal(Target,Dt);
    auto* Car=Cast<AWheeledVehiclePawn>(Target.Target);
    // A blend also evaluates the outgoing car. Only the incoming view owns input.
    if(!Car || Car!=GetViewTarget()) return;
    // Cabs, depots and undersides fall far below the sunlit ground. Open up
    // shade locally so sky, sun and the overall exposure stay as authored.
    auto& Film=Target.POV.PostProcessSettings;
    Film.bOverride_LocalExposureShadowContrastScale=true;
    Film.LocalExposureShadowContrastScale=CVarShadowLift.GetValueOnGameThread();
    if(Target.POV.PostProcessBlendWeight<=0.f) Target.POV.PostProcessBlendWeight=1.f;
    if(!CheckedLevel) {
        CheckedLevel=true;
        FString MapTestName;
        MeasureCamera=FParse::Param(FCommandLine::Get(),TEXT("CircuitGuestCheck")) ||
            FParse::Value(FCommandLine::Get(),TEXT("CircuitPlaytest="),MapTestName);
        const FString Map=GetWorld()->GetMapName();
        MountainLevel=Map.EndsWith(TEXT("Terrain001")) || Map.EndsWith(TEXT("Terrain002"));
        if(MountainLevel) {
            TArray<AActor*> Ground;
            UGameplayStatics::GetAllActorsWithTag(this,TEXT("PrimaryRoad"),Ground);
            if(!Ground.IsEmpty()) Terrain=Ground[0]->FindComponentByClass<UStaticMeshComponent>();
        }
    }
    if(Followed.Get()!=Car) {
        Followed=Car;
        BoostLens=SpeedLens=0.f;
        Rear.Reset();
        BonnetLens.Reset();
        LastRise=0.;
        LookPitch=AppliedPitch=0.;
        LookEnabled=false;
        TInlineComponentArray<UCameraComponent*> Cameras(Car);
        for(auto* Camera:Cameras) {
            const FString Name=Camera->GetName();
            if(Name.StartsWith(TEXT("BackCamera"))) Rear=Camera;
            else if(Name.StartsWith(TEXT("FrontCamera"))) BonnetLens=Camera;
        }
    }
    const bool Chase=Rear.IsValid() && Rear->IsActive();
    const bool Mountain=MountainLevel && Terrain.IsValid();
    if(Chase && Mountain) PlaceMountainCamera(Target,Car,Dt);
    else if(!Chase) {
        LastRise=0.;
        if(BonnetLens.IsValid() && BonnetLens->IsActive()) {
            // Sit ahead of the cage with the nose in the lower frame. Move
            // only the local view so guests never change a server-owned rig.
            Target.POV.Location=Car->GetActorTransform().TransformPosition(FVector(85.,0.,142.));
            if(Mountain) ++HoodSamples;
        }
    }
    ApplyMouseLook(Target.POV,Car,Chase);

    // A small reversible lens change only. Preserve the player's aim and
    // respect their camera motion setting, including on a spectated car.
    bool Accelerating=false;
    if(const auto* Race=GetWorld()->GetAuthGameMode<ACircuitRoyale>()){
        if(const auto* Rig=Race->Rigs.FindByPredicate([Car](const FCircuitRig& R){return R.Car.Get()==Car;}))
            Accelerating=Rig->BoostActive;
    } else if(const auto* State=GetWorld()->GetGameState<ACircuitOnlineState>()){
        if(const auto* Rig=State->Drivers.FindByPredicate([Car](const FOnlineRig& R){return R.Car.Get()==Car;}))
            Accelerating=(Rig->Boost&FOnlineRig::Active)!=0;
    }
    BoostLens=FMath::FInterpTo(BoostLens,Accelerating?1.f:0.f,Dt,Accelerating?5.f:3.6f);
    if(const auto* Driver=Cast<ACircuitDriver>(GetOwningPlayerController()))
    {
        // The lens widens gently with road speed so pace is felt without reading the dial.
        const float Pace=FMath::GetMappedRangeValueClamped(FVector2f(1100.f,3600.f),FVector2f(0.f,1.f),float(Car->GetVelocity().Size2D()));
        SpeedLens=FMath::FInterpTo(SpeedLens,Pace,Dt,1.8f);
        Target.POV.FOV+=((Chase?4.f:2.f)*BoostLens+(Chase?5.f:3.f)*SpeedLens)*Driver->ImpactScale();
        Target.POV.FOV=FMath::Clamp(Target.POV.FOV+Driver->FieldOfViewOffset(),50.f,125.f);
    }

    if(!MeasureCamera || !Mountain || !Chase) return;
    const FVector CameraPos=Target.POV.Location;
    double GroundZ;
    if(SurveyHeight(CameraPos,GroundZ)) {
        const double LastGroundClearance=CameraPos.Z-GroundZ;
        MinClearance=FMath::Min(MinClearance,LastGroundClearance);
        if(LastGroundClearance<22.) ++LowSamples;
    }
    ++ChaseSamples;
    if(PCOwner && PCOwner->GetPawn()!=Car) ++SpectatorSamples;
    MinBodyRange=FMath::Min(MinBodyRange,FVector::Dist(Car->GetActorLocation(),CameraPos));
    FHitResult Occlusion;
    const FVector Focus=Car->GetActorLocation()+FVector::UpVector*106.;
    if(GetWorld()->LineTraceSingleByObjectType(Occlusion,CameraPos,Focus,FCollisionObjectQueryParams(ECC_WorldStatic),
        FCollisionQueryParams(SCENE_QUERY_STAT(ChaseSightline),true,Car))) ++OccludedSamples;
}

void ACircuitMountainCamera::ApplyMouseLook(FMinimalViewInfo& View,AActor* Car,bool Chase)
{
    if(!PCOwner || !PCOwner->IsLocalController()) return;
    const bool Enabled=!PCOwner->bShowMouseCursor && !PCOwner->IsPaused();
    if(Chase!=WasChase) LookPitch=0.;
    if(LastInputFrame!=GFrameCounter) {
        LastInputFrame=GFrameCounter;
        // Discard cursor motion on the frame the viewport recaptures the mouse.
        if(Enabled && LookEnabled && Chase==WasChase && PCOwner->PlayerInput) {
            // A held angle must integrate actual movement exactly once. Unreal's
            // smoothed axis can extrapolate the last sample on fast frames.
            auto* Input=PCOwner->PlayerInput.Get();
            FInputAxisProperties Axis;
            const double Gain=Input->GetAxisProperties(EKeys::MouseY,Axis)
                ? Axis.Sensitivity*(Axis.bInvert ? -1. : 1.) : .07;
            const double Y=Input->GetRawKeyValue(EKeys::MouseY)*Gain;
            LookPitch=PCOwner->WasInputKeyJustPressed(EKeys::MiddleMouseButton)
                ? 0. : FMath::Clamp(LookPitch+Y,-42.,30.);
        }
        LookEnabled=Enabled;
    }
    WasChase=Chase;
    const double Base=FRotator::NormalizeAxis(View.Rotation.Pitch);
    AppliedPitch=FMath::Clamp(LookPitch,FMath::Min(0.,-82.-Base),FMath::Max(0.,82.-Base));
    if(FMath::IsNearlyZero(AppliedPitch)) return;

    // Lift the chase camera around the roof when looking down, keeping the
    // buggy in view. Looking up never lowers the camera into the road.
    if(Chase && AppliedPitch<0.) {
        const FVector Pivot=Car->GetActorLocation()+FVector::UpVector*106.;
        const FVector Arm=View.Location-Pivot;
        if(Arm.SizeSquared2D()>FMath::Square(130.)) {
            const FVector Right=FRotationMatrix(FRotator(0.,View.Rotation.Yaw,0.)).GetUnitAxis(EAxis::Y);
            const FVector End=Pivot+Arm.RotateAngleAxis(-AppliedPitch,Right);
            FHitResult Hit;
            if(!GetWorld()->SweepSingleByObjectType(Hit,Pivot,End,FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(22.f),
                FCollisionQueryParams(SCENE_QUERY_STAT(LookOrbit),true,Car))) View.Location=End;
            else if(!Hit.bStartPenetrating && Hit.Distance>260.f)
                View.Location=Hit.Location+(Pivot-End).GetSafeNormal()*7.;
        }
    }
    View.Rotation.Pitch=Base+AppliedPitch;
}

void ACircuitMountainCamera::PlaceMountainCamera(FTViewTarget& Target,AActor* Car,float Dt)
{
    auto* Boom=Cast<USpringArmComponent>(Rear->GetAttachParent());
    if(!Boom) return;

    // Use the Blueprint's orbit heading, independent of chassis pitch and roll.
    const FRotator Facing(0.,Target.POV.Rotation.Yaw,0.);
    const FVector Forward=Facing.Vector();
    FVector Focus=Car->GetActorLocation()+FVector::UpVector*106.;
    double GroundZ;
    if(SurveyHeight(Focus,GroundZ)) Focus.Z=FMath::Max(Focus.Z,GroundZ+120.);
    const double Distance=FMath::Clamp(double(Boom->TargetArmLength),470.,740.);
    const FVector Behind=-Forward*Distance;
    double Rise=155.;
    // A ridge can intersect the sightline even when the camera endpoint clears the hillside.
    for(double T:{.33,.67,1.}) {
        const FVector Sample=Focus+Behind*T;
        if(SurveyHeight(Sample,GroundZ))
            Rise=FMath::Max(Rise,(GroundZ+64.+32.*T-Focus.Z)/T);
    }
    // Clear a rising crest immediately, then settle smoothly as the road falls away.
    Rise+=FMath::Max(0.,LastRise-Rise)*FMath::Exp(-5.*double(Dt));
    LastRise=Rise;
    FCollisionQueryParams Blockers(SCENE_QUERY_STAT(ChaseOcclusion),true,Car);
    const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
    const auto Probe=FCollisionShape::MakeSphere(22.f);
    auto Reach=[&](const FVector& End) {
        FHitResult Hit;
        if(!GetWorld()->SweepSingleByObjectType(Hit,Focus,End,FQuat::Identity,StaticObjects,Probe,Blockers)) return End;
        if(Hit.bStartPenetrating) return Focus;
        return Hit.Location+(Focus-End).GetSafeNormal()*7.;
    };
    FVector CameraPos=Reach(Focus+Behind+FVector::UpVector*Rise);
    if(FVector::Dist(CameraPos,Focus)<310.) {
        // A wall behind the chassis can consume the whole arm. Lift over the car
        // from its roof line, keeping a clear sightline through either escape.
        const FVector Raised=Reach(Focus+Behind*.30+FVector::UpVector*FMath::Max(Rise,415.));
        if(FVector::DistSquared(Raised,Focus)>FVector::DistSquared(CameraPos,Focus)) CameraPos=Raised;
        if(FVector::Dist(CameraPos,Focus)<275.) {
            const FVector Above=Reach(Focus+FVector::UpVector*370.);
            if(FVector::DistSquared(Above,Focus)>FVector::DistSquared(CameraPos,Focus)) CameraPos=Above;
        }
    }
    Target.POV.Location=CameraPos;
    const FVector Aim=Focus+Forward*90.;
    Target.POV.Rotation=(Aim-CameraPos).Rotation();
    Target.POV.Rotation.Roll=0.;
}

void ACircuitMountainCamera::Report(FJsonObject& Output) const
{
    Output.SetNumberField(TEXT("introShots"),ShotsPlayed[int32(EShot::Intro)]);
    Output.SetNumberField(TEXT("wreckShots"),ShotsPlayed[int32(EShot::Wreck)]);
    Output.SetNumberField(TEXT("finaleShots"),ShotsPlayed[int32(EShot::Finale)]);
    Output.SetNumberField(TEXT("introSeconds"),ShotSeconds[int32(EShot::Intro)]);
    Output.SetNumberField(TEXT("wreckSeconds"),ShotSeconds[int32(EShot::Wreck)]);
    Output.SetNumberField(TEXT("finaleSeconds"),ShotSeconds[int32(EShot::Finale)]);
    Output.SetNumberField(TEXT("mountainChaseFrames"),ChaseSamples);
    Output.SetNumberField(TEXT("mountainSpectateFrames"),SpectatorSamples);
    Output.SetNumberField(TEXT("mountainHoodFrames"),HoodSamples);
    Output.SetNumberField(TEXT("cameraBelowClearance"),LowSamples);
    Output.SetNumberField(TEXT("cameraSightlineBlocked"),OccludedSamples);
    Output.SetNumberField(TEXT("cameraMinGroundCm"),ChaseSamples?MinClearance:0.);
    Output.SetNumberField(TEXT("cameraMinBodyDistanceCm"),ChaseSamples?MinBodyRange:0.);
}
