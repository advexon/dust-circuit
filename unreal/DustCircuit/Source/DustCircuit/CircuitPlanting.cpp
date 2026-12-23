#include "CircuitPlanting.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#if WITH_EDITOR
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"

// This editor-only pin is hidden from the 5.5 Python enum.
static FAutoConsoleCommand BindCanopyWind(TEXT("Circuit.BindCanopyWind"),
    TEXT("Bind the named leaf displacement on the loaded broadleaf material."),
    FConsoleCommandDelegate::CreateLambda([] {
        auto* Material=FindObject<UMaterial>(nullptr,
            TEXT("/Game/DustCircuit/Districts/Art/Verge/M_Broadleaf.M_Broadleaf"));
        if (!Material) return;
        for (UMaterialExpression* Expression:Material->GetExpressions()) {
            auto* Node=Cast<UMaterialExpressionCustom>(Expression);
            if (Node && Node->Description==TEXT("Leaf tip displacement")) {
                Material->GetEditorOnlyData()->WorldPositionOffset.Connect(0,Node);
                UE_LOG(LogTemp,Display,TEXT("CANOPY_WIND_BOUND"));
                return;
            }
        }
    }));
// Sinks the terrain skirt outside the harbour wall so open water can meet the quay.
static FAutoConsoleCommand BindShoreline(TEXT("Circuit.BindShoreline"),
    TEXT("Bind the named shoreline displacement on the loaded port ground material."),
    FConsoleCommandDelegate::CreateLambda([] {
        auto* Material=FindObject<UMaterial>(nullptr,
            TEXT("/Game/DustCircuit/Districts/Art/M_Field_Ground_port.M_Field_Ground_port"));
        if (!Material) return;
        for (UMaterialExpression* Expression:Material->GetExpressions()) {
            auto* Node=Cast<UMaterialExpressionCustom>(Expression);
            if (Node && Node->Description==TEXT("Shoreline drop")) {
                Material->GetEditorOnlyData()->WorldPositionOffset.Connect(0,Node);
                UE_LOG(LogTemp,Display,TEXT("SHORELINE_BOUND"));
                return;
            }
        }
    }));
#endif


ACircuitPlanting::ACircuitPlanting()
{
    PrimaryActorTick.bCanEverTick = false;
    Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Plants"));
    SetRootComponent(Instances);
    Instances->SetMobility(EComponentMobility::Static);
    Instances->SetCollisionProfileName(TEXT("NoCollision"));
    Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Instances->SetGenerateOverlapEvents(false);
    Instances->SetCanEverAffectNavigation(false);
    Instances->SetCastShadow(false);
    Instances->bAffectDistanceFieldLighting = false;
}

void ACircuitPlanting::BeginPlay()
{
    Super::BeginPlay();
    if(!ActorHasTag(TEXT("CircuitTree")) || GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    // The falling copy uses a movable, non-instanced vertex factory. Prepare
    // that pipeline once per species before a first collision on a cold GPU.
    auto* Falling=NewObject<UStaticMeshComponent>(this);
    Falling->SetMobility(EComponentMobility::Movable);
    Falling->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Falling->SetStaticMesh(Instances->GetStaticMesh());
    Falling->PrecachePSOs();
}
