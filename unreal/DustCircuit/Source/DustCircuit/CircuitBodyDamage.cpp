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

UCircuitBodyDamage::UCircuitBodyDamage()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/DustCircuit/Art/M_CrashWear"));
    WearMaterial=Mat.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Original(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Body"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Front(TEXT("/Game/DustCircuit/Art/SM_CrumpledFront"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rear(TEXT("/Game/DustCircuit/Art/SM_CrumpledRear"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Both(TEXT("/Game/DustCircuit/Art/SM_CrumpledBoth"));
    BodyShapes={Original.Object,Front.Object,Rear.Object,Both.Object};
}
void UCircuitBodyDamage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCircuitBodyDamage,Wear);
    DOREPLIFETIME(UCircuitBodyDamage,Livery);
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
void UCircuitBodyDamage::Mark(const FVector& Point,float Damage)
{
    const FVector P=GetOwner()->GetActorTransform().InverseTransformPosition(Point);
    auto& Center=P.X>=0 ? Wear.Front : Wear.Rear;
    auto& Radius=P.X>=0 ? Wear.FrontRadius : Wear.RearRadius;
    // Wheel contacts sit outside the narrow roll cage. Mark the adjacent body panel.
    Center=FVector(FMath::Clamp(P.X,-154.,166.),FMath::Clamp(P.Y,-58.,58.),FMath::Clamp(P.Z,62.,97.));
    Radius=FMath::Clamp(FMath::RoundToInt(36+Damage*2.3f+Radius*.35f),0,162);
    Refresh();
}
void UCircuitBodyDamage::SetHull(float Hull,float Repaired)
{
    const uint8 Next=Hull<=0 || Hull>63 ? 0 : (Hull<30 ? 2 : 1);
    if (Next==Wear.Smoke && Repaired<=0) return;
    Wear.Smoke=Next;
    if (Repaired>0)
    {
        const float Remaining=FMath::Clamp((100-Hull)/(100-Hull+Repaired),0.f,1.f);
        Wear.FrontRadius=FMath::RoundToInt(Wear.FrontRadius*Remaining);
        Wear.RearRadius=FMath::RoundToInt(Wear.RearRadius*Remaining);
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
    const int Shape=(Wear.FrontRadius>=65 ? 1:0) | (Wear.RearRadius>=65 ? 2:0);
    if (BodyShapes[Shape] && Body->GetStaticMesh()!=BodyShapes[Shape])
    {
        Body->SetStaticMesh(BodyShapes[Shape]);
        RefreshLivery();
    }
    if (!(Wear.FrontRadius || Wear.RearRadius)) { Body->SetOverlayMaterial(nullptr); return; }
    auto* MID=Cast<UMaterialInstanceDynamic>(Body->GetOverlayMaterial());
    if (!MID) { MID=UMaterialInstanceDynamic::Create(WearMaterial,Body); Body->SetOverlayMaterial(MID); }
    const auto ToBody=[&](FVector P){return FLinearColor(Body->GetComponentTransform().InverseTransformPosition(Car->GetActorTransform().TransformPosition(P)));};
    MID->SetVectorParameterValue(TEXT("A"),ToBody(Wear.Front));
    MID->SetVectorParameterValue(TEXT("B"),ToBody(Wear.Rear));
    MID->SetScalarParameterValue(TEXT("RA"),Wear.FrontRadius);
    MID->SetScalarParameterValue(TEXT("RB"),Wear.RearRadius);
}
void UCircuitBodyDamage::TickComponent(float Dt,ELevelTick Kind,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Kind,Tick);
    if (!Wear.Smoke || GetOwner()->IsHidden()) return;
    if (!Field.IsValid()) for(TActorIterator<ACircuitField> It(GetWorld());It;++It){Field=*It;break;}
    if (Field.IsValid()) Field->EngineSmoke(GetOwner()->GetActorTransform().TransformPosition(FVector(-74,0,100)),
        GetOwner()->GetVelocity(),Wear.Smoke==2);
}
