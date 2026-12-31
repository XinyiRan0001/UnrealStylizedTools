using UnrealBuildTool;
public class UnrealStylizedToolsEditorTarget : TargetRules
{
    public UnrealStylizedToolsEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("UnrealStylizedTools");
    }
}
