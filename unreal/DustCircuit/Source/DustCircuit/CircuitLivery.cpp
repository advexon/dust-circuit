#include "CircuitLivery.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
    struct FPaint
    {
        const TCHAR* Name;
        const TCHAR* Slug;
        FColor Color;
    };

    const FPaint Paints[] = {
        {TEXT("Factory"), nullptr, FColor(55, 80, 103)},
        {TEXT("Foundry"), TEXT("Foundry"), FColor(233, 88, 35)},
        {TEXT("Breakwater"), TEXT("Breakwater"), FColor(16, 175, 166)},
        {TEXT("Alpine"), TEXT("Alpine"), FColor(232, 231, 212)},
        {TEXT("Night Signal"), TEXT("NightSignal"), FColor(135, 68, 199)}
    };
    static_assert(UE_ARRAY_COUNT(Paints) == CircuitLivery::Count);

    struct FPanel
    {
        FName SlotName;
        FName FactoryMaterial;
        const TCHAR* AssetSuffix;
    };

    // The doors and hood share texture atlases with the seat and suspension.
    // The replacement textures change only the exterior islands of those atlases.
    const FPanel Panels[] = {
        {TEXT("M_Offroad_Veh_Body"), TEXT("MI_OffroadCar_Main"), TEXT("")},
        {TEXT("M_Offroad_Veh_Seats"), TEXT("MI_OffroadCar_Seats"), TEXT("_Side")},
        {TEXT("M_Offroad_Veh_Suspension"), TEXT("MI_OffroadCar_Suspension"), TEXT("_Hood")}
    };

    int32 FindSlot(const UStaticMesh* Mesh, const FPanel& Panel)
    {
        const int32 NamedSlot = Mesh->GetMaterialIndex(Panel.SlotName);
        if (NamedSlot != INDEX_NONE) return NamedSlot;
        // Geometry Script can regenerate the slot names on crumpled shells.
        for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
        {
            const UMaterialInterface* Original = Mesh->GetMaterial(Slot);
            if (Original && Original->GetFName() == Panel.FactoryMaterial) return Slot;
        }
        return INDEX_NONE;
    }

    FString MaterialPath(const FPaint& Paint, const FPanel& Panel)
    {
        const FString Asset = FString::Printf(TEXT("MI_Livery_%s%s"), Paint.Slug, Panel.AssetSuffix);
        return FString::Printf(TEXT("/Game/DustCircuit/Liveries/%s.%s"), *Asset, *Asset);
    }
}

int32 CircuitLivery::Clamp(int32 Index)
{
    return (Index >= 0 && Index < Count) ? Index : 0;
}

const TCHAR* CircuitLivery::Name(int32 Index)
{
    return Paints[Clamp(Index)].Name;
}

FLinearColor CircuitLivery::Swatch(int32 Index)
{
    return FLinearColor::FromSRGBColor(Paints[Clamp(Index)].Color);
}

bool CircuitLivery::Apply(UStaticMeshComponent* Chassis, int32 Index)
{
    const UStaticMesh* Mesh = Chassis ? Chassis->GetStaticMesh() : nullptr;
    if (!Mesh) return false;

    const FPaint& Paint = Paints[Clamp(Index)];
    int32 Slots[UE_ARRAY_COUNT(Panels)];
    UMaterialInterface* Materials[UE_ARRAY_COUNT(Panels)] = {};
    for (int32 P = 0; P < UE_ARRAY_COUNT(Panels); ++P)
    {
        Slots[P] = FindSlot(Mesh, Panels[P]);
        if (Slots[P] == INDEX_NONE) return false;
        if (Paint.Slug)
        {
            Materials[P] = LoadObject<UMaterialInterface>(nullptr, *MaterialPath(Paint, Panels[P]));
            if (!Materials[P]) return false;
        }
    }
    for (int32 P = 0; P < UE_ARRAY_COUNT(Panels); ++P)
        Chassis->SetMaterial(Slots[P], Materials[P]);
    return true;
}

bool CircuitLivery::Matches(const UStaticMeshComponent* Chassis, int32 Index)
{
    const UStaticMesh* Mesh = Chassis ? Chassis->GetStaticMesh() : nullptr;
    if (!Mesh || Index != Clamp(Index)) return false;
    const FPaint& Paint = Paints[Index];
    for (const FPanel& Panel : Panels)
    {
        const int32 Slot = FindSlot(Mesh, Panel);
        if (Slot == INDEX_NONE) return false;
        const UMaterialInterface* Actual = Chassis->GetMaterial(Slot);
        if (!Actual) return false;
        if (Paint.Slug ? Actual->GetPathName() != MaterialPath(Paint, Panel)
                       : Actual != Mesh->GetMaterial(Slot))
            return false;
    }
    return true;
}
