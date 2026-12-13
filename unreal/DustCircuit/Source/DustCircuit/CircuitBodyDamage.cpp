#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "CircuitLivery.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WheeledVehiclePawn.h"

namespace
{
    constexpr uint8 NoseFold=28;
    constexpr uint8 RearFold=24;
}

UCircuitBodyDamage::UCircuitBodyDamage()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/DustCircuit/Art/M_CrashWear"));
    WearMaterial=Mat.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Hardware(TEXT("/Game/DustCircuit/Grid/SM_RallyTrim"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TrimFront(TEXT("/Game/DustCircuit/Grid/SM_RallyTrimFront"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TrimRear(TEXT("/Game/DustCircuit/Grid/SM_RallyTrimRear"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TrimBoth(TEXT("/Game/DustCircuit/Grid/SM_RallyTrimBoth"));
    TrimShapes={Hardware.Object,TrimFront.Object,TrimRear.Object,TrimBoth.Object};
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Original(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Body"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Front(TEXT("/Game/DustCircuit/Art/SM_CrumpledFront"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rear(TEXT("/Game/DustCircuit/Art/SM_CrumpledRear"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Both(TEXT("/Game/DustCircuit/Art/SM_CrumpledBoth"));
    BodyShapes={Original.Object,Front.Object,Rear.Object,Both.Object};
}

void UCircuitBodyDamage::BeginPlay()
{
    Super::BeginPlay();
    if(GetNetMode()==NM_DedicatedServer || !TrimShapes[0] || Trim.IsValid()) return;
    // Only the switches replicate. Every viewer builds one local mesh with a
    // shared material, no separate light actors or additional tick functions.
    auto* Part=NewObject<UStaticMeshComponent>(GetOwner());
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    // Prepare the common damaged panel and wear overlay pipelines while the
    // grid is loading. Otherwise D3D12 can hide the body on the first impact
    // until the new mesh's draw state is ready. No extra registered meshes.
    if(const auto* Car=Cast<AWheeledVehiclePawn>(GetOwner()); Car && Car->IsLocallyControlled() && WearMaterial) {
        Part->SetStaticMesh(BodyShapes[1]);
        Part->SetOverlayMaterial(WearMaterial);
        Part->PrecachePSOs();
        Part->SetStaticMesh(TrimShapes[1]);
        Part->PrecachePSOs();
        Part->SetOverlayMaterial(nullptr);
    }
    Part->SetStaticMesh(TrimShapes[0]);
    Part->SetupAttachment(GetOwner()->GetRootComponent());
    Part->SetCullDistance(16000.f);
    GetOwner()->AddInstanceComponent(Part);
    Part->RegisterComponent();
    Trim=Part;
    RefreshLamps();
    if(Wear.FrontRadius || Wear.RearRadius) Refresh();
}

void UCircuitBodyDamage::SetLampInputs(bool Braking,bool Reversing)
{
    const uint8 Next=(Braking ? StopLamp : 0) | (Reversing ? ReverseLamp : 0);
    if(Next==Lamps) return;
    Lamps=Next;
    RefreshLamps();
}

void UCircuitBodyDamage::RefreshLamps()
{
    if(auto* Part=Trim.Get()) {
        Part->SetCustomPrimitiveDataFloat(0,(Lamps&StopLamp) ? 1.f : 0.f);
        Part->SetCustomPrimitiveDataFloat(1,(Lamps&ReverseLamp) ? 1.f : 0.f);
        Part->SetCustomPrimitiveDataFloat(2,(Lamps&PowerOff) ? 1.f : 0.f);
    }
}

void UCircuitBodyDamage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCircuitBodyDamage,Wear);
    DOREPLIFETIME(UCircuitBodyDamage,Livery);
    DOREPLIFETIME(UCircuitBodyDamage,Lamps);
}
UCircuitBodyDamage* UCircuitBodyDamage::Install(AWheeledVehiclePawn* Car,int32 Index)
{
    auto* Body=Car->FindComponentByClass<UCircuitBodyDamage>();
    if(!Body)
    {
        Body=NewObject<UCircuitBodyDamage>(Car);
        Car->AddInstanceComponent(Body);
        Body->RegisterComponent();
    }
    Body->SetLivery(Index);
    return Body;
}
void UCircuitBodyDamage::SetLivery(int32 Index)
{
    const uint8 NewLivery=CircuitLivery::Clamp(Index);
    if(Livery==NewLivery && ChassisBody.IsValid()) return;
    Livery=NewLivery;
    RefreshLivery();
    GetOwner()->ForceNetUpdate();
}
void UCircuitBodyDamage::RefreshLivery()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    if(!ChassisBody.IsValid()) ChassisBody=FindChassis(Cast<AWheeledVehiclePawn>(GetOwner()));
    CircuitLivery::Apply(ChassisBody.Get(),Livery);
}
bool UCircuitBodyDamage::HasExpectedLivery() const
{
    return CircuitLivery::Matches(FindChassis(Cast<AWheeledVehiclePawn>(GetOwner())),Livery);
}
void UCircuitBodyDamage::Mark(const FVector& Point,float Damage,float Abrasion)
{
    if(Damage<=0.f) return;
    const FVector P=GetOwner()->GetActorTransform().InverseTransformPosition(Point);
    auto& Center=P.X>=0 ? Wear.Front : Wear.Rear;
    auto& Radius=P.X>=0 ? Wear.FrontRadius : Wear.RearRadius;
    auto& Crush=P.X>=0 ? Wear.FrontCrush : Wear.RearCrush;
    // The bumper shells deform only under direct load at their ends. A
    // sideswipe across the middle of the cage cannot fold the entire hood.
    const float End=FMath::Clamp(float((FMath::Abs(P.X)-55.)/80.),0.f,1.f);
    Crush=FMath::Min(255,Crush+FMath::RoundToInt(2.f*End*FMath::Max(0.f,Damage-Abrasion)));

    // Two local wear patches stay with the vehicle across shape changes.
    // Overlapping hits grow the existing patch. A tiny new scratch elsewhere
    // must not move a deep scar to the opposite corner or uncrumple the shell.
    const FVector Panel(FMath::Clamp(P.X,-179.,199.),FMath::Clamp(P.Y,-68.,68.),FMath::Clamp(P.Z,52.,107.));
    const float Fresh=19.f+13.f*FMath::Sqrt(Damage);
    if(Radius && FVector::DistSquared(Center,Panel)<FMath::Square(.6f*(Fresh+Radius)))
    {
        const float Area=FMath::Square(Fresh), Total=Area+FMath::Square(float(Radius));
        Center=FMath::Lerp(FVector(Center),Panel,Area/Total);
        Radius=FMath::Min(145,FMath::RoundToInt(FMath::Sqrt(Total)));
    }
    else if(Fresh>Radius)
    {
        Center=Panel;
        Radius=FMath::Min(145,FMath::RoundToInt(Fresh));
    }
    Refresh();
}
void UCircuitBodyDamage::SetHull(float Hull,float Repaired)
{
    if(Hull<=0.f) { Lamps=PowerOff; RefreshLamps(); }
    else if(Lamps&PowerOff) SetLampInputs(false,false);
    const uint8 Next=Hull<=0 || Hull>63 ? 0 : (Hull<30 ? 2 : 1);
    if (Next==Wear.Smoke && Repaired<=0) return;
    Wear.Smoke=Next;
    if (Repaired>0)
    {
        const float Remaining=FMath::Clamp((100-Hull)/(100-Hull+Repaired),0.f,1.f);
        Wear.FrontCrush=FMath::RoundToInt(Wear.FrontCrush*Remaining);
        Wear.RearCrush=FMath::RoundToInt(Wear.RearCrush*Remaining);
        const float RadiusScale=FMath::Sqrt(Remaining);
        Wear.FrontRadius=FMath::RoundToInt(Wear.FrontRadius*RadiusScale);
        Wear.RearRadius=FMath::RoundToInt(Wear.RearRadius*RadiusScale);
    }
    Refresh();
}
bool UCircuitBodyDamage::HasVisibleWear() const
{
    return ChassisBody.IsValid() && ChassisBody->GetOverlayMaterial() && (Wear.FrontRadius || Wear.RearRadius);
}
UStaticMeshComponent* UCircuitBodyDamage::FindChassis(const AWheeledVehiclePawn* Car)
{
    if(!Car) return nullptr;
    const auto& Shapes=GetDefault<UCircuitBodyDamage>()->BodyShapes;
    TInlineComponentArray<UStaticMeshComponent*> Parts(Car);
    for(auto* Part:Parts)
        if(Part->GetStaticMesh() && Shapes.Contains(Part->GetStaticMesh()))return Part;
    return nullptr;
}
void UCircuitBodyDamage::Refresh()
{
    if (GetNetMode()==NM_DedicatedServer) return;
    SetComponentTickInterval(Wear.Smoke==2 ? .13f : .28f);
    SetComponentTickEnabled(Wear.Smoke>0);
    auto* Car=Cast<AWheeledVehiclePawn>(GetOwner());
    if (!Car || !WearMaterial) return;
    if(!ChassisBody.IsValid())ChassisBody=FindChassis(Car);
    auto* Body=ChassisBody.Get();
    if (!Body) return;
    const int Shape=(Wear.FrontCrush>=NoseFold ? 1:0) | (Wear.RearCrush>=RearFold ? 2:0);
    if(auto* Part=Trim.Get(); Part && TrimShapes[Shape] && Part->GetStaticMesh()!=TrimShapes[Shape])
        Part->SetStaticMesh(TrimShapes[Shape]);
    if (BodyShapes[Shape] && Body->GetStaticMesh()!=BodyShapes[Shape])
    {
        Body->SetStaticMesh(BodyShapes[Shape]);
        RefreshLivery();
    }
    const auto ApplyWear=[&](UStaticMeshComponent* Part,bool Hardware)
    {
        if(!Part) return;
        if(!(Wear.FrontRadius || Wear.RearRadius)) { Part->SetOverlayMaterial(nullptr); return; }
        auto* MID=Cast<UMaterialInstanceDynamic>(Part->GetOverlayMaterial());
        if(!MID) {
            MID=UMaterialInstanceDynamic::Create(WearMaterial,Part);
            // Keep the distant silhouette, cull the extra translucent pass.
            Part->SetOverlayMaterialMaxDrawDistance(6000.f);
            Part->SetOverlayMaterial(MID);
        }
        // Match the baked inward shift on the guard and engine cage. The
        // painted panels are narrower and sit inside the tubular trim.
        const auto LocalPatch=[&](FVector P)
        {
            if(!Hardware) {
                P.X=FMath::Clamp(P.X,-154.,166.);
                P.Y=FMath::Clamp(P.Y,-58.,58.);
            }
            if(Shape & (P.X>0 ? 1:2)) {
                const double Blend=FMath::SmoothStep(0.,100.,FMath::Abs(P.X)-(P.X>0?62.:57.));
                P.X-=FMath::Sign(P.X)*Blend*(25.+8.*FMath::Cos(P.Y*.055));
                P.Z+=8.*Blend;
            }
            return FLinearColor(Part->GetComponentTransform().InverseTransformPosition(Car->GetActorTransform().TransformPosition(P)));
        };
        MID->SetVectorParameterValue(TEXT("A"),LocalPatch(Wear.Front));
        MID->SetVectorParameterValue(TEXT("B"),LocalPatch(Wear.Rear));
        MID->SetScalarParameterValue(TEXT("RA"),Wear.FrontRadius);
        MID->SetScalarParameterValue(TEXT("RB"),Wear.RearRadius);
    };
    ApplyWear(Body,false);
    ApplyWear(Trim.Get(),true);
}
void UCircuitBodyDamage::TickComponent(float Dt,ELevelTick Kind,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Kind,Tick);
    if (!Wear.Smoke || GetOwner()->IsHidden()) return;
    if (!Field.IsValid()) for(TActorIterator<ACircuitField> It(GetWorld());It;++It){Field=*It;break;}
    const double Offset=Wear.RearCrush>=RearFold ? Wear.Rear.Y*.6 : 0.;
    if (Field.IsValid()) Field->EngineSmoke(GetOwner()->GetActorTransform().TransformPosition(FVector(-74,Offset,100)),
        GetOwner()->GetVelocity(),Wear.Smoke==2);
}
