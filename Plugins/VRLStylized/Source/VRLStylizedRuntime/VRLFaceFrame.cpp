#include "VRLFaceFrame.h"
#include "VRLInnerOutline.h"
#include "UObject/Package.h"
#include "HAL/IConsoleManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/DirectionalLight.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Modules/ModuleManager.h"
IMPLEMENT_MODULE(FDefaultModuleImpl, VRLStylizedRuntime)

namespace {
TAutoConsoleVariable<int32> VRLIdleHair(TEXT("r.VRL.IdleHairFrames"),8,
    TEXT("Maximum stationary hair capture interval in frames. 4 restores the original cadence. 1 captures every tick."));
TAutoConsoleVariable<int32> VRLHiddenHair(TEXT("r.VRL.OffscreenHairFrames"),24,
    TEXT("Stationary hair refresh limit outside the main view. 0 disables the offscreen extension."));
TAutoConsoleVariable<int32> VRLPriority(TEXT("r.VRL.PrioritizeFacePSO"),1,
    TEXT("Prioritize pending render pipelines for visible face and fringe components at registration."));
void PrioritizeVRLMesh(UMeshComponent* Mesh){
#if UE_WITH_PSO_PRECACHING
    if(IsValid(Mesh) && Mesh->IsRegistered() && Mesh->IsVisible() && !Mesh->bHiddenInGame && Mesh->IsPSOPrecaching())
        Mesh->CheckPSOPrecachingAndBoostPriority(EPSOPrecachePriority::Highest);
#endif
}
}

UVRLFaceFrame::UVRLFaceFrame()
{
    bTickInEditor=true;
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
}
TArray<FName> UVRLFaceFrame::AnchorNames(USkinnedMeshComponent* Mesh)
{
    TArray<FName> Names;
    if(Mesh){
        Mesh->GetBoneNames(Names);
        for(auto N:Mesh->GetAllSocketNames())Names.AddUnique(N);
    }
    return Names;
}

FName UVRLFaceFrame::FindAnchor(const TArray<FName>& Names,FName Role)
{
    // Prefer exact, unprefixed deform bones. Reject tied candidates and eyelid / IK controls.
    static const TMap<FName,TArray<FString>> Roles={
        {TEXT("Head"),{TEXT("head"),TEXT("head01"),TEXT("headbone"),TEXT("bipchead"),TEXT("\u982d"),TEXT("\u5934")}},
        {TEXT("Neck"),{TEXT("neck"),TEXT("neck01"),TEXT("neck1"),TEXT("bipcneck"),TEXT("\u9996"),TEXT("\u8116\u5b50")}},
        {TEXT("LeftEye"),{TEXT("eyel"),TEXT("lefteye"),TEXT("eyeleft"),TEXT("leye"),TEXT("eyeballl"),TEXT("leyeball"),TEXT("lefteyeball"),TEXT("bipleye"),TEXT("adjlfaceeye"),TEXT("\u5de6\u76ee"),TEXT("\u5de6\u773c")}},
        {TEXT("RightEye"),{TEXT("eyer"),TEXT("righteye"),TEXT("eyeright"),TEXT("reye"),TEXT("eyeballr"),TEXT("reyeball"),TEXT("righteyeball"),TEXT("bipreye"),TEXT("adjrfaceeye"),TEXT("\u53f3\u76ee"),TEXT("\u53f3\u773c")}}
    };
    const auto* Keys=Roles.Find(Role);
    if(!Keys)return NAME_None;
    int Best=0; FName Result;
    for(FName Name:Names){
        FString S=Name.ToString().ToLower();
        int32 Cut;
        if(S.FindLastChar(':',Cut) || S.FindLastChar('|',Cut))S=S.Mid(Cut+1);
        for(const TCHAR* Sep:{TEXT(" "),TEXT("_"),TEXT("-"),TEXT(".")})S.ReplaceInline(Sep,TEXT(""));
        if(S.Contains(TEXT("ctrl")) || S.Contains(TEXT("eyelid")) || S.Contains(TEXT("brow")) || S.StartsWith(TEXT("ik")))continue;
        int Score=0;
        for(const auto& K:*Keys){
            if(S==K)Score=4;
            else if(S.EndsWith(K))Score=FMath::Max(Score,2);
            else if(S.EndsWith(K+TEXT("socket")) || S.EndsWith(K+TEXT("joint")) || S.EndsWith(K+TEXT("jnt")))Score=FMath::Max(Score,1);
        }
        if(Score>Best){Best=Score;Result=Name;}
        else if(Score==Best && Result!=Name)Result=NAME_None;
    }
    return Result;
}

