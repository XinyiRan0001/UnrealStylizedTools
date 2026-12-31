#include "VRLAdditivePreview.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"

// FClipPreview keeps both assets alive throughout the synchronous capture.
struct FVRLAdditiveProxy final : FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;
    UAnimSequence* Layer=nullptr;
    UAnimSequence* Base=nullptr;
    float Time=0,BaseTime=0,Weight=1;
    virtual bool Evaluate(FPoseContext& Output) override
    {
        Output.ResetToRefPose();
        FAnimationPoseData Pose(Output);
        if(Base)Base->GetAnimationPose(Pose,FAnimExtractContext(double(BaseTime)));
        if(Layer && Weight>0){
            FCompactPose Bones;
            FBlendedCurve Curves;
            UE::Anim::FStackAttributeContainer Attributes;
            Bones.SetBoneContainer(&Output.Pose.GetBoneContainer());
            Curves.InitFrom(Output.Curve);
            FAnimationPoseData Delta(Bones,Curves,Attributes);
            Layer->GetAnimationPose(Delta,FAnimExtractContext(double(Time)));
            FAnimationRuntime::AccumulateAdditivePose(Pose,Delta,Weight,Layer->AdditiveAnimType);
            Output.Pose.NormalizeRotations();
        }
        return true;
    }
};
FAnimInstanceProxy* UVRLAdditivePreview::CreateAnimInstanceProxy(){return new FVRLAdditiveProxy(this);}
void UVRLAdditivePreview::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy){delete static_cast<FVRLAdditiveProxy*>(Proxy);}
void UVRLAdditivePreview::Sample(UAnimSequence* Layer,float Time,UAnimSequence* Base,float BaseTime,float Weight)
{
    auto& Proxy=GetProxyOnGameThread<FVRLAdditiveProxy>();
    Proxy.Layer=Layer;
    Proxy.Time=Time;
    Proxy.Base=Base;
    Proxy.BaseTime=BaseTime;
    Proxy.Weight=Weight;
    SampleTime=Time;
}
