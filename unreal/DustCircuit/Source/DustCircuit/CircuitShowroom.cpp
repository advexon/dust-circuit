#include "CircuitShowroom.h"
#include "Components/RectLightComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "ImageUtils.h"
#include "TextureResource.h"
#include "Misc/FileHelper.h"
#if WITH_EDITOR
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
    AddPart(TEXT("Chassis"),Shell.Object,NAME_None,0);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plate(TEXT("/Game/DustCircuit/Grid/SM_Plate07"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Primary(TEXT("/Game/DustCircuit/Armory/SM_Standard"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Repeater(TEXT("/Game/DustCircuit/Armory/SM_Repeater"));
    AddPart(TEXT("FleetNumber"),Plate.Object,NAME_None,0);
    AddPart(TEXT("RoofMount"),Primary.Object,NAME_None,0)->SetRelativeLocation({50,0,151});
    AddPart(TEXT("RepeaterMount"),Repeater.Object,NAME_None,0)->SetRelativeLocation({0,-43,160});
    AddPart(TEXT("FrontLeft"),Rubber.Object,TEXT("VisWheel_FL"),0);
    AddPart(TEXT("RearLeft"),Rubber.Object,TEXT("VisWheel_BL"),0);
    AddPart(TEXT("FrontRight"),Rubber.Object,TEXT("VisWheel_FR"),180);
    AddPart(TEXT("RearRight"),Rubber.Object,TEXT("VisWheel_BR"),180);

    Operator=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Operator"));
    Operator->SetupAttachment(RootComponent);
    Operator->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Operator->SetGenerateOverlapEvents(false);
    Operator->SetComponentTickEnabled(false);
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> OperatorBody(TEXT("/Game/DustCircuit/Transit/SK_Operator"));
    Operator->SetSkeletalMesh(OperatorBody.Object);
    Operator->SetLightingChannels(false,true,false);
    Floor=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StudioFloor"));
    Floor->SetupAttachment(RootComponent);
    Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Floor->SetGenerateOverlapEvents(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FloorMesh(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FloorMat(TEXT("/Game/DustCircuit/Transit/M_CV_RubberSeal"));
    Floor->SetStaticMesh(FloorMesh.Object);
    Floor->SetMaterial(0,FloorMat.Object);
    Floor->SetRelativeScale3D({260,260,1});
    Floor->SetLightingChannels(false,true,false);

    auto Softbox=[this](const TCHAR* Name,FVector Position,FLinearColor Tint,float Flux,float Width,float Height) {
        auto* Light=CreateDefaultSubobject<URectLightComponent>(Name);
        Light->SetupAttachment(RootComponent);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocation(Position);
        Light->SetRelativeRotation((FVector(0,0,55)-Position).Rotation());
        Light->SetSourceWidth(Width);
        Light->SetSourceHeight(Height);
        Light->SetAttenuationRadius(1250);
        Light->SetLightColor(Tint);
        Light->SetLightingChannels(false,true,false);
        Light->SetIntensity(Flux);
        Light->SetCastShadows(FCString::Strcmp(Name,TEXT("WarmKey"))==0);
    };
    Softbox(TEXT("WarmKey"),{230,-290,340},FLinearColor(1.f,.81f,.61f),15000,420,190);
    Softbox(TEXT("SkylightFill"),{410,65,190},FLinearColor(.72f,.83f,1.f),19000,580,350);
    Softbox(TEXT("RoofRim"),{-270,-25,260},FLinearColor(1.f,.93f,.79f),23000,350,95);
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
    Post.bOverride_AutoExposureBias=true;Post.AutoExposureBias=-.25f;
    Post.bOverride_BloomIntensity=true;Post.BloomIntensity=.08f;
    Capture->PostProcessBlendWeight=1;
}

UTextureRenderTarget2D* ACircuitShowroom::Portrait(double Now,bool Paused)
{
    if(!Rig->GetSkeletalMeshAsset() || !FApp::CanEverRender()) return nullptr;
    if(!Target){
        Target=NewObject<UTextureRenderTarget2D>(this);
        Target->ClearColor=FLinearColor(.014f,.023f,.027f,1);
        Target->InitCustomFormat(960,528,PF_B8G8R8A8,false);
        Target->UpdateResourceImmediate();
        Capture->TextureTarget=Target;
        Capture->ShowOnlyComponent(Rig);
        Capture->ShowOnlyComponent(Floor);
        for(UStaticMeshComponent* Part:BodyPanels) Capture->ShowOnlyComponent(Part);
        const float Ground=-.4f;
        Floor->SetRelativeLocation({0,0,Ground});
        Idle=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/DustCircuit/Transit/A_FleetIdleLook.A_FleetIdleLook"));
        if(const auto* Body=Operator->GetSkeletalMeshAsset();Body && Idle){
            const auto Figure=Body->GetBounds();
            const float Scale=100.f;
            Operator->SetRelativeScale3D(FVector(Scale));
            Operator->SetRelativeLocation({-118,-174,Ground-(Figure.Origin.Z-Figure.BoxExtent.Z)*Scale});
            float Face=-107.f;
            const auto& Ref=Body->GetRefSkeleton();
            if(Ref.FindBoneIndex(TEXT("foot_l"))>=0 && Ref.FindBoneIndex(TEXT("ball_l"))>=0){
                const FVector Foot=Body->GetComposedRefPoseMatrix(TEXT("foot_l")).GetOrigin();
                const FVector Toe=Body->GetComposedRefPoseMatrix(TEXT("ball_l")).GetOrigin();
                Face=-47.f-(Toe-Foot).Rotation().Yaw;
            }
            Operator->SetRelativeRotation({0,Face,0});
            Operator->PlayAnimation(Idle,true);
            Operator->TickAnimation(0.f,false);
            Operator->RefreshBoneTransforms();
            Capture->ShowOnlyComponent(Operator);
        }
        Start=Now;
    }
    if(Checked && !Lit) return nullptr;
    bool ReadyToRead=LastFrame>=0 && Now-Start>=1.25;
#if WITH_EDITOR
    ReadyToRead=ReadyToRead && (!GShaderCompilingManager || !GShaderCompilingManager->IsCompiling());
#endif
    if(!Checked && ReadyToRead){
        TArray<FColor> Pixels;
        if(Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels) && Pixels.Num()>0){
            int32 Bright=0;
            for(int32 I=0;I<Pixels.Num();I+=16)
                if(FMath::Max3(Pixels[I].R,Pixels[I].G,Pixels[I].B)>40) ++Bright;
            Lit=Bright>Pixels.Num()/320;
            Checked=true;
#if WITH_EDITOR
            if(Lit && FParse::Param(FCommandLine::Get(),TEXT("CircuitBakePortrait"))){
                TArray64<uint8> Png;
                for(auto& Pixel:Pixels) Pixel.A=255;
                FImageUtils::PNGCompressImageArray(Target->SizeX,Target->SizeY,Pixels,Png);
                FFileHelper::SaveArrayToFile(Png,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GaragePortrait.png")));
            }
#endif
        }
    }
    if(LastFrame<0 || (!Paused && Now-LastFrame>=.12)){
        const double Angle=FMath::DegreesToRadians(-41.+9.*FMath::Sin((Now-Start)*.11));
        const FVector LookAt(0,-26,85);
        const double Radius=990;
        const FVector Eye=LookAt+FVector(FMath::Cos(Angle)*Radius,FMath::Sin(Angle)*Radius,Radius*.25);
        if(Idle && LastFrame>=0){
            Operator->TickAnimation(FMath::Min(.15f,float(Now-LastFrame)),false);
            Operator->RefreshBoneTransforms();
        }
        Capture->SetRelativeLocationAndRotation(Eye,(LookAt-Eye).Rotation());
        Capture->CaptureScene();
        LastFrame=Now;
    }
    return Lit?Target.Get():nullptr;
}