bool UVRLFaceFrame::Detect()
{
    if(!Target)return false;
    auto Names=AnchorNames(Target);
    auto Resolve=[&](FName Current,FName Role){
        return !Current.IsNone() && Target->DoesSocketExist(Current)?Current:FindAnchor(Names,Role);
    };
    FName H=Resolve(HeadBone,TEXT("Head")),N=Resolve(NeckBone,TEXT("Neck"));
    FName A=Resolve(LeftEye,TEXT("LeftEye")),B=Resolve(RightEye,TEXT("RightEye"));
    if(H.IsNone() || A.IsNone() || B.IsNone() || A==B || H==A || H==B ||
       Target->GetSocketLocation(A).Equals(Target->GetSocketLocation(B),.001))return false;
    auto OldHead=HeadBone,OldA=LeftEye,OldB=RightEye,OldN=NeckBone;
    const bool Manual=bUseAnchors;
    HeadBone=H;NeckBone=N;LeftEye=A;RightEye=B;bUseAnchors=false;
    if(Refresh())return true;
    HeadBone=OldHead;LeftEye=OldA;RightEye=OldB;NeckBone=OldN;bUseAnchors=Manual;
    Refresh();
    return false;
}
void UVRLFaceFrame::SetAnchors(FVector A,FVector B,FVector Up){
    if(!Target || !Target->DoesSocketExist(HeadBone))return;
    auto H=Target->GetSocketTransform(HeadBone);
    LocalA=H.InverseTransformPosition(A);LocalB=H.InverseTransformPosition(B);
    LocalUp=H.InverseTransformVectorNoScale(Up).GetSafeNormal();bUseAnchors=true;
}
void UVRLFaceFrame::StopHair()
{
    if(IsValid(Capture)) Capture->DestroyComponent();
    Capture=nullptr;
    bHairPaused=false;
    LastHairPose.Reset();
    NextIdleRefresh=0;
    bHairWasOffscreen=false;
    CurrentHairPose.Reset();
    if(LiveMI && Bound.IsValid() && Bound->GetMaterial(LiveSlot)==LiveMI)
        Bound->SetMaterial(LiveSlot,ParentMI);
    LiveMI=nullptr;
    ParentMI=nullptr;
    for(auto Copy:HairCopies)if(IsValid(Copy))Copy->DestroyComponent();
    HairCopies.Reset();
    ActiveParts.Reset();
    ActiveMeshes.Reset();
    LiveSlot=INDEX_NONE;
    CaptureFrame=MAX_uint64;
}

bool UVRLFaceFrame::HasHairSource() const
{
    if(HairParts.IsEmpty())return HairSource.IsValid();
    for(const auto& Part:HairParts)if(Part.Mesh.IsValid() && Part.Slots.Num())return true;
    return false;
}

UMeshComponent* UVRLFaceFrame::MakeHairCopy(UMeshComponent* Source,const TArray<int32>& Slots)
{
    if(!CasterMaterial)return nullptr;
    UMeshComponent* Copy=nullptr;
    if(auto* S=Cast<USkeletalMeshComponent>(Source)){
        auto* Sk=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        Sk->SetSkeletalMesh(S->GetSkeletalMeshAsset());
        Sk->bDisableClothSimulation=true;
        Sk->SetLeaderPoseComponent(S);
        Copy=Sk;
    }else if(auto* Static=Cast<UStaticMeshComponent>(Source)){
        auto* Sm=NewObject<UStaticMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        Sm->SetStaticMesh(Static->GetStaticMesh());
        Copy=Sm;
    }
    if(!Copy)return nullptr;
    Copy->SetGenerateOverlapEvents(false);
    Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Copy->SetCanEverAffectNavigation(false);
    Copy->SetCastShadow(false);
    Copy->SetVisibleInSceneCaptureOnly(true);
    Copy->SetOverlayMaterial(nullptr,true,0);
    Copy->SetWorldTransform(Source->GetComponentTransform());
    auto* Hidden=UMaterialInstanceDynamic::Create(CasterMaterial,Copy);
    Hidden->SetScalarParameterValue(TEXT("Caster"),0.f);
    for(int32 I=0;I<Copy->GetNumMaterials();++I)
        Copy->SetMaterial(I,Slots.Contains(I)?CasterMaterial.Get():static_cast<UMaterialInterface*>(Hidden));
    Copy->RegisterComponentWithWorld(GetWorld());
    return Copy;
}

