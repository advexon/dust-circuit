#include "CircuitShowroom.h"
#include "CircuitLivery.h"
#include "GameFramework/PlayerController.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "ImageUtils.h"
#include "TextureResource.h"
#include "Misc/FileHelper.h"
#if WITH_EDITOR
#include "HAL/FileManager.h"
#include "ShaderCompiler.h"
#endif

ACircuitShowroom::ACircuitShowroom()
{
    PrimaryActorTick.bCanEverTick=false;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Studio"));
    auto* RigMesh=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Offroad"));
    Rig=RigMesh;
    Rig->SetupAttachment(RootComponent);
    Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rig->SetGenerateOverlapEvents(false);
    Rig->SetComponentTickEnabled(false);
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Vehicles/OffroadCar/SKM_Offroad"));
    Rig->SetSkeletalMesh(Body.Object);
    Rig->SetLightingChannels(false,true,false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shell(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Body"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rubber(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Tire"));
    auto AddPart=[this](const TCHAR* Name,UStaticMesh* Mesh,FName Socket,float Yaw){
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(Rig,Socket);
        Part->SetStaticMesh(Mesh);
        Part->SetRelativeRotation({0,Yaw,0});
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetLightingChannels(false,true,false);
        BodyPanels.Add(Part);
        return Part;
    };
    Chassis=AddPart(TEXT("Chassis"),Shell.Object,NAME_None,0);
    Chassis->bForceMipStreaming=true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Trim(TEXT("/Game/DustCircuit/Grid/SM_RallyTrim"));
    AddPart(TEXT("RallyTrim"),Trim.Object,NAME_None,0);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plate(TEXT("/Game/DustCircuit/Grid/SM_Plate07"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Primary(TEXT("/Game/DustCircuit/Armory/SM_Standard"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Repeater(TEXT("/Game/DustCircuit/Armory/SM_Repeater"));
    // The static display shell extends beyond the in-game suspension pose at the rear fenders.
    auto* NumberPanel=AddPart(TEXT("GridNumber"),Plate.Object,NAME_None,0);
    NumberPanel->SetRelativeScale3D({1,1.11f,1});
    // The portrait camera is isolated far outside the match world's normal texture streaming views.
    NumberPanel->bForceMipStreaming=true;
    AddPart(TEXT("RoofMount"),Primary.Object,NAME_None,0)->SetRelativeLocation({50,0,151});
    AddPart(TEXT("RepeaterMount"),Repeater.Object,NAME_None,0)->SetRelativeLocation({0,-43,160});
    AddPart(TEXT("FrontLeft"),Rubber.Object,TEXT("VisWheel_FL"),0);
    AddPart(TEXT("RearLeft"),Rubber.Object,TEXT("VisWheel_BL"),0);
    AddPart(TEXT("FrontRight"),Rubber.Object,TEXT("VisWheel_FR"),180);
    AddPart(TEXT("RearRight"),Rubber.Object,TEXT("VisWheel_BR"),180);

    Floor=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StudioFloor"));
    Floor->SetupAttachment(RootComponent);
    Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Floor->SetGenerateOverlapEvents(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FloorMesh(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FloorMat(TEXT("/Game/DustCircuit/Depot/M_MaintenanceApron"));
    Floor->SetStaticMesh(FloorMesh.Object);
    Floor->SetMaterial(0,FloorMat.Object);
    Floor->SetRelativeScale3D({16.8,19.5,1});
    Floor->SetRelativeRotation({0,90,0});
    Floor->bForceMipStreaming=true;
    Floor->SetLightingChannels(false,true,false);

    // The two workshop elevations form the rear corner of the service bay.
    // Use the district's actual brick, roller doors, conduits and weathered paint.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Walls(TEXT("/Game/DustCircuit/Depot/SM_ServiceWorkshop"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Fittings(TEXT("/Game/DustCircuit/Depot/Detail/SM_Ventilation_0"));
    auto Backdrop=[this](const TCHAR* Name,UStaticMesh* Mesh,FVector Position) {
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(RootComponent);
        Part->SetStaticMesh(Mesh);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetLightingChannels(false,true,false);
        Part->SetCastShadow(false);
        Part->bForceMipStreaming=true;
        Part->SetRelativeLocation(Position);
        Workshop.Add(Part);
    };
    Backdrop(TEXT("WorkshopDoors"),Walls.Object,{-1190,100,0});
    Backdrop(TEXT("DoorFixtures"),Fittings.Object,{-1190,100,0});
    Backdrop(TEXT("WorkshopWindows"),Walls.Object,{75,969,0});
    Backdrop(TEXT("WindowFixtures"),Fittings.Object,{75,969,0});

    auto Softbox=[this](const TCHAR* Name,FVector Position,FLinearColor Tint,float Flux,float Width,float Height) {
        auto* Light=CreateDefaultSubobject<URectLightComponent>(Name);
        Light->SetupAttachment(RootComponent);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocation(Position);
        Light->SetRelativeRotation((FVector(0,0,55)-Position).Rotation());
        Light->SetSourceWidth(Width);
        Light->SetSourceHeight(Height);
        Light->SetAttenuationRadius(1050);
        Light->SetLightColor(Tint);
        Light->SetLightingChannels(false,true,false);
        Light->SetIntensity(Flux);
        Light->SetCastShadows(FCString::Strcmp(Name,TEXT("WarmKey"))==0);
    };
    // Only the key casts shadows. The narrow strip behind the car traces
    // the bodywork while the cool broad fill keeps both wheel wells readable.
    Softbox(TEXT("WarmKey"),{215,-244,420},FLinearColor(1.f,.86f,.71f),21700,310,150);
    Softbox(TEXT("SkylightFill"),{316,94,186},FLinearColor(.63f,.81f,1.f),8850,520,270);
    Softbox(TEXT("RoofRim"),{-239,136,268},FLinearColor(1.f,.71f,.43f),15100,380,70);
    Softbox(TEXT("SideStrip"),{-77,-370,149},FLinearColor(.59f,.8f,1.f),6800,465,60);
    Capture=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("PortraitCamera"));
    Capture->SetupAttachment(RootComponent);
    Capture->bCaptureEveryFrame=false;
    Capture->bAlwaysPersistRenderingState=true;
    Capture->bCaptureOnMovement=false;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->FOVAngle=34;
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetVolumetricFog(false);
    Capture->ShowFlags.SetMotionBlur(false);
    Capture->ShowFlags.SetSkyLighting(false);
    auto& Post=Capture->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;Post.AutoExposureBias=-.42f;
    Post.bOverride_BloomIntensity=true;Post.BloomIntensity=.10f;
    Post.bOverride_VignetteIntensity=true;Post.VignetteIntensity=.44f;
    Post.bOverride_AmbientOcclusionIntensity=true;Post.AmbientOcclusionIntensity=1.f;
    Post.bOverride_AmbientOcclusionRadius=true;Post.AmbientOcclusionRadius=68.f;
    Capture->PostProcessBlendWeight=1;
}

bool ACircuitShowroom::Baking()
{
#if WITH_EDITOR
    static const bool Bake=FParse::Param(FCommandLine::Get(),TEXT("CircuitBakePortrait")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CircuitBakeLiveries"));
    return Bake;
#else
    return false;
#endif
}

void ACircuitShowroom::Inspect(APlayerController& Driver,const FBox2D& Bounds,double Now,bool Interactive)
{
    const double Dt=FMath::Clamp(Now-LastInputTime,0.,.08);
    LastInputTime=Now;
    if(!Interactive || !Lit || Baking()){
        Dragging=false;
        return;
    }
    float PointerX=0,PointerY=0;
    const bool HasCursor=Driver.GetMousePosition(PointerX,PointerY);
    if(!HasCursor || !Driver.IsInputKeyDown(EKeys::LeftMouseButton)) Dragging=false;
    else if(Driver.WasInputKeyJustPressed(EKeys::LeftMouseButton) && Bounds.IsInside(FVector2D(PointerX,PointerY))){
        Dragging=true;
        LastPointerX=PointerX;
    }
    const float Stick=Driver.GetInputAnalogKeyState(EKeys::Gamepad_RightX);
    double Delta=0;
    if(Dragging){
        Delta=(LastPointerX-PointerX)*180./Bounds.GetSize().X;
        LastPointerX=PointerX;
    }else if(FMath::Abs(Stick)>.2f){
        Delta=-FMath::Sign(Stick)*(FMath::Abs(Stick)-.2f)*110.*Dt;
    }
    if(!FMath::IsNearlyZero(Delta)){
        if(!ManualOrbit) OrbitYaw=DisplayYaw;
        ManualOrbit=true;
        OrbitYaw=FMath::Clamp(OrbitYaw+Delta,-92.,2.);
    }
    if(ManualOrbit) DisplayYaw=FMath::FInterpTo(DisplayYaw,OrbitYaw,Dt,19.);
}

UTextureRenderTarget2D* ACircuitShowroom::Portrait(double Now,bool Paused,int32 Livery)
{
    if(!Rig->GetSkeletalMeshAsset() || !FApp::CanEverRender()) return nullptr;
    if(!Target){
        Target=NewObject<UTextureRenderTarget2D>(this);
        Target->ClearColor=FLinearColor(.014f,.023f,.027f,1);
        // Oversample offline plates. Live inspections keep the original render budget.
        const int32 Scale=Baking()?2:1;
        Target->InitCustomFormat(960*Scale,528*Scale,PF_B8G8R8A8,false);
        Target->UpdateResourceImmediate();
        Capture->TextureTarget=Target;
        Capture->ShowOnlyComponent(Rig);
        Capture->ShowOnlyComponent(Floor);
        for(UStaticMeshComponent* Part:Workshop) Capture->ShowOnlyComponent(Part);
        for(UStaticMeshComponent* Part:BodyPanels) Capture->ShowOnlyComponent(Part);
        double ContactZ=TNumericLimits<double>::Max();
        for(const UStaticMeshComponent* Part:BodyPanels){
            if(Part->GetAttachSocketName().IsNone() || !Part->GetStaticMesh()) continue;
            const FTransform WheelPose=Part->GetComponentTransform().GetRelativeTransform(GetActorTransform());
            const FBoxSphereBounds WheelBounds=Part->CalcBounds(WheelPose);
            ContactZ=FMath::Min(ContactZ,WheelBounds.Origin.Z-WheelBounds.BoxExtent.Z);
        }
        if(ContactZ!=TNumericLimits<double>::Max()){
            Floor->SetRelativeLocation({0,0,ContactZ+.35});
            for(UStaticMeshComponent* Part:Workshop) Part->AddRelativeLocation({0,0,ContactZ});
        }
        Start=Now;
    }
#if WITH_EDITOR
    static const bool Batch=FParse::Param(FCommandLine::Get(),TEXT("CircuitBakeLiveries"));
    if(Batch){
        if(BakeIndex>=CircuitLivery::Count) return nullptr;
        Livery=BakeIndex;
    }
#endif
    if(PaintedLivery!=Livery){
        PaintedLivery=Livery;
        if(!CircuitLivery::Apply(Chassis,Livery)){
            UE_LOG(LogTemp,Error,TEXT("Studio could not apply livery %d."),Livery);
            Checked=true; Lit=false;
#if WITH_EDITOR
            if(Baking()) FPlatformMisc::RequestExitWithStatus(false,1);
#endif
            return nullptr;
        }
        LastFrame=-1;
        CapturesSinceSelection=0;
        NextRead=Now;
        if(!Lit || Baking()){
            Checked=false; Lit=false; Start=Now;
        }
    }
    if(Checked && !Lit) return nullptr;
    bool ReadyToRead=CapturesSinceSelection>=8 && Now>=NextRead && Now-Start>=(Baking()?3.:1.25);
#if WITH_EDITOR
    ReadyToRead=ReadyToRead && (!GShaderCompilingManager || !GShaderCompilingManager->IsCompiling());
#endif
    if(!Checked && ReadyToRead){
        TArray<FColor> Pixels;
        if(Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels) && Pixels.Num()>0){
            int32 Bright=0,Painted=0;
            for(int32 I=0;I<Pixels.Num();I+=16){
                const FColor& Pixel=Pixels[I];
                if(FMath::Max3(Pixel.R,Pixel.G,Pixel.B)>40) ++Bright;
                // Wait for non-grey material detail across all five liveries.
                if(FMath::Max3(Pixel.R,Pixel.G,Pixel.B)-FMath::Min3(Pixel.R,Pixel.G,Pixel.B)>36) ++Painted;
            }
            Lit=Bright>Pixels.Num()/320 && Painted>Pixels.Num()/1800;
            Checked=Lit || Now-Start>60.;
            NextRead=Now+1.;
#if WITH_EDITOR
            if(Baking() && Checked){
                const FString Filename=Batch?
                    FPaths::Combine(FPaths::ProjectDir(),TEXT("Saved/LiveryPortraits"),FString::Printf(TEXT("GaragePortrait_%d.png"),Livery)):
                    FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GaragePortrait.png"));
                IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true);
                TArray64<uint8> Png;
                for(auto& Pixel:Pixels) Pixel.A=255;
                FImageUtils::PNGCompressImageArray(Target->SizeX,Target->SizeY,Pixels,Png);
                if(!Lit || !FFileHelper::SaveArrayToFile(Png,*Filename)){
                    UE_LOG(LogTemp,Error,TEXT("Studio could not bake %s."),*Filename);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                }else if(Batch){
                    UE_LOG(LogTemp,Display,TEXT("Studio baked %s to %s"),CircuitLivery::Name(Livery),*Filename);
                    if(++BakeIndex==CircuitLivery::Count) FPlatformMisc::RequestExit(false);
                }
            }
#endif
        }
    }
    // The turntable idles at low cost. Only a moving inspection camera needs quicker refreshes.
    const bool Moving=ManualOrbit && !FMath::IsNearlyEqual(DisplayYaw,LastCapturedYaw,.01);
    const bool Due=Moving ? Now-LastFrame>=1./30. : (!ManualOrbit || CapturesSinceSelection<2) && Now-LastFrame>=.12;
    if(LastFrame<0 || (!Paused && Due)){
        if(!ManualOrbit) DisplayYaw=Baking()?-47.:-47.+6.*FMath::Sin((Now-Start)*.11);
        LastCapturedYaw=DisplayYaw;
        const double Angle=FMath::DegreesToRadians(DisplayYaw);
        const FVector LookAt(0,8,75);
        const double Radius=1028.+FMath::Max(0.,FMath::Abs(DisplayYaw+47.)-8.)*2.;
        const FVector Eye=LookAt+FVector(FMath::Cos(Angle)*Radius,FMath::Sin(Angle)*Radius,Radius*.207);
        Capture->SetRelativeLocationAndRotation(Eye,(LookAt-Eye).Rotation());
        Capture->CaptureScene();
        LastFrame=Now;
        ++CapturesSinceSelection;
    }
    return IsShowingLivery(Livery)?Target.Get():nullptr;
}
