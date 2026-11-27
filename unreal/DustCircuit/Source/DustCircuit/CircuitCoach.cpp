#include "CircuitTransit.h"
#include "CircuitTransitSound.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
struct FCoachPart { const TCHAR* Name; FVector Pivot; };
const FCoachPart Pieces[]={
    {TEXT("Body"),{}},{TEXT("Window"),{}},
    {TEXT("WheelFL"),{427.5,-98,50}},{TEXT("WheelFR"),{427.5,98,50}},
    {TEXT("WheelRL"),{-222.5,-89,50}},{TEXT("WheelRR"),{-222.5,89,50}},
    {TEXT("Steer"),{310.3,-52,187}},{TEXT("DoorA"),{340,119.5,165}},{TEXT("DoorB"),{274.4,119.5,165}},
    {TEXT("Stop"),{258,-124,147}},{TEXT("Needle"),{314.5,-54,186}},
    {TEXT("WiperL"),{364.6,-47,198}},{TEXT("WiperR"),{364.6,43,198}},
    {TEXT("Amber"),{}},{TEXT("Red"),{}},{TEXT("PedalGas"),{329,-43,96}},{TEXT("PedalBrake"),{329,-60,96}}
};
constexpr float BoardLimit=2.f;
template<typename T> T* TransitAsset(const TCHAR* Name)
{
    const FString Path=FString(TEXT("/Game/DustCircuit/Transit/"))+Name;
    ConstructorHelpers::FObjectFinder<T> Asset(*Path);
    return Asset.Object;
}

UAnimSequence* TransitMotion(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/DustCircuit/Transit/A_Fleet%s.A_Fleet%s"),Name,Name);
    return LoadObject<UAnimSequence>(nullptr,*Path);
}

// Import transforms differ between FBX skeleton conventions. Measure the facing from the left
// and right forefoot in bind pose so camera and entry always align with the actual adult rig.
float OperatorYaw(const USkeletalMesh* Skin)
{
    if(!Skin)return 0.f;
    const auto& Ref=Skin->GetRefSkeleton();
    if(Ref.FindBoneIndex(TEXT("foot_l"))<0 || Ref.FindBoneIndex(TEXT("ball_l"))<0)return -90.f;
    const FVector Foot=Skin->GetComposedRefPoseMatrix(TEXT("foot_l")).GetOrigin();
    const FVector Ball=Skin->GetComposedRefPoseMatrix(TEXT("ball_l")).GetOrigin();
    return -(Ball-Foot).Rotation().Yaw;
}
}

UCoachFrontTire::UCoachFrontTire()
{
    AxleType=EAxleType::Front;WheelRadius=50;WheelWidth=27;WheelMass=68;
    bAffectedBySteering=true;bAffectedByBrake=true;MaxSteerAngle=32;
    MaxBrakeTorque=8200;SpringRate=95000;SpringPreload=3500;
    SuspensionMaxRaise=13;SuspensionMaxDrop=18;SuspensionDampingRatio=.68f;
    FrictionForceMultiplier=2.1f;RollbarScaling=.28f;
}
UCoachRearTire::UCoachRearTire()
{
    AxleType=EAxleType::Rear;WheelWidth=48;MaxSteerAngle=0;bAffectedBySteering=false;
    bAffectedByHandbrake=true;MaxHandBrakeTorque=11000;MaxBrakeTorque=8500;SpringRate=124000;
}

