using UnrealBuildTool;

public class DustCircuit : ModuleRules
{
    public DustCircuit(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "RenderCore", "Sockets" });
        if (target.bBuildEditor)
            PrivateDependencyModuleNames.Add("ImageCore");
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "ChaosVehicles", "ProceduralMeshComponent", "Json", "EnhancedInput", "RHI" });
    }
}
