#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "VRLAdditivePreview.generated.h"

UCLASS(Transient, NotBlueprintable)
class UVRLAdditivePreview : public UAnimInstance
{
    GENERATED_BODY()
public:
    void Sample(UAnimSequence* Layer,float Time,UAnimSequence* Base,float BaseTime,float Weight);
    float SampleTime=-1;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