ACircuitTransitBus::ACircuitTransitBus()
{
    PrimaryActorTick.bCanEverTick=true;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> PhysicsRig(TEXT("/Game/Vehicles/OffroadCar/SKM_Offroad"));
    GetMesh()->SetSkeletalMesh(PhysicsRig.Object);GetMesh()->SetVisibility(false,false);
    GetMesh()->SetCollisionProfileName(TEXT("Vehicle"));
    GetMesh()->bEnableUpdateRateOptimizations=true;
    auto* M=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
    M->Mass=7100;M->ChassisWidth=245;M->ChassisHeight=278;M->DragCoefficient=.77f;
    M->bEnableCenterOfMassOverride=true;M->CenterOfMassOverride=FVector(3,0,111);
    M->EngineSetup.MaxTorque=1120;M->EngineSetup.MaxRPM=3050;M->EngineSetup.EngineIdleRPM=640;
    M->EngineSetup.EngineBrakeEffect=.075f;
    auto* Curve=M->EngineSetup.TorqueCurve.GetRichCurve();
    Curve->AddKey(0,.44f);Curve->AddKey(750,.76f);Curve->AddKey(1400,1.f);Curve->AddKey(2200,.88f);Curve->AddKey(3050,.56f);
    M->TransmissionSetup.ForwardGearRatios={4.36f,2.64f,1.82f,1.31f,1.f,.76f};
    M->TransmissionSetup.ReverseGearRatios={3.9f};M->TransmissionSetup.FinalRatio=5.38f;
    M->TransmissionSetup.ChangeUpRPM=2470;M->TransmissionSetup.ChangeDownRPM=1120;M->TransmissionSetup.GearChangeTime=.36f;
    M->DifferentialSetup.DifferentialType=EVehicleDifferential::RearWheelDrive;
    M->WheelSetups.SetNum(4);
    for(int32 I=0;I<4;++I){M->WheelSetups[I].WheelClass=I<2?UCoachFrontTire::StaticClass():UCoachRearTire::StaticClass();M->WheelSetups[I].BoneName=TEXT("TransitAxle");M->WheelSetups[I].AdditionalOffset=Pieces[I+2].Pivot;}
    for(const auto& Part:Pieces){
        auto* C=CreateDefaultSubobject<UStaticMeshComponent>(FName(Part.Name));
        C->SetupAttachment(GetMesh());C->SetRelativeLocation(Part.Pivot);
        C->SetStaticMesh(TransitAsset<UStaticMesh>(*(FString(TEXT("SM_Coach"))+Part.Name)));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);
        Parts.Add(C);
    }
    ContactShadows=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("LowQualityContactShadows"));
    ContactShadows->SetupAttachment(GetMesh());ContactShadows->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ContactShadows->SetGenerateOverlapEvents(false);ContactShadows->SetCastShadow(false);ContactShadows->SetReceivesDecals(false);
    ContactShadows->SetCanEverAffectNavigation(false);ContactShadows->bAffectDistanceFieldLighting=false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Patch(TEXT("/Engine/BasicShapes/Plane"));
    ContactShadows->SetStaticMesh(Patch.Object);
    ContactShadows->SetMaterial(0,TransitAsset<UMaterialInterface>(TEXT("M_CV_TireContact")));
    ContactShadows->SetNumCustomDataFloats(1);
    ContactShadows->SetVisibility(false);
    OperatorMesh=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SeatedOperator"));
    OperatorMesh->SetupAttachment(GetMesh());
    auto* Skin=TransitAsset<USkeletalMesh>(TEXT("SK_Operator"));
    OperatorMesh->SetSkeletalMesh(Skin);OperatorMesh->SetRelativeScale3D(FVector(100));OperatorMesh->SetRelativeLocation(FVector(278,-52,53));
    OperatorMesh->SetRelativeRotation(FRotator(0,OperatorYaw(Skin),0));OperatorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    OperatorMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    OperatorMesh->SetVisibility(false);
    Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("TransitChaseArm"));Boom->SetupAttachment(GetMesh());
    Boom->SetRelativeLocation(FVector(-45,0,223));Boom->SetRelativeRotation(FRotator(-14,0,0));Boom->TargetArmLength=935;Boom->ProbeSize=13;
    Boom->bInheritRoll=false;Boom->bInheritPitch=false;Boom->bEnableCameraLag=true;Boom->CameraLagSpeed=11;
    Chase=CreateDefaultSubobject<UCameraComponent>(TEXT("ExteriorCamera"));Chase->SetupAttachment(Boom,USpringArmComponent::SocketName);Chase->FieldOfView=69;
    Cab=CreateDefaultSubobject<UCameraComponent>(TEXT("CabCamera"));Cab->SetupAttachment(GetMesh());
    Cab->SetRelativeLocation(FVector(261,-52,213));Cab->SetRelativeRotation(FRotator(-10,0,0));Cab->FieldOfView=84;Cab->bAutoActivate=false;
    for(int32 I=0;I<2;++I){
        auto* L=CreateDefaultSubobject<USpotLightComponent>(I?TEXT("HeadlampR"):TEXT("HeadlampL"));
        L->SetupAttachment(GetMesh());L->SetRelativeLocation(FVector(522,I?91:-91,114));L->SetRelativeRotation(FRotator(-4,I?3:-3,0));
        L->SetLightColor(FLinearColor(1,.84,.63));L->SetIntensity(26000);L->SetOuterConeAngle(30);L->SetInnerConeAngle(15);L->SetAttenuationRadius(2400);L->SetCastShadows(false);L->SetVisibility(false);Lamps.Add(L);
    }
    MirrorCamera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("LeftWingMirror"));MirrorCamera->SetupAttachment(GetMesh());
    MirrorCamera->SetRelativeLocation(FVector(342,-149,235));MirrorCamera->SetRelativeRotation(FRotator(-5,177,0));
    MirrorCamera->FOVAngle=63;MirrorCamera->bCaptureEveryFrame=false;MirrorCamera->bCaptureOnMovement=false;
    MirrorCamera->CaptureSource=SCS_FinalColorLDR;
    MirrorCamera->ShowFlags.SetMotionBlur(false);MirrorCamera->ShowFlags.SetBloom(false);MirrorCamera->ShowFlags.SetDynamicShadows(false);
    for(int32 I=0;I<4;++I){
        auto* L=CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Indicator%d"),I));L->SetupAttachment(GetMesh());
        L->SetRelativeLocation({I<2?368.:-552.,I%2?85.:-85.,277});L->SetLightColor(FLinearColor(1,.32,.025));L->SetIntensity(1900);L->SetAttenuationRadius(140);L->SetCastShadows(false);L->SetVisibility(false);SignalLights.Add(L);
    }
    for(int32 I=0;I<2;++I){
        auto* L=CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("ServiceBrake%d"),I));L->SetupAttachment(GetMesh());
        L->SetRelativeLocation({-550,I?92.:-92.,109});L->SetLightColor(FLinearColor(1,.018,.008));L->SetIntensity(1450);L->SetAttenuationRadius(120);L->SetCastShadows(false);L->SetVisibility(false);BrakeLights.Add(L);
    }
    CabinLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("DoorCourtesy"));CabinLight->SetupAttachment(GetMesh());
    CabinLight->SetRelativeLocation(FVector(276,73,254));CabinLight->SetIntensity(1950);CabinLight->SetLightColor(FLinearColor(1,.84,.64));CabinLight->SetAttenuationRadius(385);CabinLight->SetCastShadows(false);CabinLight->SetVisibility(false);
}
void ACircuitTransitBus::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    auto* Skin=GetMesh()->GetSkeletalMeshAsset();if(!Skin)return;
    const auto& Ref=Skin->GetRefSkeleton();
    // This mode uses the shared native Chaos wheel solver with the coach's wheelbase and a
    // dedicated sprung chassis, independent from the existing donor's axle bodies or suspension.
    auto* PA=NewObject<UPhysicsAsset>(this);auto* Body=NewObject<USkeletalBodySetup>(PA);
    Body->BoneName=Ref.GetBoneName(0);Body->PhysicsType=PhysType_Simulated;Body->CollisionTraceFlag=CTF_UseSimpleAsComplex;
    FKBoxElem Box;Box.Center={0,0,143};Box.X=1120;Box.Y=232;Box.Z=192;Body->AggGeom.BoxElems.Add(Box);
    PA->SkeletalBodySetups.Add(Body);PA->UpdateBodySetupIndexMap();PA->UpdateBoundsBodiesArray();
    auto* Move=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
    const FName RefBone=Ref.GetBoneName(1);
    const FVector Offset=Skin->GetComposedRefPoseMatrix(Body->BoneName).InverseTransformPosition(Skin->GetComposedRefPoseMatrix(RefBone).GetOrigin());
    for(int32 I=0;I<4;++I) {Move->WheelSetups[I].BoneName=RefBone;Move->WheelSetups[I].AdditionalOffset=Pieces[I+2].Pivot-Offset;}
    GetMesh()->SetPhysicsAsset(PA,true);GetMesh()->SetSimulatePhysics(true);Move->RecreatePhysicsState();Move->SetHandbrakeInput(true);
    Sit=TransitMotion(TEXT("Operate"));
    if(Sit)OperatorMesh->PlayAnimation(Sit,true);
}
void ACircuitTransitBus::SetOperatorVisible(bool Value)
{
    Occupied=Value;OperatorMesh->SetVisibility(Value && !Interior);
    if(Value)OperatorMesh->PlayAnimation(Sit,true);
}
void ACircuitTransitBus::ToggleView()
{
    Interior=!Interior;Cab->SetActive(Interior);Chase->SetActive(!Interior);OperatorMesh->SetVisibility(Occupied&&!Interior);
}
void ACircuitTransitBus::ToggleDoor()
{
    if(Speed()>BoardLimit)return;
    DoorOpen=!DoorOpen;CircuitTransitSound::Door(GetWorld(),DoorOpen);CabinLight->SetVisibility(DoorOpen);
}
void ACircuitTransitBus::SetDrive(float Gas,float Brake,float Wheel)
{
    auto* M=GetVehicleMovementComponent();
    const bool Hold=DoorOpen||DoorFraction>.03f||!Occupied;
    BrakeDemand=Hold?1.f:Brake;ThrottleDemand=Hold?0.f:Gas;Steering=Hold?0.f:Wheel;
    M->SetSteeringInput(Steering);M->SetHandbrakeInput(Hold);M->SetThrottleInput(Hold?0.f:Gas);M->SetBrakeInput(Hold?1.f:Brake);
}
void ACircuitTransitBus::OrbitCamera(float YawDelta,float PitchDelta)
{
    if(Interior){const auto R=Cab->GetRelativeRotation();Cab->SetRelativeRotation(FRotator(FMath::Clamp(R.Pitch+PitchDelta,-36.f,30.f),FMath::Clamp(R.Yaw+YawDelta,-100.f,100.f),0));}
    else {OrbitYaw=FMath::UnwindDegrees(OrbitYaw+YawDelta);OrbitPitch=FMath::Clamp(OrbitPitch+PitchDelta,-45.f,6.f);Boom->SetRelativeRotation({OrbitPitch,OrbitYaw,0});}
}
float ACircuitTransitBus::Speed() const{return GetVelocity().Size2D()*.036f;}
FVector ACircuitTransitBus::Entry() const{return GetActorTransform().TransformPositionNoScale(FVector(304,182,15));}
FVector ACircuitTransitBus::BoardingGround() const{return GetActorTransform().TransformPositionNoScale(FVector(304,207,88));}
void ACircuitTransitBus::UpdateContactShadows()
{
    const float Now=GetWorld()->GetTimeSeconds();
    if(Now<ContactUpdateAt)return;
    const auto* Settings=GEngine?GEngine->GetGameUserSettings():nullptr;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Nearby=PC&&PC->PlayerCameraManager&&FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(),GetActorLocation())<FMath::Square(6200.);
    const bool Enabled=ContactSurface.IsValid()&&Settings&&Settings->GetShadowQuality()<=1&&Nearby;
    ContactShadows->SetVisibility(Enabled);ContactUpdateAt=Now+(Enabled?1.f/15.f:.35f);
    if(!Enabled)return;
    constexpr int Count=7;
    if(ContactShadows->GetInstanceCount()==0){
        for(int I=0;I<Count;++I)ContactShadows->AddInstance(FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector));
    }
    const FVector Forward=GetActorForwardVector();
    FCollisionQueryParams Q(SCENE_QUERY_STAT(CoachAmbientContact),true);
    for(int I=0;I<Count;++I){
        const bool Tire=I<4;
        const FVector Pivot=Tire?Parts[2+I]->GetComponentLocation():GetActorTransform().TransformPositionNoScale(FVector((I-5)*330,0,55));
        const float Desired=Tire?50.f:55.f;
        FHitResult Hit;
        const bool HasRoad=ContactSurface->LineTraceComponent(Hit,Pivot+FVector(0,0,20),Pivot-FVector(0,0,180),Q);
        float Strength=0.f;
        if(HasRoad){
            const float Gap=FVector::DotProduct(Pivot-Hit.ImpactPoint,Hit.ImpactNormal)-Desired;
            const float Fade=1.f-FMath::SmoothStep(Tire?4.f:15.f,Tire?32.f:75.f,FMath::Max(0.f,Gap));
            Strength=Fade*(Tire?.58f:.24f);
            const FVector Size=Tire?FVector(1.20,I<2?.87:1.12,1):FVector(4.75,2.56,1);
            const auto Rotation=FRotationMatrix::MakeFromXZ(Forward,Hit.ImpactNormal).ToQuat();
            const FVector Surface=Hit.ImpactPoint+Hit.ImpactNormal*1.15f;
            ContactShadows->UpdateInstanceTransform(I,FTransform(Rotation,Surface,Size),true,false,true);
        }
        ContactShadows->SetCustomDataValue(I,0,Strength,false);
    }
    ContactShadows->MarkRenderStateDirty();
}
void ACircuitTransitBus::RecordWheelContacts(const TCHAR* Stage) const
{
    const auto* Move=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
    if(Move->Wheels.Num()!=4)return;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(CoachTireSurvey),true);Q.AddIgnoredActor(this);
    for(int32 I=0;I<4;++I){
        const FTransform& Frame=Parts[I+2]->GetComponentTransform();
        const FVector Center=Frame.GetLocation();
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Center+FVector(0,0,35),Center-FVector(0,0,200),ECC_Visibility,Q))continue;
        const FVector Normal=Hit.ImpactNormal;
        const float Above=FVector::DotProduct(Center-Hit.ImpactPoint,Normal);
        const FVector LocalNormal(
            FVector::DotProduct(Frame.TransformVector(FVector::ForwardVector),Normal),
            FVector::DotProduct(Frame.TransformVector(FVector::RightVector),Normal),
            FVector::DotProduct(Frame.TransformVector(FVector::UpVector),Normal));
        const auto& Wheel=Move->GetWheelState(I);
        UE_LOG(LogTemp,Display,TEXT("TRANSIT_TIRE stage=%s mesh=%s centreAbove=%.5f nx=%.8f ny=%.8f nz=%.8f contact=%d simulationZ=%.3f groundZ=%.3f"),
              Stage,Pieces[I+2].Name,Above,LocalNormal.X,LocalNormal.Y,LocalNormal.Z,Wheel.bInContact,Wheel.ContactPoint.Z,Hit.ImpactPoint.Z);
    }
}
void ACircuitTransitBus::Tick(float Dt)
{
    Super::Tick(Dt);
    CircuitTransitSound::Engine(this,Speed(),Interior,Occupied);
    auto* M=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
    DoorFraction=FMath::FInterpConstantTo(DoorFraction,DoorOpen?1.f:0.f,Dt,1.8f);
    const float DoorCurve=FMath::SmoothStep(0.f,1.f,DoorFraction);
    Parts[7]->SetRelativeRotation(FRotator(0,-85*DoorCurve,0));Parts[8]->SetRelativeRotation(FRotator(0,85*DoorCurve,0));
    Parts[9]->SetRelativeRotation(FRotator(0,82*DoorCurve,0));
    Parts[6]->SetRelativeRotation(FRotator(0,0,Steering*165));Parts[10]->SetRelativeRotation(FRotator(FMath::Clamp(Speed(),0,110)*2.3f,0,0));
    float Sweep=Wipers?(1.f-FMath::Cos(GetWorld()->GetTimeSeconds()*4.f))*.5f:0;
    Parts[11]->SetRelativeRotation(FRotator(-63.f*Sweep,0,0));Parts[12]->SetRelativeRotation(FRotator(-63.f*Sweep,0,0));
    LampCycle+=Dt;bool Flash=FMath::Fmod(LampCycle,.84f)<.42f;
    Parts[13]->SetVisibility(!DoorOpen || Flash);Parts[14]->SetVisibility(!DoorOpen || !Flash);
    Parts[15]->SetRelativeRotation({22.f*ThrottleDemand,0,0});Parts[16]->SetRelativeRotation({17.f*BrakeDemand,0,0});
    for(auto Lamp:Lamps)Lamp->SetVisibility(Headlamps);
    for(int32 I=0;I<SignalLights.Num();++I)SignalLights[I]->SetVisibility(Flash && (DoorOpen || (I%2?RightSignal:LeftSignal)));
    for(auto Light:BrakeLights)Light->SetVisibility(BrakeDemand>.12f);
    if(Occupied && Interior && GetWorld()->GetTimeSeconds()>MirrorAt){
        const auto* Settings=GEngine?GEngine->GetGameUserSettings():nullptr;
        const bool Large=Settings && Settings->GetShadowQuality()>=2;
        if(!RearView){RearView=NewObject<UTextureRenderTarget2D>(this);RearView->RenderTargetFormat=RTF_RGBA8_SRGB;RearView->InitAutoFormat(Large?384:256,Large?128:96);MirrorCamera->TextureTarget=RearView;}
        MirrorAt=GetWorld()->GetTimeSeconds()+(Large?.12f:.25f);MirrorCamera->CaptureScene();
    }
    if(M->Wheels.Num()==4){
        for(int I=0;I<4;++I){
            auto* W=M->Wheels[I].Get();if(!W)continue;
            const FVector P=Pieces[2+I].Pivot+FVector(0,0,FMath::Clamp(W->GetSuspensionOffset(),-20.f,16.f));
            Parts[2+I]->SetRelativeLocation(P);Parts[2+I]->SetRelativeRotation(FRotator(W->GetRotationAngle(),W->GetSteerAngle(),0));
        }
    }
    WheelTravel+=FMath::Abs(M->GetForwardSpeed())*Dt*.01f;
    UpdateContactShadows();
}

