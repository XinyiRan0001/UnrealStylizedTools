#include "VRLFaceFrame.h"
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

UVRLFaceFrame::UVRLFaceFrame()
{
    bTickInEditor=true;
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
}
bool UVRLFaceFrame::Detect()
{
    if(!Target) return false;
    auto Resolve=[this](FName& Name,std::initializer_list<const TCHAR*> Aliases){
        if(Target->GetBoneIndex(Name)!=INDEX_NONE) return;
        for(const TCHAR* Alias:Aliases)
            for(int32 i=0;i<Target->GetNumBones();++i)
            {
                FName B=Target->GetBoneName(i);
                FString S=B.ToString().ToLower().Replace(TEXT("_"),TEXT("")).Replace(TEXT("."),TEXT(""));
                if(S.EndsWith(Alias)){Name=B;return;}
            }
    };
    Resolve(HeadBone,{TEXT("head")});
    Resolve(NeckBone,{TEXT("neck"),TEXT("neck01")});
    Resolve(LeftEye,{TEXT("eyel"),TEXT("lefteye"),TEXT("leye")});
    Resolve(RightEye,{TEXT("eyer"),TEXT("righteye"),TEXT("reye")});
    return Refresh();
}
void UVRLFaceFrame::StopHair()
{
    if(IsValid(Capture)) Capture->DestroyComponent();
    Capture=nullptr;
    if(LiveMI && Bound.IsValid() && Bound->GetMaterial(LiveSlot)==LiveMI)
        Bound->SetMaterial(LiveSlot,ParentMI);
    LiveMI=nullptr;
    ParentMI=nullptr;
    LastSource.Reset();
    LiveSlot=INDEX_NONE;
    CaptureFrame=MAX_uint64;
}

bool UVRLFaceFrame::UpdateHair(const FVector& Origin,const FVector& Right,const FVector& Forward)
{
    auto* Source=HairSource.Get();
    auto* M=Bound.Get();
    auto* World=GetWorld();
    if(!DynamicHair || !World || World->GetNetMode()==NM_DedicatedServer || !IsValid(Source) ||
        Source==M || !Source->IsRegistered() || !Source->IsVisible() || Source->GetWorld()!=World ||
        !EditorMask || HairSlot<0 || HairSlot>=M->GetNumMaterials()){
        if(Capture) StopHair();
        return false;
    }
    if(Capture && (LastSource.Get()!=Source || LiveSlot!=HairSlot || !Capture->IsRegistered() ||
        (LiveMI && M->GetMaterial(LiveSlot)!=LiveMI))) StopHair();
    auto* Material=M->GetMaterial(HairSlot);
    float Enabled=0;
    UTexture* Map=nullptr;
    if(!Material || !Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeEnabled")),Enabled)
        || Enabled<.5f || !Material->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeLive")),Map)
        || Map!=(LiveMI && Capture ? Capture->TextureTarget.Get() : EditorMask.Get())){
        if(Capture) StopHair();
        return false;
    }
    if(!Capture){
        auto* RT=EditorMask.Get();
        LiveSlot=HairSlot;
        LastSource=Source;
        if(World->IsGameWorld()){
            // Runtime copies keep characters independent even with a shared parent material.
            RT=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
            RT->ClearColor=FLinearColor::Black;
            RT->bAutoGenerateMips=true;
            RT->InitCustomFormat(512,512,PF_B8G8R8A8,true);
            RT->UpdateResourceImmediate(true);
            ParentMI=Material;
            LiveMI=UMaterialInstanceDynamic::Create(Material,this);
            LiveMI->SetTextureParameterValue(TEXT("FringeLive"),RT);
            M->SetMaterial(HairSlot,LiveMI);
        }
        Capture=NewObject<USceneCaptureComponent2D>(GetOwner(),NAME_None,RF_Transient|RF_DuplicateTransient);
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
        Capture->ShowOnlyComponent(Source);
        Capture->RegisterComponent();
    }
    if(CaptureFrame!=GFrameCounter){
        CaptureFrame=GFrameCounter;
        const float Width=Right.Size()*3.4f;
        Capture->OrthoWidth=Width;
        Capture->SetWorldLocationAndRotation(Origin+Forward*Width,FRotationMatrix::MakeFromXY(-Forward,-Right).Rotator());
        Capture->CaptureScene();
    }
    return true;
}

void UVRLFaceFrame::ClearFrame()
{
    for(auto& Item:SavedNormals)
        if(auto* Part=Item.Key.Get()) Part->SetCustomPrimitiveDataFloatArray(0,Item.Value);
    SavedNormals.Reset();
    StopHair();
    if(Bound.IsValid() && Original.Num()) Bound->SetCustomPrimitiveDataFloatArray(12,Original);
    Bound.Reset();
    Original.Reset();
}
bool UVRLFaceFrame::Refresh()
{
    auto* M=Target.Get();
    if(Bound.Get()!=M) ClearFrame();
    if(!IsValid(M) || M->GetBoneIndex(HeadBone)<0 || M->GetBoneIndex(LeftEye)<0 || M->GetBoneIndex(RightEye)<0)
    {ClearFrame();return false;}
    const FVector A=M->GetSocketLocation(LeftEye), B=M->GetSocketLocation(RightEye);
    FVector R=B-A;
    const FVector Head=M->GetSocketLocation(HeadBone);
    FVector Up=M->GetBoneIndex(NeckBone)>=0 ? Head-M->GetSocketLocation(NeckBone) : M->GetUpVector();
    FVector F=FVector::CrossProduct(R,Up).GetSafeNormal();
    if(R.Size()<.001 || F.IsNearlyZero()){ClearFrame();return false;}
    if(FlipForward){F=-F;R=-R;}
    if(!Bound.IsValid())
    {
        Bound=M;
        const auto& Data=M->GetCustomPrimitiveData().Data;
        for(int32 i=12;i<=23;++i) Original.Add(Data.IsValidIndex(i)?Data[i]:0.f);
    }
    TArray<float> Values=Original;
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
            if(DynamicHair || Capture || NormalReceivers.Num() || SavedNormals.Num() || !Dir.Equals(LastDirection,1.e-6)) Refresh();
            return true;
        }));
#endif
    if(!Target && GetOwner()) Target=GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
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
