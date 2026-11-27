using UnrealBuildTool;

public class DustCircuitEditorTarget : TargetRules
{
    public DustCircuitEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        ExtraModuleNames.Add("DustCircuit");
    }
}