ACircuitTransitOperator::ACircuitTransitOperator()
{
    PrimaryActorTick.bCanEverTick=true;GetCapsuleComponent()->InitCapsuleSize(31,85);
    auto* Skin=TransitAsset<USkeletalMesh>(TEXT("SK_Operator"));GetMesh()->SetSkeletalMesh(Skin);GetMesh()->SetRelativeScale3D(FVector(100));
    GetMesh()->SetRelativeLocation({0,0,-85});GetMesh()->SetRelativeRotation({0,OperatorYaw(Skin),0});GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    bUseControllerRotationYaw=false;GetCharacterMovement()->bOrientRotationToMovement=true;GetCharacterMovement()->RotationRate={0,520,0};
    GetCharacterMovement()->MaxWalkSpeed=192;GetCharacterMovement()->JumpZVelocity=310;
    Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("WalkArm"));Boom->SetupAttachment(GetCapsuleComponent());
    Boom->SetRelativeLocation(FVector(0,0,49));Boom->TargetArmLength=325;Boom->SocketOffset=FVector(0,30,0);Boom->bUsePawnControlRotation=true;
    auto* Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("WalkCamera"));Camera->SetupAttachment(Boom,USpringArmComponent::SocketName);Camera->FieldOfView=70;
}
void ACircuitTransitOperator::BeginPlay()
{
    Super::BeginPlay();
    Idle=TransitMotion(TEXT("Idle"));Walk=TransitMotion(TEXT("Walk"));Run=TransitMotion(TEXT("Run"));
    JumpAnim=TransitMotion(TEXT("Jump"));LandAnim=TransitMotion(TEXT("Land"));LookAnim=TransitMotion(TEXT("IdleLook"));
    if(Idle)GetMesh()->PlayAnimation(Idle,true);
    Motion=Idle;
}
void ACircuitTransitOperator::SetVisibleOnFoot(bool Value)
{
    SetActorHiddenInGame(!Value);SetActorEnableCollision(Value);
    if(Value)GetCharacterMovement()->SetMovementMode(MOVE_Walking);else GetCharacterMovement()->DisableMovement();
}
void ACircuitTransitOperator::Tick(float Dt)
{
    Super::Tick(Dt);if(IsHidden())return;
    const float V=GetVelocity().Size2D();
    const bool Airborne=GetCharacterMovement()->IsFalling();
    if(WasAirborne && !Airborne)LandTime=.28f;
    WasAirborne=Airborne;
    LandTime=FMath::Max(0.f,LandTime-Dt);
    IdleTime=(V<9.f&&!Airborne&&!ClimbingSteps)?IdleTime+Dt:0.f;
    UAnimSequence* NewMotion=Idle.Get();
    if(ClimbingSteps)NewMotion=Walk;
    else if(Airborne)NewMotion=JumpAnim;
    else if(LandTime>0 && V<25)NewMotion=LandAnim;
    else if(V>252)NewMotion=Run;
    else if(V>9)NewMotion=Walk;
    else if(FMath::Fmod(IdleTime,24.f)>14.f)NewMotion=LookAnim;
    if(NewMotion && Motion!=NewMotion){Motion=NewMotion;GetMesh()->PlayAnimation(Motion,Motion!=JumpAnim && Motion!=LandAnim);}
    if(Motion==Walk)GetMesh()->SetPlayRate(ClimbingSteps?1.f:FMath::Clamp(V/154.f,.72f,1.45f));
    else GetMesh()->SetPlayRate(1);
}
