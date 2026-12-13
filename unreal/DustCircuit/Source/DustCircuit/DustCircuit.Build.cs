using UnrealBuildTool;

public class DustCircuit : ModuleRules
{
    public DustCircuit(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("MeshDescription");
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "RenderCore", "Sockets", "UMG", "ImageCore", "AudioMixer", "PhysicsCore" });
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "ChaosVehicles", "ProceduralMeshComponent", "Json", "EnhancedInput", "RHI" });
    }
}