bool UVRLFaceFrame::UpdateHair(const FVector& Origin,const FVector& Right,const FVector& Forward)
{
    auto* M=Bound.Get();
    auto* World=GetWorld();
    if(!DynamicHair || !World || World->GetNetMode()==NM_DedicatedServer ||
        !EditorMask || HairSlot<0 || HairSlot>=M->GetNumMaterials()){
        if(Capture) StopHair();
        return false;
    }
    // Keep shader bindings intact while asynchronous DX12 pipeline work completes.
    if(World->IsGameWorld() && !Capture && !M->GetSceneProxy() && M->IsPSOPrecaching()){
        if(VRLPriority.GetValueOnGameThread())PrioritizeVRLMesh(M);
        return false;
    }
    TArray<FVRLHairPart> Visible;
    auto Add=[&](const FVRLHairPart& Part){
        auto* S=Part.Mesh.Get();
        if(!IsValid(S) || !S->IsRegistered() || !S->IsVisible() || S->GetWorld()!=World ||
           (World->IsGameWorld() && S->bHiddenInGame))return;
        auto Valid=Part;
        Valid.Slots.RemoveAll([&](int32 I){return I<0 || I>=S->GetNumMaterials() || (S==M && I==HairSlot);});
        if(!Valid.Slots.IsEmpty())Visible.Add(MoveTemp(Valid));
    };
    if(HairParts.IsEmpty()){
        if(auto* S=HairSource.Get();S && S!=M){
            FVRLHairPart Legacy;Legacy.Mesh=S;
            for(int32 I=0;I<S->GetNumMaterials();++I)Legacy.Slots.Add(I);
            Add(Legacy);
        }
    }else for(const auto& P:HairParts)Add(P);
    if(Visible.IsEmpty()){if(Capture)StopHair();return false;}
    if(Capture && (ActiveParts!=Visible || LiveSlot!=HairSlot || !Capture->IsRegistered() ||
        (LiveMI && M->GetMaterial(LiveSlot)!=LiveMI))) StopHair();
    if(Capture)for(int32 I=0;I<Visible.Num();++I)
        if(ActiveMeshes[I].Get()!=Visible[I].Mesh.Get() ||
           (HairCopies[I]!=nullptr && !IsValid(HairCopies[I]))){StopHair();break;}
    auto* Material=M->GetMaterial(HairSlot);
    float Enabled=0;
    UTexture* Map=nullptr;
    if(!Material || !Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeEnabled")),Enabled)
        || Enabled<.5f || !Material->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeLive")),Map)
        || Map!=(LiveMI && Capture ? Capture->TextureTarget.Get() : EditorMask.Get())){
        if(Capture) StopHair();
        return false;
    }
    const auto* State=World->GetSubsystem<UVRLQualityState>();
    const auto Tier=State && State->Owner.IsValid()?State->Tier:EVRLQuality::High;
    const int Pixels=128 << int(Tier);
    if(!Capture){
        auto* RT=EditorMask.Get();
        LiveSlot=HairSlot;
        ActiveParts=Visible;
        if(World->IsGameWorld()){
            // Runtime copies keep characters independent even with a shared parent material.
            RT=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
            RT->ClearColor=FLinearColor::Black;
            RT->bAutoGenerateMips=true;
            RT->InitCustomFormat(Pixels,Pixels,PF_B8G8R8A8,true);
            RT->UpdateResourceImmediate(true);
            ParentMI=Material;
            // An existing MID cannot reliably parent a second MID. Preserve the
            // supplied uniforms but keep each runtime render target private.
            UMaterialInterface* Base=Material;
            while(auto* Instance=Cast<UMaterialInstanceDynamic>(Base))Base=Instance->Parent;
            if(!Base){StopHair();return false;}
            LiveMI=UMaterialInstanceDynamic::Create(Base,this);
            if(Base!=Material)LiveMI->CopyMaterialUniformParameters(Material);
            LiveMI->SetTextureParameterValue(TEXT("FringeLive"),RT);
            M->SetMaterial(HairSlot,LiveMI);
        }
        Capture=NewObject<USceneCaptureComponent2D>(GetOwner()?static_cast<UObject*>(GetOwner()):this,NAME_None,RF_Transient|RF_DuplicateTransient);
        Capture->bCaptureEveryFrame=false;
        Capture->bCaptureOnMovement=false;
        Capture->ProjectionType=ECameraProjectionMode::Orthographic;
        Capture->bAutoCalculateOrthoPlanes=false;
        Capture->CaptureSource=SCS_SceneColorHDR;
        Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Capture->TextureTarget=RT;
        Capture->ShowFlags.SetLighting(false);
        Capture->ShowFlags.SetDynamicShadows(false);
        Capture->ShowFlags.SetAtmosphere(false);
        Capture->ShowFlags.SetFog(false);
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->PostProcessSettings.bOverride_UserFlags=true;
        Capture->PostProcessSettings.UserFlags=0x56524F;
        for(const auto& Part:ActiveParts){
            auto* Source=Part.Mesh.Get();
            ActiveMeshes.Add(Source);
            const bool Filter=Part.Slots.Num()!=Source->GetNumMaterials();
            auto* Copy=Filter?MakeHairCopy(Source,Part.Slots):nullptr;
            if(Filter && !Copy){StopHair();return false;}
            HairCopies.Add(Copy);
            Capture->ShowOnlyComponent(Copy?Copy:Source);
        }
        Capture->RegisterComponentWithWorld(World);
    }
    if(World->IsGameWorld()){
        // Never discard the MID here. Gameplay may hold it and raise strength again.
        float Strength=1.f;
        Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeStrength")),Strength);
        if(Strength<=0.f || !M->IsVisible() || M->bHiddenInGame ||
           (M->GetOwner() && M->GetOwner()->IsHidden())){
            bHairPaused=true;
            return false;
        }
        if(auto* RT=Capture->TextureTarget.Get();RT && RT->SizeX!=Pixels){
            RT->ResizeTarget(Pixels,Pixels);
            CaptureFrame=MAX_uint64;
        }
        if(bHairPaused){
            bHairPaused=false;
            CaptureFrame=MAX_uint64;
        }
        if(CaptureFrame!=GFrameCounter){
            int Interval=FMath::Clamp(VRLIdleHair.GetValueOnGameThread(),1,60);
            if(Interval>1){
                if(Tier==EVRLQuality::Low)Interval=FMath::Max(16,Interval);
                if(Tier==EVRLQuality::Medium)Interval=FMath::Max(12,Interval);
                if(Tier==EVRLQuality::Cinematic)Interval=1;
            }
            const int Hidden=FMath::Clamp(VRLHiddenHair.GetValueOnGameThread(),0,120);
            const bool Offscreen=Hidden>0 && World->GetTimeSeconds()-M->GetLastRenderTimeOnScreen()>.35;
            if(Offscreen && Interval>1)Interval=FMath::Max(Interval,Hidden);
            const bool Reentered=bHairWasOffscreen && !Offscreen;
            bHairWasOffscreen=Offscreen;
            CurrentHairPose.Reset();
            CurrentHairPose.Emplace(FRotationMatrix::MakeFromXY(-Forward,-Right).ToQuat(),Origin,FVector(Right.Size()));
            for(const auto& Ref:ActiveMeshes){
                auto* Source=Ref.Get();
                CurrentHairPose.Add(Source->GetComponentTransform());
                if(auto* Skin=Cast<USkinnedMeshComponent>(Source)){
                    if(auto* Leader=Skin->LeaderPoseComponent.Get())Skin=Leader;
                    CurrentHairPose.Append(Skin->GetComponentSpaceTransforms());

                    // Cloth and morphs can change silhouettes independently from bone motion.
                    if(auto* Skel=Cast<USkeletalMeshComponent>(Source)){
                        if(Skel->GetSkeletalMeshAsset() && Skel->GetSkeletalMeshAsset()->HasActiveClothingAssets())
                            Interval=FMath::Min(Interval,4);
                        CurrentHairPose.Emplace(FQuat::Identity,FVector(Skel->ActiveMorphTargets.Num(),0,0));
                        if(Skel->ActiveMorphTargets.Num())Interval=1;
                    }
                }
            }
            // Bound reuse for non-bone changes such as material or cloth animation.
            // Force a second capture after registration while render proxies settle.
            if(!Reentered && CaptureFrame!=MAX_uint64 && GFrameCounter<NextIdleRefresh &&
               GFrameCounter-CaptureFrame<uint64(Interval) &&
               CurrentHairPose.Num()==LastHairPose.Num()){
                bool Same=true;
                for(int32 I=0;I<CurrentHairPose.Num();++I){
                    if(!CurrentHairPose[I].Equals(LastHairPose[I],1.e-6)){Same=false;break;}
                }
                if(Same)return true;
            }
            // Offset idle refreshes across instances. Changed poses always render this frame.
            const uint64 Phase=uint64(GetUniqueID())%Interval;
            NextIdleRefresh=GFrameCounter+1+(Phase+Interval-(GFrameCounter+1)%Interval)%Interval;
            if(CaptureFrame!=MAX_uint64)Swap(CurrentHairPose,LastHairPose);
            else LastHairPose.Reset();
        }
    }
    if(CaptureFrame!=GFrameCounter){
        for(int32 I=0;I<HairCopies.Num();++I)if(auto* Copy=HairCopies[I].Get())
            Copy->SetWorldTransform(ActiveMeshes[I]->GetComponentTransform());
        CaptureFrame=GFrameCounter;
        const float Width=Right.Size()*3.4f;
        Capture->OrthoWidth=Width;
        Capture->SetWorldLocationAndRotation(Origin+Forward*Width,FRotationMatrix::MakeFromXY(-Forward,-Right).Rotator());
        Capture->CaptureScene();
        ++HairCaptureCount;
    }
    return true;
}

