#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Containers/Ticker.h"
#include "VRLLightingController.generated.h"

UCLASS(ClassGroup=(VRL),meta=(BlueprintSpawnableComponent))
class VRLSTYLIZEDRUNTIME_API UVRLLightingController : public UActorComponent
{
    GENERATED_BODY()
public:
    UVRLLightingController();
    static class ADirectionalLight* FindKey(UWorld* World);
    UFUNCTION(BlueprintCallable,Category="VRL")
    static UVRLLightingController* AddToKey(class ADirectionalLight* Key);
    UFUNCTION(BlueprintCallable,Category="VRL")
    void ApplyLightingPreset(int32 Index);
    UFUNCTION(BlueprintCallable,Category="VRL")
    void RestoreOriginalKey();
    void Refresh();
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Real-time Cast Shadow",meta=(DisplayName="Enable Real-time Cast Shadow"))
    bool bRealTimeCastShadow=false;
    UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Real-time Cast Shadow",meta=(EditCondition="bRealTimeCastShadow"))
    TSoftObjectPtr<AActor> ShadowFocus;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Real-time Cast Shadow",meta=(DisplayName="Capture Width (cm)",ClampMin="10",ClampMax="20000",EditCondition="bRealTimeCastShadow"))
    float ShadowWidth=500.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Real-time Cast Shadow",meta=(DisplayName="Caster Distance (cm)",ClampMin="10",ClampMax="50000",EditCondition="bRealTimeCastShadow"))
    float ShadowReach=1500.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Real-time Cast Shadow",meta=(DisplayName="Depth Bias (cm)",ClampMin="0",ClampMax="20",EditCondition="bRealTimeCastShadow"))
    float ShadowBias=.35f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Real-time Cast Shadow",meta=(DisplayName="Edge Softness (texels)",ClampMin="0",ClampMax="4",EditCondition="bRealTimeCastShadow"))
    float ShadowSoftness=1.f;
    void CaptureKey();
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
    virtual void TickComponent(float Delta,ELevelTick Type,FActorComponentTickFunction* Tick) override;
#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& E) override;
    virtual void PostEditUndo() override;
#endif
    UPROPERTY(EditAnywhere,Category="Controller",meta=(DisplayName="Enable Fill and Rim")) bool bAccents=true;
    UPROPERTY(EditAnywhere,Category="Key Light",meta=(DisplayName="Color",HideAlphaChannel)) FLinearColor KeyColor=FLinearColor::White;
    UPROPERTY(EditAnywhere,Category="Key Light",meta=(DisplayName="Intensity",ClampMin="0")) float KeyIntensity=1;
    UPROPERTY(EditAnywhere,Category="Key Light",meta=(DisplayName="Shadow Strength",ClampMin="0",ClampMax="1")) float KeyShadow=1;
    UPROPERTY(EditAnywhere,Category="Key Light",meta=(DisplayName="Yaw",ClampMin="-180",ClampMax="180")) float KeyYaw=0;
    UPROPERTY(EditAnywhere,Category="Key Light",meta=(DisplayName="Elevation",ClampMin="-90",ClampMax="90")) float KeyElevation=35;
    UPROPERTY(EditAnywhere,Category="Fill Light",meta=(DisplayName="Fill Light",EditCondition="bAccents")) bool bFillEnabled=true;
    UPROPERTY(EditAnywhere,Category="Fill Light",meta=(DisplayName="Color",HideAlphaChannel,EditCondition="bAccents && bFillEnabled",EditConditionHides)) FLinearColor FillColor=FLinearColor::White;
    UPROPERTY(EditAnywhere,Category="Fill Light",meta=(DisplayName="Intensity",ClampMin="0",ClampMax="2",EditCondition="bAccents && bFillEnabled",EditConditionHides)) float FillIntensity=.24f;
    UPROPERTY(EditAnywhere,Category="Fill Light",meta=(DisplayName="Yaw Offset",ClampMin="-180",ClampMax="180",EditCondition="bAccents && bFillEnabled",EditConditionHides)) float FillYaw=65;
    UPROPERTY(EditAnywhere,Category="Fill Light",meta=(DisplayName="Elevation",ClampMin="-90",ClampMax="90",EditCondition="bAccents && bFillEnabled",EditConditionHides)) float FillElevation=15;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Rim Light",EditCondition="bAccents")) bool bRimEnabled=true;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Color",HideAlphaChannel,EditCondition="bAccents && bRimEnabled",EditConditionHides)) FLinearColor RimColor=FLinearColor::White;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Intensity",ClampMin="0",ClampMax="3",EditCondition="bAccents && bRimEnabled",EditConditionHides)) float RimIntensity=.65f;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Yaw Offset",ClampMin="-180",ClampMax="180",EditCondition="bAccents && bRimEnabled",EditConditionHides)) float RimYaw=-120;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Elevation",ClampMin="-90",ClampMax="90",EditCondition="bAccents && bRimEnabled",EditConditionHides)) float RimElevation=25;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Width",ClampMin=".02",ClampMax="1",EditCondition="bAccents && bRimEnabled",EditConditionHides)) float RimWidth=.32f;
    UPROPERTY(EditAnywhere,Category="Rim Light",meta=(DisplayName="Softness",ClampMin="0",ClampMax="1",EditCondition="bAccents && bRimEnabled",EditConditionHides)) float RimSoftness=.45f;
private:
    UPROPERTY() TObjectPtr<class UMaterialParameterCollection> Collection;
    UPROPERTY() bool bCaptured=false;
    UPROPERTY() FColor OriginalColor=FColor::White;
    UPROPERTY() float OriginalPower=1;
    UPROPERTY() float OriginalShadow=1;
    UPROPERTY() FRotator OriginalRotation=FRotator::ZeroRotator;
    FTSTicker::FDelegateHandle EditorTick;
    double NextLightScan=0;
    TArray<TWeakObjectPtr<class ULightComponent>> SceneLights;
    bool bPublished=false;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class USceneCaptureComponent2D> ShadowCapture;
    UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> ShadowMap;
    uint64 LastShadowFrame=MAX_uint64;
    double NextCasterCheck=0;
    void StopShadow();
    void UpdateShadow(bool Active);
    void ReadKey();
    void WriteKey(bool Rotate,bool Photometry);
    void Publish(bool Enabled);
};
