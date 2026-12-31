using UnrealBuildTool;
public class UnrealStylizedToolsTarget : TargetRules
{
    public UnrealStylizedToolsTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("UnrealStylizedTools");
    }
}
