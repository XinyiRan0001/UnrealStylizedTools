#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Containers/Ticker.h"
#include "Subsystems/WorldSubsystem.h"
#include "VRLInnerOutline.generated.h"

UENUM(BlueprintType)
enum class EVRLQuality : uint8 { Low, Medium, High, Cinematic };

UCLASS()
class VRLSTYLIZEDRUNTIME_API UVRLQualityState : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<AActor> Owner;
    EVRLQuality Tier=EVRLQuality::High;
};

UENUM()
enum class EVRLEdgeView : uint8 { Final, DepthEdges, NormalEdges, CombinedEdges };

UENUM()
enum class EVRLRimDirection : uint8 { MainLight, Manual, AllSides };

UCLASS()
class VRLSTYLIZEDRUNTIME_API AVRLInnerOutline : public AActor
{
    GENERATED_BODY()
public:
    AVRLInnerOutline();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VRL|Performance")
    EVRLQuality Quality=EVRLQuality::High;
    UFUNCTION(BlueprintCallable, Category="VRL|Performance")
    void SetVRLQuality(EVRLQuality NewQuality);
    bool HasBloomPasses() const {return BloomPasses.Num()==4;}
    virtual void PostRegisterAllComponents() override;
    virtual void UnregisterAllComponents(bool bForReregister=false) override;
    virtual void Tick(float Delta) override;
    virtual bool ShouldTickIfViewportsOnly() const override { return true; }
    void Refresh();
#if WITH_EDITOR
    bool bDebugPaused=false;
    void SetDebugPaused(bool Pause){
        if(Pause!=bDebugPaused){ bDebugPaused=Pause; Refresh(); }
    }
    virtual void PostEditChangeProperty(FPropertyChangedEvent& E) override { Super::PostEditChangeProperty(E); Refresh(); }
    virtual void PostEditUndo() override { Super::PostEditUndo(); Refresh(); }
#endif
    UPROPERTY(EditAnywhere, Category="Inner Outline") bool bInnerOutline=false;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="0",ClampMax="1")) float DepthSensitivity=.5f;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="0",ClampMax="1")) float NormalSensitivity=.5f;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="1",ClampMax="4",DisplayName="Radius (pixels)")) int32 InnerWidth=1;
    UPROPERTY(EditAnywhere, Category="Inner Outline") bool bSmoothNormalOutline=false;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="0",ClampMax="1",DisplayName="Strength",EditCondition="bSmoothNormalOutline",EditConditionHides)) float NormalSmoothing=1;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="1",ClampMax="6",DisplayName="Smooth Radius (px)",EditCondition="bSmoothNormalOutline",EditConditionHides)) int32 SmoothingRadius=3;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="1",ClampMax="150",DisplayName="Max Angle (degrees)",EditCondition="bSmoothNormalOutline",EditConditionHides)) float SmoothingAngle=65;
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin=".001",ClampMax=".1",DisplayName="Depth Limit",EditCondition="bSmoothNormalOutline",EditConditionHides)) float SmoothingDepth=.015f;
    UPROPERTY(EditAnywhere, Category="Inner Outline") FLinearColor InnerColor=FLinearColor(.0049f,.00271f,.00719f);
    UPROPERTY(EditAnywhere, Category="Inner Outline",meta=(ClampMin="0",ClampMax="1")) float InnerOpacity=.75f;
    UPROPERTY(EditAnywhere, Category="Inner Outline") EVRLEdgeView DebugView=EVRLEdgeView::Final;
    UPROPERTY(EditAnywhere, Category="Contact Shadow") bool bContactShadow=false;
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(DisplayName="Shadow Tint",HideAlphaChannel)) FLinearColor ContactTint=FLinearColor(.62f,.48f,.75f);
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(ClampMin="0",ClampMax="1",DisplayName="Strength",ToolTip="White tint leaves the original color unchanged.")) float ContactStrength=.42f;
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(ClampMin=".001",ClampMax=".5",DisplayName="Ray Length",ToolTip="Distance toward the light in meters.")) float ContactLength=.045f;
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(ClampMin=".002",ClampMax=".5",DisplayName="Depth Range",ToolTip="Maximum separation in meters. Lower to reject distant surfaces.")) float ContactThickness=.065f;
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(ClampMin=".0001",ClampMax=".02",DisplayName="Depth Bias",ToolTip="Increase to remove self-shadowing. Keep below Depth Range.")) float ContactBias=.0015f;
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(ClampMin="0",ClampMax="1",DisplayName="Softness",ToolTip="Fades the shadow toward the end of the ray.")) float ContactSoftness=.8f;
    UPROPERTY(EditAnywhere, Category="Contact Shadow",meta=(DisplayName="Protect Face & Sockets")) bool bProtectFace=true;
    UPROPERTY() TObjectPtr<class UMaterialInterface> ContactSource;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> ContactPass;
    bool ContactActive() const {return Quality>=EVRLQuality::High && bContactShadow && ContactStrength>0 && (!bInnerOutline || DebugView==EVRLEdgeView::Final);}
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light") bool bScreenRim=false;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(DisplayName="Direction")) EVRLRimDirection RimDirection=EVRLRimDirection::MainLight;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(ClampMin="-180",ClampMax="180",DisplayName="Angle (degrees)",EditCondition="RimDirection == EVRLRimDirection::Manual",EditConditionHides,ToolTip="0 lights the right edge. 90 lights the top.")) float RimAngle=45;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(DisplayName="Rim Color (HDR)",HideAlphaChannel)) FLinearColor ScreenRimColor=FLinearColor(1,.84f,.72f);
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(ClampMin="0",ClampMax="3",DisplayName="Intensity")) float ScreenRimIntensity=.65f;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(ClampMin="1",ClampMax="12",DisplayName="Width (render px)")) float ScreenRimWidth=3;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(ClampMin="0",ClampMax="1",DisplayName="Softness")) float ScreenRimSoftness=.6f;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(ClampMin=".001",ClampMax=".15",DisplayName="Depth Threshold",ToolTip="Raise to suppress shallow edges.")) float RimDepthThreshold=.015f;
    UPROPERTY(EditAnywhere, Category="Screen Space Rim Light",meta=(ToolTip="Turn off to include depth breaks between overlapping Toon surfaces.")) bool bSilhouetteOnly=true;
    UPROPERTY(EditAnywhere, Category="Hair Transparency") bool bHairTransparency=false;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom") bool bStylizedBloom=false;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom",meta=(ToolTip="Use only visible Toon emission. Turn off to include bright scene colors.")) bool bEmissionOnly=true;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom",meta=(DisplayName="Threshold",ClampMin="0",ClampMax="5")) float BloomThreshold=.5f;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom",meta=(DisplayName="Intensity",ClampMin="0",ClampMax="3")) float BloomIntensity=.8f;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom",meta=(DisplayName="Radius (render px)",ClampMin="2",ClampMax="32")) float BloomRadius=16;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom",meta=(DisplayName="Softness",ClampMin="0",ClampMax="1",ToolTip="Softens the brightness threshold.")) float BloomSoftness=.5f;
    UPROPERTY(EditAnywhere, Category="Stylized Bloom",meta=(HideAlphaChannel)) FLinearColor BloomTint=FLinearColor::White;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading") bool bColorGrading=false;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading") bool bCharacterOnly=true;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(EditCondition="bCharacterOnly",EditConditionHides,ToolTip="Empty includes all Toon actors. Match any Actor Layer or Actor Tag on a mesh actor or its parent.")) TArray<FName> CharacterLayers;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Strength",ClampMin="0",ClampMax="1")) float GradeStrength=1;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Exposure (EV)",ClampMin="-3",ClampMax="3")) float GradeExposure=0;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Contrast",ClampMin="-1",ClampMax="1")) float GradeContrast=0;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Saturation",ClampMin="-1",ClampMax="1")) float GradeSaturation=0;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Temperature",ClampMin="-1",ClampMax="1")) float GradeTemperature=0;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Tint",ClampMin="-1",ClampMax="1")) float GradeTint=0;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Shadow Color",HideAlphaChannel)) FLinearColor GradeShadow=FLinearColor::White;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Midtone Color",HideAlphaChannel)) FLinearColor GradeMidtone=FLinearColor::White;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Highlight Color",HideAlphaChannel)) FLinearColor GradeHighlight=FLinearColor::White;
    UPROPERTY(EditAnywhere, Category="Stylized Color Grading",meta=(DisplayName="Color Balance",ClampMin="-1",ClampMax="1",ToolTip="Positive values extend shadow colors into brighter tones.")) float GradeBalance=0;
    UFUNCTION(BlueprintCallable, Category="Stylized Color Grading")
    void ApplyGradePreset(int32 Index);
    void HideFeatureCopies(class USceneCaptureComponent2D* Preview) const;

