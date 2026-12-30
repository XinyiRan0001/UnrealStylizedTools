#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VRLDeformationOutline.generated.h"

class USkeletalMeshComponent;
class FColorVertexBuffer;

struct VRLSTYLIZEDRUNTIME_API FVRLEdgeStrain
{
    struct FEdge { int32 A,B;float Length; };
    TArray<FEdge> Edges;
    TArray<float> Values,Weights,Sum;
    void Init(const TArray<FVector3f>& Rest,const TArray<uint32>& Indices);
    void Evaluate(const TArray<FVector3f>& Positions,float Sensitivity,float Blend);
};

UCLASS(ClassGroup=(VRL),meta=(BlueprintSpawnableComponent))
class VRLSTYLIZEDRUNTIME_API UVRLDeformationOutline : public UActorComponent
{
    GENERATED_BODY()
public:
    UVRLDeformationOutline();
    UPROPERTY(EditAnywhere,Category="Deformation") TObjectPtr<USkeletalMeshComponent> Target;
    UPROPERTY(EditAnywhere,Category="Deformation") bool bEnabled=true;
    UPROPERTY(EditAnywhere,Category="Deformation",meta=(ClampMin="1",ClampMax="12")) float Sensitivity=4;
    UPROPERTY(EditAnywhere,Category="Deformation",meta=(ClampMin="0",ClampMax="30")) float Smoothing=12;
    UPROPERTY(EditAnywhere,Category="Deformation",meta=(ClampMin="5",ClampMax="60")) float UpdatesPerSecond=30;
    UPROPERTY(VisibleAnywhere,Transient,Category="Deformation") FString Status;
    UFUNCTION(CallInEditor,Category="Deformation") void CaptureReferencePose();
    UFUNCTION(CallInEditor,Category="Deformation") void ResetReferencePose();
    virtual void TickComponent(float Dt,ELevelTick Kind,FActorComponentTickFunction* Fn) override;
    virtual void OnRegister()override;
    virtual void OnUnregister()override;
    void Release();
    bool Sample(USkeletalMeshComponent* Mesh,float Dt,bool Capture=false);
    void CopySettings(const UVRLDeformationOutline* Source);
private:
    FVRLEdgeStrain Field;
    TArray<FVector3f> Positions;
    TArray<FMatrix44f> Matrices;
    TArray<uint32> Indices;
    TArray<FColor> Colors;
    TWeakObjectPtr<USkeletalMeshComponent> Bound;
    TWeakObjectPtr<UObject> Asset;
    FColorVertexBuffer* Owned=nullptr;
    int32 Level=INDEX_NONE;
    float Time=0,Previous=0;
    bool bReference=false;
};
