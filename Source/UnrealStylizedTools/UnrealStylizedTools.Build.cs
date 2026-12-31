using UnrealBuildTool;
public class UnrealStylizedTools : ModuleRules
{
    public UnrealStylizedTools(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine","VRLStylizedRuntime","ImageCore"});
        bool Probe = Target.Configuration == UnrealTargetConfiguration.Shipping && System.Environment.GetEnvironmentVariable("VRL_SHIPPING_PROBE") == "1";
        if (Probe) {
            PrivateDependencyModuleNames.Add("RHI");
            PublicSystemLibraries.Add("dxgi.lib");
        }
        PrivateDefinitions.Add("VRL_SHIPPING_PROBE=" + (Probe ? "1" : "0"));
    }
}