private:
    bool GradeActive() const {return bColorGrading && GradeStrength>0 && (!bInnerOutline || DebugView==EVRLEdgeView::Final);}
    UPROPERTY() TObjectPtr<class UMaterialInterface> GradeSource;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> GradePass;
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> GradeCapture;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> GradeBuffer;
    bool BloomActive() const {return Quality!=EVRLQuality::Low && bStylizedBloom && BloomIntensity>0 && (!bInnerOutline || DebugView==EVRLEdgeView::Final);}
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> GlowCapture;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> GlowBuffer;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInterface>> BloomSources;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> BloomPasses;
    UPROPERTY(Transient) TMap<TWeakObjectPtr<class UMeshComponent>,TObjectPtr<class UMeshComponent>> FeatureCopies;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> FeatureMaterial;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> HiddenFeature;
    UMeshComponent* FeatureCopy(UMeshComponent* Source);
    void UpdateFeatureCopies(bool Clear=false);
    bool RevealActive() const {return bHairTransparency && (!bInnerOutline || DebugView==EVRLEdgeView::Final);}
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> FeatureCapture;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> FeatureBuffer;
    UPROPERTY() TObjectPtr<class UMaterialInterface> RevealSource;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> RevealPass;
    UPROPERTY() TObjectPtr<class UMaterialInterface> RimSource;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> RimPass;
    FTSTicker::FDelegateHandle EditorTick;
    void UpdateScreenLight();
    bool RimActive() const { return bScreenRim && ScreenRimIntensity>0 && (!bInnerOutline || DebugView==EVRLEdgeView::Final); }
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> Capture;
    UPROPERTY() TObjectPtr<class UPostProcessComponent> Composite;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInterface>> Sources;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> Passes;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> Buffer;
    virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;
    void ResetMeshLists();
    void ScanMeshes();
    double NextScan=0;
};
