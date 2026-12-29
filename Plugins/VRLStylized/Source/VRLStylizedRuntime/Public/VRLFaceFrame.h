#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Components/ActorComponent.h"
#include "VRLFaceFrame.generated.h"

class USkeletalMeshComponent;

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
    UPROPERTY() int32 HairSlot=INDEX_NONE;
    UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> EditorMask;
    bool IsCapturingHair() const {return Capture!=nullptr;}
    UPROPERTY(VisibleInstanceOnly,Category="Hair Normals") TArray<TSoftObjectPtr<class UMeshComponent>> NormalReceivers;
    bool Refresh();
    bool Detect();
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
    virtual void TickComponent(float,ELevelTick,FActorComponentTickFunction*) override;
private:
#if WITH_EDITOR
    FTSTicker::FDelegateHandle EditorTick;
    FVector LastDirection=FVector::ZeroVector;
#endif
    TWeakObjectPtr<USkeletalMeshComponent> Bound;
    TArray<float> Original;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class USceneCaptureComponent2D> Capture;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class UMaterialInstanceDynamic> LiveMI;
    UPROPERTY(Transient,DuplicateTransient) TObjectPtr<class UMaterialInterface> ParentMI;
    TWeakObjectPtr<UMeshComponent> LastSource;
    int32 LiveSlot=INDEX_NONE;
    uint64 CaptureFrame=MAX_uint64;
    void StopHair();
    bool UpdateHair(const FVector& Origin,const FVector& Right,const FVector& Forward);
    TMap<TWeakObjectPtr<UMeshComponent>,TArray<float>> SavedNormals;
    void ClearFrame();
};
