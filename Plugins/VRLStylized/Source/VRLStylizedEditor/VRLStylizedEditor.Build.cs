using UnrealBuildTool;
public class VRLStylizedEditor : ModuleRules
{
    public VRLStylizedEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "VRLStylizedRuntime","Core","CoreUObject","Engine","Slate","SlateCore","UnrealEd",
            "DeveloperToolSettings","PropertyEditor","ToolMenus","LevelEditor","AssetTools","AssetRegistry","ContentBrowser","InputCore","AppFramework"
        });
    }
}


