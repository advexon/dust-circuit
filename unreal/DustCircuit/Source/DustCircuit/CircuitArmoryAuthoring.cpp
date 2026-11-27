#if WITH_EDITOR
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTransform.h"

// UE 5.5 hides the world-position-offset pin from the editor Python enum.
// Connect the finished local-to-world node during asset import only.
static FAutoConsoleCommand BindWeaponRecoil(TEXT("Circuit.BindWeaponRecoil"),
    TEXT("Connect the cosmetic slide in the loaded armory material."),
    FConsoleCommandDelegate::CreateLambda([] {
        auto* Material=FindObject<UMaterial>(nullptr,TEXT("/Game/DustCircuit/Armory/M_ArmoryFinish.M_ArmoryFinish"));
        if(!Material) return;
        for(UMaterialExpression* Expression:Material->GetExpressions()) {
            if(Expression && Expression->IsA<UMaterialExpressionTransform>()) {
                Material->GetEditorOnlyData()->WorldPositionOffset.Connect(0,Expression);
                UE_LOG(LogTemp,Display,TEXT("ARMORY_RECOIL_BOUND"));
                return;
            }
        }
    }));
#endif
