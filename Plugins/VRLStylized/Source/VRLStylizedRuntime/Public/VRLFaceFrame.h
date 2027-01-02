#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Components/ActorComponent.h"
#include "VRLFaceFrame.generated.h"

class USkeletalMeshComponent;

USTRUCT()
struct VRLSTYLIZEDRUNTIME_API FVRLHairPart
{
    GENERATED_BODY()
    UPROPERTY() TSoftObjectPtr<class UMeshComponent> Mesh;
    UPROPERTY() TArray<int32> Slots;
    bool operator==(const FVRLHairPart& B)const{return Mesh==B.Mesh && Slots==B.Slots;}
};

UCLASS(ClassGroup=(VRL),meta=(BlueprintSpawnableComponent))
class VRLSTYLIZEDRUNTIME_API UVRLFaceFrame : public UActorComponent
{
    GENERATED_BODY()
public:
    UVRLFaceFrame();
    UPROPERTY(EditAnywhere,Category="Face") TObjectPtr<USkeletalMeshComponent> Target;
    UPROPERTY(EditAnywhere,Category="Face") FName HeadBone=TEXT("Head");
    UPROPERTY(EditAnywhere,Category="Face") FName LeftEye=TEXT("Eye_L");
    UPROPERTY(EditAnywhere,Category="Face") FName RightEye=TEXT("Eye_R");
    UPROPERTY(EditAnywhere,Category="Face") FName NeckBone=TEXT("Neck");
    UPROPERTY(EditAnywhere,Category="Face") bool FlipForward=false;
    UPROPERTY(EditInstanceOnly,Category="Face") TSoftObjectPtr<class ADirectionalLight> FollowLight;
    UPROPERTY(EditInstanceOnly,Category="Dynamic Hair") TSoftObjectPtr<class UMeshComponent> HairSource;
    UPROPERTY(EditInstanceOnly,Category="Dynamic Hair") bool DynamicHair=false;
    // Empty Parts keeps legacy single-mesh bindings intact.
    UPROPERTY() TArray<FVRLHairPart> HairParts;
    UPROPERTY() TObjectPtr<class UMaterialInterface> HairMaterial;
    UPROPERTY() TObjectPtr<class UMaterialInterface> CasterMaterial;
    bool HasHairSource() const;
    uint64 GetHairCaptureCount() const {return HairCaptureCount;}
    UPROPERTY() int32 HairSlot=INDEX_NONE;
    UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> EditorMask;
    bool IsCapturingHair() const {return Capture!=nullptr && !bHairPaused;}
    UPROPERTY(VisibleInstanceOnly,Category="Hair Normals") TArray<TSoftObjectPtr<class UMeshComponent>> NormalReceivers;
    UPROPERTY(VisibleInstanceOnly,Category="Face") bool bUseAnchors=false;
    UPROPERTY() FVector LocalA=FVector::ZeroVector;
    UPROPERTY() FVector LocalB=FVector::ZeroVector;
    UPROPERTY() FVector LocalUp=FVector::UpVector;
    void SetAnchors(FVector A,FVector B,FVector Up);
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") bool DynamicFacialSDF=false;
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") float LipMotionStrength=1.f;
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") float LipVolume=1.f;
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") float JawInfluence=1.f;
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") float ExpressionSmoothing=.035f;
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") float LipCenter=.21f;
    UPROPERTY(EditAnywhere,Category="Dynamic Facial SDF") float LipSpan=.018f;
    int DetectMouth();
    FName PreviewMouthName()const;
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable,Category="Dynamic Facial SDF")
    void PreviewMouthWeight(FName Shape,float Weight,bool RemoveZero=true);
#endif
    int MouthCount()const{return MouthNames.Num();}
    void CopyMouthSettings(const UVRLFaceFrame& Other);
    bool Refresh();
    // Shared by calibration, manual anchor suggestions and the compatibility checker.
    static FName FindAnchor(const TArray<FName>& Names,FName Role);
    static TArray<FName> AnchorNames(class USkinnedMeshComponent* Mesh);
    bool Detect();
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
    virtual void TickComponent(float,ELevelTick,FActorComponentTickFunction*) override;
private:
#if WITH_EDITOR
    FTSTicker::FDelegateHandle EditorTick;
    FVector LastDirection=FVector::ZeroVector;
#endif
    TWeakObjectPtr<class USkeletalMesh> MouthAsset;
    TMap<FName,uint8> MouthNames;
    FVector4f MouthState=FVector4f(0,0,0,0);
    double MouthTime=0;
    TArray<float> MouthBackup;
    void UpdateMouth(USkeletalMeshComponent* M);
    void ReleaseMouth();
    TWeakObjectPtr<USkeletalMeshComponent> Bound;
    TArray<float> Original;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class USceneCaptureComponent2D> Capture;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class UMaterialInstanceDynamic> LiveMI;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class UMaterialInterface> ParentMI;
    UPROPERTY(Transient,DuplicateTransient) TArray<TObjectPtr<UMeshComponent>> HairCopies;
    TArray<FVRLHairPart> ActiveParts;
    TArray<TWeakObjectPtr<UMeshComponent>> ActiveMeshes;
    UMeshComponent* MakeHairCopy(UMeshComponent* Source,const TArray<int32>& Slots);
    int32 LiveSlot=INDEX_NONE;
    // Keep the runtime material bound while paused so animated parameters survive.
    bool bHairPaused=false;
    TArray<FTransform> LastHairPose;
    TArray<FTransform> CurrentHairPose;
    uint64 CaptureFrame=MAX_uint64;
    uint64 HairCaptureCount=0;
    uint64 NextIdleRefresh=0;
    bool bHairWasOffscreen=false;
    TArray<float> FaceScratch;
    TArray<float> MouthScratch;
    void StopHair();
    bool UpdateHair(const FVector& Origin,const FVector& Right,const FVector& Forward);
    TMap<TWeakObjectPtr<UMeshComponent>,TArray<float>> SavedNormals;
    void ClearFrame();
};
