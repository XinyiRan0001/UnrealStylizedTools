using UnrealBuildTool;
public class VRLStylizedRuntime : ModuleRules
{
    public VRLStylizedRuntime(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine"});
    }
}
