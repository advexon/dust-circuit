using UnrealBuildTool;

public class DustCircuitTarget : TargetRules
{
    public DustCircuitTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        ExtraModuleNames.Add("DustCircuit");
    }
}
