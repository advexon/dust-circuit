#include "CircuitEquipmentMesh.h"
#include "Net/UnrealNetwork.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"

UCircuitEquipmentMesh::UCircuitEquipmentMesh()
{
    SetMobility(EComponentMobility::Movable);
    SetCollisionProfileName(TEXT("NoCollision"));
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCollisionResponseToAllChannels(ECR_Ignore);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
}
void UCircuitEquipmentMesh::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DISABLE_REPLICATED_PRIVATE_PROPERTY(UStaticMeshComponent,StaticMesh);
    DOREPLIFETIME(UCircuitEquipmentMesh,Equipment);
}
void UCircuitEquipmentMesh::SetEquipment(UStaticMesh* Mesh){Equipment=Mesh;ApplyEquipment();}
void UCircuitEquipmentMesh::ApplyEquipment()
{
    auto* World=GetWorld();
    if(World && !Equipment && GetStaticMesh() && World->GetTimeSeconds()<RecoilUntil) {
        // Inventory removes the last charge immediately. Let its already-fired
        // assembly finish the same short stroke seen by the other drivers.
        World->GetTimerManager().SetTimer(RecoilTimer,this,&UCircuitEquipmentMesh::ApplyEquipment,
            FMath::Max(.001f,float(RecoilUntil-World->GetTimeSeconds())),false);
        return;
    }
    if(World) World->GetTimerManager().ClearTimer(RecoilTimer);
    SetStaticMesh(Equipment);
}

void UCircuitEquipmentMesh::PlayRecoil(UStaticMesh* ShotMesh,float Stroke)
{
    const float Now=GetWorld()->GetTimeSeconds();
    RecoilUntil=Now+.165;
    if(GetStaticMesh()!=ShotMesh) SetStaticMesh(ShotMesh);
    SetCustomPrimitiveDataFloat(0,Now);
    SetCustomPrimitiveDataFloat(1,Stroke);
    if(!Equipment) ApplyEquipment();
}

