#include "CircuitField.h"
#include "CircuitRoyale.h"
#include "CircuitEquipmentMesh.h"
#include "Sound/SoundAttenuation.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ACircuitField::ACircuitField()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates=true;bAlwaysRelevant=true;SetNetUpdateFrequency(18);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FieldRoot")));
    Boundary = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("StormCurtain"));
    Boundary->SetupAttachment(RootComponent);
    Boundary->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Boundary->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FieldMat(TEXT("/Game/DustCircuit/Art/M_Field"));
    Boundary->SetMaterial(0,FieldMat.Object);
    Tread=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("WheelPrints"));
    Tread->SetupAttachment(RootComponent);
    Tread->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tread->SetGenerateOverlapEvents(false);
    Tread->SetCanEverAffectNavigation(false);
    Tread->SetCastShadow(false);
    Tread->SetMaterial(0,FieldMat.Object);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    auto Batch = [&](const TCHAR* Name, UMaterialInterface* Mat)
    {
        auto* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        C->SetupAttachment(RootComponent);
        C->SetStaticMesh(Cube.Object);
        C->SetMaterial(0,Mat);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);
        C->SetCanEverAffectNavigation(false);
        C->SetRemoveSwap();
        return C;
    };
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> S(TEXT("/Game/DustCircuit/Art/M_Impact"));
    Tracers = Batch(TEXT("BulletTracers"),S.Object);
    Sparks = Batch(TEXT("ImpactLight"),S.Object);
    static ConstructorHelpers::FObjectFinder<USoundBase> Standard(TEXT("/Game/DustCircuit/Art/S_BuggyGun"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Repeater(TEXT("/Game/DustCircuit/Art/S_RackGun"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Scatter(TEXT("/Game/DustCircuit/Art/S_ScatterGun"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Launch(TEXT("/Game/DustCircuit/RaceAudio/S_MissileLaunch"));
    ShotSounds={Standard.Object,Repeater.Object,Scatter.Object,Launch.Object};
    ShotAttenuation=CreateDefaultSubobject<USoundAttenuation>(TEXT("WeaponAttenuation"));
    auto& Sound=ShotAttenuation->Attenuation;
    Sound.bSpatialize=true;
    Sound.AttenuationShapeExtents=FVector(650,0,0);
    Sound.FalloffDistance=14000;
    Embers = Batch(TEXT("HotFragments"),S.Object);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tire(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Tire"));
    WreckTires=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("WreckTires"));
    WreckTires->SetupAttachment(RootComponent);
    WreckTires->SetStaticMesh(Tire.Object);
    WreckTires->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WreckTires->SetCanEverAffectNavigation(false);
    WreckTires->SetRemoveSwap();
    MuzzleLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
    MuzzleLight->SetupAttachment(RootComponent);
    MuzzleLight->SetMobility(EComponentMobility::Movable);
    MuzzleLight->SetCastShadows(false);
    MuzzleLight->SetAttenuationRadius(360);
    MuzzleLight->SetLightColor(FLinearColor(1.f,.58f,.22f));
    MuzzleLight->SetVisibility(false);
    for(int I=0;I<UE_ARRAY_COUNT(LightLife);++I)
    {
        auto* Light=CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("BlastLight%d"),I));
        Light->SetupAttachment(RootComponent);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(960);
        Light->SetLightColor(FLinearColor(1.f,.38f,.09f));
        Light->SetVisibility(false);
        BlastLights.Add(Light);
    }
    static ConstructorHelpers::FObjectFinder<USoundBase> Wall(TEXT("/Game/DustCircuit/Art/S_WallThud"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Tap(TEXT("/Game/DustCircuit/RaceAudio/S_MetalTap"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Ram(TEXT("/Game/DustCircuit/RaceAudio/S_MetalCrash"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CrateBreak(TEXT("/Game/DustCircuit/RaceAudio/S_CrateBreak"));
    TapCue=Tap.Object;
    CrateCue=CrateBreak.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> Wreck(TEXT("/Game/DustCircuit/Art/S_WreckBlast"));
    WallCue=Wall.Object; RamCue=Ram.Object; WreckCue=Wreck.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Crate(TEXT("/Game/DustCircuit/Loot/SM_MysteryCrate"));
    Splinters = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CrateSplinters"));
    Splinters->SetupAttachment(RootComponent);
    Splinters->SetStaticMesh(Crate.Object);
    Splinters->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Splinters->SetCanEverAffectNavigation(false);
    Splinters->SetCastShadow(false);
    Splinters->SetRemoveSwap();
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Dust(TEXT("/Game/DustCircuit/Art/M_SuspendedDust"));
    Vapor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SurfaceClouds"));
    Vapor->SetupAttachment(RootComponent);
    Vapor->SetMaterial(0,Dust.Object);
    Vapor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Vapor->SetCanEverAffectNavigation(false);
    Vapor->SetCastShadow(false);
    Airborne=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DistrictWeather"));
    Airborne->SetupAttachment(RootComponent);
    Airborne->SetMaterial(0,Dust.Object);
    Airborne->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Airborne->SetCanEverAffectNavigation(false);
    Airborne->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Grain(TEXT("/Game/DustCircuit/Districts/Art/Verge/M_AlpineLeaf"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Aspen(TEXT("/Game/DustCircuit/Districts/Art/Verge/M_Broadleaf"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pine(TEXT("/Game/DustCircuit/Districts/Art/Verge/M_Conifer"));
    Debris=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SceneryFragments"));
    Debris->SetupAttachment(RootComponent);
    Debris->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Debris->SetCanEverAffectNavigation(false);
    Debris->SetCastShadow(false);
    Debris->SetMaterial(0,Grain.Object);
    Debris->SetMaterial(1,Aspen.Object);
    Debris->SetMaterial(2,Pine.Object);
}

void ACircuitField::SetBoundary(const FCircuitZone& Z, bool Exposed)
{
    if (MeshBuilt && Z.Center == LastBoundaryCenter && Z.Radius == LastBoundaryRadius && Exposed == LastBoundaryExposed)
        return;
    LastBoundaryCenter = Z.Center;
    LastBoundaryRadius = Z.Radius;
    LastBoundaryExposed = Exposed;
    // Keep the visible boundary in step with the authoritative zone. Reuse
    // ground samples at distance and resolve the near side more precisely.
    constexpr int32 Sides = 192, Rows = 4;
    if(RingGround.Num()!=Sides) RingGround.SetNum(Sides);
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const FVector2D Eye=PC && PC->PlayerCameraManager ?
        FVector2D(PC->PlayerCameraManager->GetCameraLocation()) : Z.Center;
    TArray<FVector> V;
    TArray<FLinearColor> Colors;
    TArray<int32> Tri;
    V.Reserve(Sides*Rows);
    Colors.Reserve(Sides*Rows);
    if (!MeshBuilt) Tri.Reserve(Sides*(Rows-1)*6);
    for (int32 I=0; I<Sides; ++I)
    {
        const float A = 2*PI*I/Sides;
        const FVector2D P = Z.Center + FVector2D(FMath::Cos(A),FMath::Sin(A))*FMath::Max(Z.Radius,20.f);
        auto& Sample=RingGround[I];
        const double Tolerance=FMath::Clamp(FVector2D::Distance(P,Eye)*.011,42.,470.);
        if(!Sample.Valid || FVector2D::DistSquared(P,Sample.XY)>Tolerance*Tolerance) {
            FHitResult Hit;
            bool Found=false;
            for(const auto& Surface:Surfaces) {
                if(!IsValid(Surface.Get())) continue;
                const auto& B=Surface->Bounds;
                if(FMath::Abs(P.X-B.Origin.X)>B.BoxExtent.X || FMath::Abs(P.Y-B.Origin.Y)>B.BoxExtent.Y) continue;
                if(Surface->LineTraceComponent(Hit,FVector(P,B.Origin.Z+B.BoxExtent.Z+500),FVector(P,B.Origin.Z-B.BoxExtent.Z-500),FCollisionQueryParams(SCENE_QUERY_STAT(StormGround),true))) {
                    Sample.Z=Found?FMath::Max(Sample.Z,Hit.ImpactPoint.Z):Hit.ImpactPoint.Z;
                    Found=true;
                }
            }
            Sample.XY=P;
            Sample.Valid=!Surfaces.IsEmpty();
            if(!Found) Sample.Z=0.;
        }
        const double Height=Sample.Z;
        const FLinearColor Base = Exposed ? FLinearColor(2.2f,.46f,.12f) : FLinearColor(.18f,1.2f,1.65f);
        const float Heights[Rows] = {-75,36,140,1450};
        const float Alpha[Rows] = {.5f,.72f,.13f,.012f};
        for(int32 J=0;J<Rows;++J)
        {
            V.Add(FVector(P.X,P.Y,Height+Heights[J]));
            Colors.Emplace(Base.R,Base.G,Base.B,Alpha[J]);
            if(!MeshBuilt && J<Rows-1)
            {
                int32 A0=I*Rows+J, B0=((I+1)%Sides)*Rows+J;
                Tri.Append({A0,B0,B0+1,A0,B0+1,A0+1});
            }
        }
    }
    if (!MeshBuilt)
    {
        Boundary->CreateMeshSection_LinearColor(0,V,Tri,{},{},Colors,{},false,false);
        MeshBuilt = true;
    }
    else Boundary->UpdateMeshSection_LinearColor(0,V,{},{},Colors,{},false);
}

void ACircuitField::Streak(FVector A,FVector B,float Width,float Time)
{
    const FVector D=B-A;
    if(D.IsNearlyZero() || FlashLifetimes.Num()>=96) return;
    Sparks->AddInstance(FTransform(D.Rotation(),(A+B)*.5,FVector(D.Size()/100,Width/100,Width/100)));
    FlashLifetimes.Add({Time,GFrameCounter});
}

void ACircuitField::Discharge_Implementation(FVector_NetQuantize Start,FVector_NetQuantizeNormal Forward,
    ECircuitDischarge Kind,const TArray<FCircuitShotHit>& Hits,uint8 Venue,UStaticMeshComponent* Weapon,UStaticMesh* ShotMesh)
{
    if(GetNetMode()==NM_DedicatedServer) return;
    const FVector Muzzle=Start, Dir=Forward;
    if(ShotSounds.IsValidIndex(int32(Kind)) && ShotSounds[int32(Kind)])
        UGameplayStatics::PlaySoundAtLocation(this,ShotSounds[int32(Kind)],Muzzle,
            FRotator::ZeroRotator,.78f,FMath::FRandRange(.94f,1.06f),0,ShotAttenuation);
    const bool Near=NearViewer(Muzzle);
    if(Near) {
        ++SeenDischarges;
        auto* Mount=Cast<UCircuitEquipmentMesh>(Weapon);
        if(Mount && ShotMesh && ShotMesh->FindSocket(TEXT("Muzzle"))) {
            // Field RPCs and the owning buggy's equipment changes arrive on
            // separate channels. Reconstruct the fired mesh on its actual
            // hardpoint if the final-charge removal happened to arrive first.
            if(Mount->GetStaticMesh()!=ShotMesh) ++RestoredWeaponKicks;
            Mount->PlayRecoil(ShotMesh,Kind==ECircuitDischarge::Scatter?7.f:Kind==ECircuitDischarge::Missile?3.f:4.5f);
            ++VisibleWeaponKicks;
            VisibleWeaponKinds|=1<<int32(Kind);
        } else ++UnresolvedWeaponKicks;
        const float Size=Kind==ECircuitDischarge::Scatter ? 1.35f : 1.f;
        Streak(Muzzle,Muzzle+Dir*52*Size,5.f*Size,.042f);
        FVector Side,Up;
        Dir.FindBestAxisVectors(Side,Up);
        const float Spin=FMath::FRandRange(0.f,2.f*PI);
        for(int I=0;I<3;++I) {
            const float Angle=Spin+I*2*PI/3;
            const FVector Radial=FMath::Cos(Angle)*Side+FMath::Sin(Angle)*Up;
            Streak(Muzzle+Dir*7,Muzzle+(Dir*31+Radial*11)*Size,3.f*Size,.03f);
        }
        AddCloud(Muzzle+Dir*23,Dir*95,FColor(255,200,95),32*Size,.96f,.065f,true);
        const auto* PC=GetWorld()->GetFirstPlayerController();
        if(PC && PC->PlayerCameraManager && FVector::DistSquared(Muzzle,PC->PlayerCameraManager->GetCameraLocation())<FMath::Square(1800.)) {
            MuzzleLight->SetWorldLocation(Muzzle+Dir*18);
            MuzzleLight->SetIntensity(5500.f*Size);
            MuzzleLight->SetVisibility(true);
            MuzzleLightLife=.045f;
        }
        AddCloud(Muzzle+Dir*25,Dir*130+FVector(0,0,54),FColor(154,149,137),27*Size,.32f,.30f);
    }
    for(const auto& Hit:Hits) {
        if((!Near && !NearViewer(Hit.End)) || Rounds.Num()>=80) continue;
        const float Distance=FVector::Distance(Muzzle,Hit.End);
        const bool Scatter=Kind==ECircuitDischarge::Scatter;
        Rounds.Add({Muzzle,Hit,0,FMath::Clamp(Distance/90000.f,.018f,.10f),
            Scatter?75.f:180.f,Scatter?1.4f:2.f,Venue});
        Tracers->AddInstance(FTransform(Dir.Rotation(),Muzzle,FVector(.012)));
    }
}

void ACircuitField::TickTracers(float Dt)
{
    for(int I=Rounds.Num()-1;I>=0;--I) {
        auto& Round=Rounds[I];
        // Short paths can otherwise expire before the first drawn frame at 30 Hz.
        Round.Age=Round.Age==0.f ? FMath::Min(Dt,Round.Travel*.8f) : Round.Age+Dt;
        if(Round.Age>=Round.Travel) {
            BulletImpact(Round.Hit,Round.Venue);
            Tracers->RemoveInstance(I);
            Rounds.RemoveAtSwap(I,EAllowShrinking::No);
            continue;
        }
        const FVector Delta=FVector(Round.Hit.End)-Round.Origin;
        const FVector Axis=Delta.GetSafeNormal();
        const double Head=Delta.Size()*(Round.Age/Round.Travel);
        const double Length=FMath::Min(double(Round.Length),Head);
        Tracers->UpdateInstanceTransform(I,FTransform(Axis.Rotation(),Round.Origin+Axis*(Head-Length*.5),
            FVector(Length,Round.Width,Round.Width)*.01),false,false);
    }
}

void ACircuitField::BulletImpact(const FCircuitShotHit& Hit,uint8 Venue)
{
    if(Hit.Surface==ECircuitImpact::Miss || !NearViewer(Hit.End)) return;
    const FVector Normal=FVector(Hit.Normal).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
    const FVector Point=FVector(Hit.End)+Normal*3;
    if(Hit.Surface==ECircuitImpact::Metal) {
        ++SeenMetalHits;
        ThrowEmbers(Point,Normal,4,480);
        AddCloud(Point,Normal*48+FVector(0,0,32),FColor(97,94,90),19,.32f,.24f);
    } else {
        ++SeenGroundHits;
        static const FColor Soil[]={FColor(153,113,75),FColor(208,223,233),FColor(134,130,123),FColor(107,91,81)};
        const FColor Tint=Hit.Surface==ECircuitImpact::Ground && Venue<UE_ARRAY_COUNT(Soil) ? Soil[Venue] : FColor(148,140,127);
        AddCloud(Point,Normal*142+FVector(0,0,44),Tint,40,.72f,.39f);
        AddCloud(Point+Normal*10,Normal*72+FVector(17,0,52),Tint,32,.40f,.61f);
    }
}

void ACircuitField::RocketTrail_Implementation(FVector_NetQuantize Tail,FVector_NetQuantize Nose)
{
    if(!NearViewer(Nose)) return;
    const FVector Exhaust=(FVector(Tail)-FVector(Nose)).GetSafeNormal();
    Streak(Nose,FVector(Nose)+Exhaust*41,8,.055f);
    AddCloud(Tail,Exhaust*82+FVector(0,0,34),FColor(164,160,149),42,.56f,.55f);
}

void ACircuitField::Tick(float Dt)
{
    Super::Tick(Dt);
    TickBlast(Dt);
    if(!Jets.IsEmpty()) TickJets(Dt);
    TickParticles(Dt);
    TickFragments(Dt);
    if(!Wind.IsEmpty()) TickClimate();
    TickTread();
    TickTracers(Dt);
    if(MuzzleLightLife>0) {
        MuzzleLightLife=FMath::Max(0.f,MuzzleLightLife-Dt);
        if(MuzzleLightLife==0) MuzzleLight->SetVisibility(false);
    }
    for(int I=FlashLifetimes.Num()-1;I>=0;--I) {
        auto& Flash=FlashLifetimes[I];
        if(Flash.CreatedFrame==GFrameCounter) continue;
        Flash.Remaining-=Dt;
        if(Flash.Remaining<=0) {
            Sparks->RemoveInstance(I);
            FlashLifetimes.RemoveAtSwap(I,EAllowShrinking::No);
        }
    }
}