namespace {
enum EMouthShape : uint8 { UnknownMouth, OpenA, WideI, RoundU, OpenE, RoundO, JawOpen, Smile, Seal };
EMouthShape MouthShape(FString N){
    N=N.ToLower().Replace(TEXT("_"),TEXT("")).Replace(TEXT("."),TEXT("")).Replace(TEXT("-"),TEXT(""));
    if(N.EndsWith(TEXT("jawopen")) || N.EndsWith(TEXT("mouthopen")))return JawOpen;
    if(N.Contains(TEXT("mouthsmile")) || N.EndsWith(TEXT("mthjoy")) || N.EndsWith(TEXT("mthfun")) || N==TEXT("smile"))return Smile;
    if(N.EndsWith(TEXT("mouthclose")) || N.EndsWith(TEXT("mthclose")))return Seal;
    if(N.Contains(TEXT("mouthpucker")) || N.EndsWith(TEXT("visemeu")))return RoundU;
    if(N.Contains(TEXT("mouthfunnel")) || N.EndsWith(TEXT("visemeo")))return RoundO;
    if(N.EndsWith(TEXT("visemeaa")))return OpenA;
    if(N.EndsWith(TEXT("visemeee")) || N.Contains(TEXT("mouthstretch")))return WideI;
    for(auto Prefix:{TEXT("fclmth"),TEXT("mouth"),TEXT("viseme"),TEXT("vrcv")}){
        const int Pos=N.Find(Prefix,ESearchCase::CaseSensitive,ESearchDir::FromEnd);
        if(Pos!=INDEX_NONE){N=N.Mid(Pos+FCString::Strlen(Prefix));break;}
    }
    if(N==TEXT("a") || N==TEXT("aa"))return OpenA;
    if(N==TEXT("i") || N==TEXT("ih"))return WideI;
    if(N==TEXT("u") || N==TEXT("ou"))return RoundU;
    if(N==TEXT("e") || N==TEXT("ee"))return OpenE;
    if(N==TEXT("o") || N==TEXT("oh"))return RoundO;
    return UnknownMouth;
}
}
int UVRLFaceFrame::DetectMouth(){
    MouthNames.Reset();
    MouthAsset=Target?Target->GetSkeletalMeshAsset():nullptr;
    if(MouthAsset.IsValid())for(UMorphTarget* Morph:MouthAsset->GetMorphTargets()){
        if(!Morph)continue;
        auto Kind=MouthShape(Morph->GetName());
        if(Kind!=UnknownMouth)MouthNames.Add(Morph->GetFName(),Kind);
    }
    MouthState=FVector4f(0,0,0,0);MouthTime=0;
    return MouthNames.Num();
}
FName UVRLFaceFrame::PreviewMouthName()const{
    for(uint8 Type:{OpenA,JawOpen,RoundO,OpenE,WideI,RoundU,Smile})
        for(auto& Pair:MouthNames)if(Pair.Value==Type)return Pair.Key;
    return NAME_None;
}
#if WITH_EDITOR
void UVRLFaceFrame::PreviewMouthWeight(FName Shape,float Weight,bool RemoveZero){
    auto* Part=Target.Get();
    if(!Part || !Part->GetWorld() || Part->GetWorld()->WorldType!=EWorldType::Editor || !Part->GetSkeletalMeshAsset())return;
    int32 Index=INDEX_NONE;
    auto* Morph=Part->GetSkeletalMeshAsset()->FindMorphTargetAndIndex(Shape,Index);
    if(!Morph || Index==INDEX_NONE)return;
    Part->SetMorphTarget(Shape,Weight,RemoveZero);
    if(Part->LeaderPoseComponent.IsValid())Part->UpdateFollowerComponent();
    else Part->RefreshBoneTransforms();
    // Idle editor components can skip animation evaluation entirely.
    if(Part->MorphTargetWeights.IsValidIndex(Index)){
        if(FMath::IsNearlyZero(Weight))Part->ActiveMorphTargets.Remove(Morph);
        else Part->ActiveMorphTargets.Add(Morph,Index);
        Part->MorphTargetWeights[Index]=Weight;
    }
    Part->MarkRenderDynamicDataDirty();
    Refresh();
    if(Weight==1.f)UE_LOG(LogTemp,Display,TEXT("VRL preview %s: %d deltas, %d active, disabled=%d, leader=%d"),*Shape.ToString(),Morph->GetMorphTargetDeltas(0).Num(),Part->ActiveMorphTargets.Num(),int(Part->bDisableMorphTarget),int(Part->LeaderPoseComponent.IsValid()));
}
#endif
void UVRLFaceFrame::CopyMouthSettings(const UVRLFaceFrame& Other){
    DynamicFacialSDF=Other.DynamicFacialSDF;
    LipMotionStrength=Other.LipMotionStrength;LipVolume=Other.LipVolume;JawInfluence=Other.JawInfluence;
    ExpressionSmoothing=Other.ExpressionSmoothing;LipCenter=Other.LipCenter;LipSpan=Other.LipSpan;
}
void UVRLFaceFrame::ReleaseMouth(){
    if(Bound.IsValid() && MouthBackup.Num())Bound->SetCustomPrimitiveDataFloatArray(24,MouthBackup);
    MouthBackup.Reset();MouthTime=0;MouthState=FVector4f(0,0,0,0);
}
void UVRLFaceFrame::UpdateMouth(USkeletalMeshComponent* M){
    if(!DynamicFacialSDF){if(MouthBackup.Num())ReleaseMouth();return;}
    if(MouthAsset.Get()!=M->GetSkeletalMeshAsset())DetectMouth();
    if(!MouthNames.Num()){ReleaseMouth();return;}
    const auto& Data=M->GetCustomPrimitiveData().Data;
    if(!MouthBackup.Num())for(int I=24;I<30;++I)MouthBackup.Add(Data.IsValidIndex(I)?Data[I]:0.f);
    float W[Seal+1]={};
    for(const auto& Pair:M->ActiveMorphTargets){
        if(!Pair.Key || !M->MorphTargetWeights.IsValidIndex(Pair.Value))continue;
        if(auto* Id=MouthNames.Find(Pair.Key->GetFName()))W[*Id]=FMath::Max(W[*Id],FMath::Clamp(M->MorphTargetWeights[Pair.Value],0.f,1.f));
    }
    for(const auto& Pair:M->GetMorphTargetCurves())
        if(auto* Id=MouthNames.Find(Pair.Key))W[*Id]=FMath::Max(W[*Id],FMath::Clamp(Pair.Value,0.f,1.f));
    const float Open=FMath::Max(W[JawOpen],FMath::Min(1.f,W[OpenA]+.18f*W[WideI]+.32f*W[RoundU]+.52f*W[OpenE]+.73f*W[RoundO]))*(1-W[Seal]);
    const float Round=FMath::Min(1.f,W[RoundU]+W[RoundO]);
    const float Spread=FMath::Min(1.f,W[Smile]+W[WideI]+.5f*W[OpenE]);
    FVector4f Desired(Open,Round,Spread,W[Smile]);
    const double Now=FPlatformTime::Seconds();
    float Alpha=MouthTime==0 || ExpressionSmoothing<=0?1.f:1.f-FMath::Exp(-float(Now-MouthTime)/ExpressionSmoothing);
    MouthTime=Now;
    MouthState+=(Desired-MouthState)*Alpha;
    for(int I=0;I<4;++I)if(FMath::Abs(MouthState[I]-Desired[I])<.0001f)MouthState[I]=Desired[I];
    const float Scale=FMath::Clamp(LipMotionStrength,0.f,2.f)*FMath::Clamp(LipSpan,.005f,.08f);
    MouthScratch={4.f+FMath::Clamp(LipCenter,0.f,1.f),FMath::Clamp(LipSpan,.005f,.08f),
        Scale*(.44f*MouthState.X+.32f*MouthState.W),
        Scale*(1.55f*MouthState.X*FMath::Clamp(JawInfluence,0.f,2.f)-.18f*MouthState.W),
        Scale*(.42f*MouthState.Y-.20f*MouthState.Z)*FMath::Clamp(LipVolume,0.f,2.f),
        Scale*(.34f*MouthState.Z-.18f*MouthState.Y)};
    M->SetCustomPrimitiveDataFloatArray(24,MouthScratch);
}
void UVRLFaceFrame::ClearFrame()
{
    for(auto& Item:SavedNormals)
        if(auto* Part=Item.Key.Get()) Part->SetCustomPrimitiveDataFloatArray(0,Item.Value);
    SavedNormals.Reset();
    StopHair();
    if(Bound.IsValid() && Original.Num()) Bound->SetCustomPrimitiveDataFloatArray(12,Original);
    ReleaseMouth();
    Bound.Reset();
    Original.Reset();
}
bool UVRLFaceFrame::Refresh()
{
    auto* M=Target.Get();
    if(Bound.Get()!=M) ClearFrame();
    if(!IsValid(M) || !M->DoesSocketExist(HeadBone) || (!bUseAnchors && (!M->DoesSocketExist(LeftEye) || !M->DoesSocketExist(RightEye))))
    {ClearFrame();return false;}
    auto H=M->GetSocketTransform(HeadBone);
    const FVector A=bUseAnchors?H.TransformPosition(LocalA):M->GetSocketLocation(LeftEye);
    const FVector B=bUseAnchors?H.TransformPosition(LocalB):M->GetSocketLocation(RightEye);
    FVector R=B-A;
    const FVector Head=M->GetSocketLocation(HeadBone);
    FVector Up=M->GetBoneIndex(NeckBone)>=0 ? Head-M->GetSocketLocation(NeckBone) : M->GetUpVector();
    if(bUseAnchors)Up=H.TransformVectorNoScale(LocalUp);
    FVector F=FVector::CrossProduct(R,Up).GetSafeNormal();
    if(R.Size()<.001 || F.IsNearlyZero()){ClearFrame();return false;}
    if(FlipForward){F=-F;R=-R;}
    if(!Bound.IsValid())
    {
        Bound=M;
        const auto& Data=M->GetCustomPrimitiveData().Data;
        for(int32 i=12;i<=23;++i) Original.Add(Data.IsValidIndex(i)?Data[i]:0.f);
    }
    FaceScratch=Original;
    auto& Values=FaceScratch;
    auto Put=[&Values](int32 I,FVector V){Values[I]=V.X;Values[I+1]=V.Y;Values[I+2]=V.Z;};
    Put(0,(A+B)*.5-M->Bounds.Origin);
    Put(4,R);
    // Direction is normalized in the shader. Length two selects live coverage.
    Put(8,UpdateHair((A+B)*.5,R,F)?F*2.:F);
    // Spare alpha channels of the three reserved face vectors.
    const auto* Sun=FollowLight.Get();
    FVector L=Sun ? -Sun->GetActorForwardVector() : FVector::ZeroVector;
#if WITH_EDITOR
    LastDirection=L;
#endif
    Values[3]=L.X; Values[7]=L.Y; Values[11]=L.Z;
    M->SetCustomPrimitiveDataFloatArray(12,Values);
    UpdateMouth(M);
    // The same eye frame drives every bound piece, regardless of its pivot.
    for(auto It=SavedNormals.CreateIterator();It;++It){
        auto* Part=It.Key().Get();
        if(!Part || !NormalReceivers.ContainsByPredicate([Part](const auto& Ref){return Ref.Get()==Part;})){
            if(Part) Part->SetCustomPrimitiveDataFloatArray(0,It.Value());
            It.RemoveCurrent();
        }
    }
    for(auto& Ref:NormalReceivers){
        auto* Part=Ref.Get();
        if(!IsValid(Part) || Part->GetWorld()!=GetWorld() || !Part->IsRegistered()) continue;
        if(!SavedNormals.Contains(Part)){
            const auto& Data=Part->GetCustomPrimitiveData().Data;
            bool Busy=false;
            for(int32 I=0;I<12;++I) if(Data.IsValidIndex(I) && Data[I]!=0) Busy=true;
            if(Busy) continue;
            SavedNormals.Add(Part).Init(0.f,12);
        }
        Put(0,(A+B)*.5-Part->Bounds.Origin);
        Put(8,F);
        Values[3]=Values[7]=Values[11]=0;
        Part->SetCustomPrimitiveDataFloatArray(0,Values);
    }
    return true;
}
void UVRLFaceFrame::OnRegister()
{
    Super::OnRegister();
#if WITH_EDITOR
    // Editor worlds can skip component ticks while the viewport is idle.
    if(GetWorld() && GetWorld()->WorldType==EWorldType::Editor && !EditorTick.IsValid())
        EditorTick=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float){
            const auto* Light=FollowLight.Get();
            const FVector Dir=Light ? -Light->GetActorForwardVector() : FVector::ZeroVector;
            if(DynamicFacialSDF || MouthBackup.Num() || bUseAnchors || DynamicHair || Capture || NormalReceivers.Num() || SavedNormals.Num() || !Dir.Equals(LastDirection,1.e-6)) Refresh();
            return true;
        }));
#endif
    if(!Target && GetOwner()) Target=GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
    if(GetWorld() && GetWorld()->IsGameWorld() && GetWorld()->GetNetMode()!=NM_DedicatedServer && VRLPriority.GetValueOnGameThread()){
        PrioritizeVRLMesh(Target.Get());
        if(DynamicHair){
            PrioritizeVRLMesh(HairSource.Get());
            for(auto& Part:HairParts)PrioritizeVRLMesh(Part.Mesh.Get());
        }
    }
    if(!DynamicHair) Refresh();
}
void UVRLFaceFrame::OnUnregister()
{
#if WITH_EDITOR
    FTSTicker::GetCoreTicker().RemoveTicker(EditorTick);
    EditorTick.Reset();
#endif
    ClearFrame();
    Super::OnUnregister();
}
void UVRLFaceFrame::TickComponent(float D,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(D,Type,Tick);
    Refresh();
}
