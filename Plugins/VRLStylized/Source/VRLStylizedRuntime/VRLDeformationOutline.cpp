#include "VRLDeformationOutline.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "Rendering/ColorVertexBuffer.h"
#include "Materials/MaterialInterface.h"

void FVRLEdgeStrain::Init(const TArray<FVector3f>& Rest,const TArray<uint32>& Tri)
{
    Edges.Reset();Edges.Reserve(Tri.Num());
    Weights.Init(0,Rest.Num());Values.Init(0,Rest.Num());
    for(int32 I=0;I+2<Tri.Num();I+=3)for(int K=0;K<3;K++){
        int32 A=Tri[I+K],B=Tri[I+(K+1)%3];
        if(!Rest.IsValidIndex(A) || !Rest.IsValidIndex(B))continue;
        float Length=FVector3f::Distance(Rest[A],Rest[B]);
        if(!FMath::IsFinite(Length) || Length<.0001f)continue;
        Edges.Add(FEdge{A,B,Length});Weights[A]+=Length;Weights[B]+=Length;
    }
}
void FVRLEdgeStrain::Evaluate(const TArray<FVector3f>& P,float Sensitivity,float Blend)
{
    if(P.Num()!=Values.Num())return;
    Sum.Init(0,P.Num());
    for(auto& E:Edges){
        float Ratio=FVector3f::Distance(P[E.A],P[E.B])/E.Length;
        float D=FMath::IsFinite(Ratio)?E.Length*FMath::Loge(FMath::Max(.001f,Ratio)):0;
        Sum[E.A]+=D;Sum[E.B]+=D;
    }
    for(int I=0;I<P.Num();I++){
        float V=Weights[I]>0?FMath::Clamp(Sum[I]/Weights[I]*Sensitivity,-1.f,1.f):0;
        Values[I]=FMath::Lerp(Values[I],V,Blend);
    }
}
UVRLDeformationOutline::UVRLDeformationOutline(){
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    bTickInEditor=true;
}
void UVRLDeformationOutline::OnRegister(){
    Super::OnRegister();
    if(!Target && GetOwner())Target=GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
    if(Target)AddTickPrerequisiteComponent(Target);
}
void UVRLDeformationOutline::OnUnregister(){
    if(Target)RemoveTickPrerequisiteComponent(Target);
    Release();Super::OnUnregister();
}
void UVRLDeformationOutline::Release(){
    if(auto* M=Bound.Get()){
        if(Owned && M->LODInfo.IsValidIndex(Level) && M->LODInfo[Level].OverrideVertexColors==Owned)
            M->ClearVertexColorOverride(Level);
        auto& Data=M->GetCustomPrimitiveData().Data;
        if(Data.IsValidIndex(30) && Data[30]==8173.f)M->SetCustomPrimitiveDataFloat(30,Previous);
    }
    Bound.Reset();Asset.Reset();Owned=nullptr;Level=INDEX_NONE;Time=0;bReference=false;
    Field=FVRLEdgeStrain();Colors.Reset();Indices.Reset();
}
void UVRLDeformationOutline::CopySettings(const UVRLDeformationOutline* S){
    Sensitivity=S->Sensitivity;Smoothing=S->Smoothing;UpdatesPerSecond=S->UpdatesPerSecond;
}
void UVRLDeformationOutline::CaptureReferencePose(){
    if(bEnabled && Target)Sample(Target,.2f,true);
}
void UVRLDeformationOutline::ResetReferencePose(){
    Release();Status=TEXT("Using the imported reference pose.");
}
void UVRLDeformationOutline::TickComponent(float Dt,ELevelTick Kind,FActorComponentTickFunction* Fn){
    Super::TickComponent(Dt,Kind,Fn);
    if(!bEnabled || !Target || !Target->IsRegistered() || IsRunningDedicatedServer()){
        if(Owned)Release();
        return;
    }
    Time+=Dt;
    if(Time<1.f/FMath::Clamp(UpdatesPerSecond,5.f,60.f))return;
    float Elapsed=Time;Time=0;
    bool Active=false;
    for(int I=0;I<Target->GetNumMaterials();I++){
        float V=0;
        auto* Line=Target->GetOverlayMaterial(true,I);
        if(Line && Line->GetScalarParameterValue(FMaterialParameterInfo(TEXT("DeformationInfluence")),V) && V>0){Active=true;break;}
    }
    if(!Active){if(Owned)Release();Status=TEXT("Enable an outline and raise Deformation influence.");return;}
    Sample(Target,Elapsed);
}
bool UVRLDeformationOutline::Sample(USkeletalMeshComponent* M,float Dt,bool Capture){
    auto Fail=[this](const TCHAR* Reason){if(Bound.IsValid() || Owned)Release();Status=Reason;return false;};
    if(!IsValid(M) || !M->GetSkeletalMeshAsset() || !M->IsRegistered() || M->GetComponentSpaceTransforms().IsEmpty())
        return Fail(TEXT("Waiting for a skeletal pose."));
    auto* Mesh=M->GetSkeletalMeshAsset();
    auto* Data=M->GetSkeletalMeshRenderData();
    int L=M->GetPredictedLODLevel();
    if(!Data || !Data->LODRenderData.IsValidIndex(L))return Fail(TEXT("LOD unavailable."));
    auto& Lod=Data->LODRenderData[L];
    auto& VB=Lod.StaticVertexBuffers.PositionVertexBuffer;
    auto* Skin=M->GetSkinWeightBuffer(L);
    auto* IB=Lod.MultiSizeIndexContainer.GetIndexBuffer();
    int Num=VB.GetNumVertices();
    if(!Num || !Skin || !IB || !IB->Num() || !VB.GetVertexData() || !Skin->GetDataVertexBuffer()->GetWeightData()
        || (!GIsEditor && (!Skin->GetNeedsCPUAccess() || !VB.GetAllowCPUAccess() || !IB->GetNeedsCPUAccess())))
        return Fail(TEXT("Enable Allow CPU Access on this skeletal mesh LOD and rebuild."));
    if(Bound.Get()!=M || Asset.Get()!=Mesh || Level!=L || Colors.Num()!=Num){
        Release();
        if(M->LODInfo.IsValidIndex(L) && M->LODInfo[L].OverrideVertexColors)return Fail(TEXT("Existing vertex color override kept."));
        auto& Source=Lod.StaticVertexBuffers.ColorVertexBuffer;
        if(Source.GetNumVertices() && (!Source.GetVertexData() || int(Source.GetNumVertices())!=Num))
            return Fail(TEXT("Vertex colors unavailable. Original data kept."));
        auto& CPD=M->GetCustomPrimitiveData().Data;
        Previous=CPD.IsValidIndex(30)?CPD[30]:0;
        if(Previous!=0 && Previous!=8173.f)return Fail(TEXT("Custom primitive data index 30 is occupied."));
        TArray<FVector3f> Rest;Rest.Reserve(Num);
        Colors.Init(FColor::White,Num);
        for(int I=0;I<Num;I++){
            if(Source.GetNumVertices())Colors[I]=Source.VertexColor(I);
            if(Colors[I].A!=255)return Fail(TEXT("Mesh uses vertex alpha. Existing data kept."));
            Rest.Add(VB.VertexPosition(I));
        }
        Indices.SetNumUninitialized(IB->Num());
        for(int I=0;I<Indices.Num();I++)Indices[I]=IB->Get(I);
        Field.Init(Rest,Indices);
        Bound=M;Asset=Mesh;Level=L;
    }
    if(Owned && (!M->LODInfo.IsValidIndex(L) || M->LODInfo[L].OverrideVertexColors!=Owned))
        return Fail(TEXT("Vertex color override changed externally."));
    Matrices.Reset();M->GetCurrentRefToLocalMatrices(Matrices,L);
    if(Matrices.IsEmpty())return Fail(TEXT("Waiting for bone matrices."));
    USkinnedMeshComponent::ComputeSkinnedPositions(M,Positions,Matrices,Lod,*Skin);
    if(Positions.Num()!=Num)return Fail(TEXT("Vertex count changed."));
    if(Capture){Field.Init(Positions,Indices);bReference=true;}
    float Blend=Smoothing<=0?1.f:1-FMath::Exp(-Smoothing*FMath::Clamp(Dt,0.f,.2f));
    Field.Evaluate(Positions,Sensitivity,Blend);
    bool Changed=!Owned;
    float Peak=0;
    for(int I=0;I<Num;I++){
        Peak=FMath::Max(Peak,FMath::Abs(Field.Values[I]));
        uint8 A=uint8(FMath::RoundToInt(127*(1+Field.Values[I])));
        Changed|=Colors[I].A!=A;Colors[I].A=A;
    }
    if(Changed){
        M->SetVertexColorOverride(L,Colors);
        Owned=M->LODInfo.IsValidIndex(L)?M->LODInfo[L].OverrideVertexColors:nullptr;
        if(!Owned)return Fail(TEXT("Vertex colors unavailable."));
        M->SetCustomPrimitiveDataFloat(30,8173.f);
    }
    Status=FString::Printf(TEXT("LOD %d | %d vertices | peak %.3f | %s"),L,Num,Peak,bReference?TEXT("captured pose"):TEXT("imported pose"));
    return true;
}
