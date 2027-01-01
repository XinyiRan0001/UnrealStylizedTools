#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "ShippingProbe.inl"
#include "BrowComparison.inl"
class FVRLSampleGame final : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLBrowTest")) || FParse::Param(FCommandLine::Get(),TEXT("VRLEyeLightTest")))
            FWorldDelegates::OnWorldPostActorTick.AddStatic(&VRLBrowTest::Tick);
#endif
#if VRL_SHIPPING_PROBE
        FWorldDelegates::OnWorldPostActorTick.AddStatic(&VRLCheck::Tick);
#endif
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FVRLSampleGame, UnrealStylizedTools, "UnrealStylizedTools");
