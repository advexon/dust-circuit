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
