#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Editor.h"
#include "VRLFaceFrame.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "SkeletalRenderPublic.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "EngineUtils.h"
#include "Factories/MaterialInstanceConstantFactoryNew.h"
#include "Widgets/Colors/SColorPicker.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/Texture2D.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Framework/Commands/UIAction.h"
#include "Engine/Selection.h"
#include "Engine/DirectionalLight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/Material.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "ScopedTransaction.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Docking/TabManager.h"

#include "VRLEnvironment.h"
namespace VRL
{
static const FName TabId(TEXT("VRLStylizedTools"));
static FText T(const FString& S) { return FText::FromString(S); }

class SPanelTools final : public SCompoundWidget
{
    TWeakObjectPtr<AActor> Target;
    TWeakObjectPtr<UPrimitiveComponent> Mesh;
    int32 Slot = 0;
    FString Status;
    TUniquePtr<FScopedTransaction> Drag;

    UMaterialInstanceConstant* Current() const
    {
        if (!Target.IsValid() || !Mesh.IsValid() || !OwnsMesh() ||
            Slot >= Mesh->GetNumMaterials()) return nullptr;
        auto* MI = Cast<UMaterialInstanceConstant>(Mesh->GetMaterial(Slot));
        if (!MI || MI->GetPathName()==TEXT("/Game/VRL/MI_VRLBodySkin.MI_VRLBodySkin") || MI->GetPathName()==TEXT("/Game/VRL/MI_VRLToon_Auto.MI_VRLToon_Auto") || MI->GetPathName()==TEXT("/Game/VRL/MI_VRLToon.MI_VRLToon")) return nullptr;
        auto* Base = MI->GetMaterial();
        return Base && (Base->GetPathName()==TEXT("/Game/VRL/M_VRLBodySkin.M_VRLBodySkin") || Base->GetPathName()==TEXT("/Game/VRL/M_VRLToon.M_VRLToon") || Base->GetPathName()==TEXT("/Game/VRL/M_VRLToon_Auto.M_VRLToon_Auto")) ? MI : nullptr;
    }

    bool OwnsMesh() const
    {
        auto* Owner=Mesh.IsValid()?Mesh->GetOwner():nullptr;
        return Target.IsValid() && Owner && (Owner==Target.Get() || Owner->IsAttachedTo(Target.Get()));
    }

    void SelectSlot(bool Next)
    {
        Status.Empty();
        TArray<AActor*> Actors;
        if (Target.IsValid())
        {
            Target->GetAttachedActors(Actors,true,true);
            Actors.Insert(Target.Get(),0);
        }
        UPrimitiveComponent* First=nullptr;
        int32 Count=0, Index=0;
        for (auto* Actor : Actors)
        {
            if (!IsValid(Actor)) continue;
            TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
            for (auto* Part : Parts)
            {
                if (!IsValid(Part) || (!Part->IsA<UStaticMeshComponent>() && !Part->IsA<USkinnedMeshComponent>())) continue;
                if (!First) First=Part;
                const int32 Num=Part->GetNumMaterials();
                if (Next && Part==Mesh.Get() && Slot<Num) Index=Count+Slot+1;
                Count+=Num;
            }
        }
        Mesh=First;
        Slot=0;
        if (!Count)
        {
            Status=First?TEXT("Mesh found, but no material slots. Check its mesh asset in Details."):
                TEXT("No static or skinned mesh found on this actor or its children.");
            return;
        }
        Index%=Count;
        Status=FString::Printf(TEXT("Material %d of %d. Apply Toon to enable shading controls."),Index+1,Count);
        for (auto* Actor : Actors)
        {
            if (!IsValid(Actor)) continue;
            TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
            for (auto* Part : Parts)
            {
                if (!IsValid(Part) || (!Part->IsA<UStaticMeshComponent>() && !Part->IsA<USkinnedMeshComponent>())) continue;
                if (Index<Part->GetNumMaterials())
                {
                    Mesh=Part;
                    Slot=Index;
                    if (Current()) Status=FString::Printf(TEXT("%d slots | Toon controls active"),Count);
                    return;
                }
                Index-=Part->GetNumMaterials();
            }
        }
    }

    void UseSelected()
    {
        auto* System=GEditor->GetEditorSubsystem<UEditorActorSubsystem>();
        TArray<AActor*> Actors=System->GetSelectedLevelActors();
        for (FSelectionIterator It(*GEditor->GetSelectedComponents()); It; ++It)
            if (auto* C=Cast<UPrimitiveComponent>(*It))
                if (C->GetOwner()) Actors.AddUnique(C->GetOwner());
        Target.Reset();
        Mesh.Reset();
        for (auto* Actor : Actors)
        {
            if (!IsValid(Actor)) continue;
            Target=Actor;
            SelectSlot(false);
            if (Mesh.IsValid() && Mesh->GetNumMaterials()>0) break;
        }
        if (!Target.IsValid()) Status=TEXT("Select an actor in the level Outliner, then click Use Selected.");
        UE_LOG(LogTemp,Display,TEXT("VRL selection: target=%s owner=%s slots=%d"),*GetNameSafe(Target.Get()),
            *GetNameSafe(Mesh.IsValid()?Mesh->GetOwner():nullptr),Mesh.IsValid()?Mesh->GetNumMaterials():0);
        Invalidate(EInvalidateWidgetReason::Layout);
    }
    bool IsBody() const
    {
        auto* MI=Current();
        return MI && MI->GetMaterial()->GetName()==TEXT("M_VRLBodySkin");
    }

    void Apply(bool Test=false, bool Body=false)
    {
        if (!OwnsMesh() || Slot>=Mesh->GetNumMaterials())
        { Status=TEXT("Select a mesh slot first."); return; }
        if (Current() && (!Body || IsBody())) { Status=TEXT("Already Toon. Existing edits preserved."); return; }
        UMaterialInterface* Original=Mesh->GetMaterial(Slot);
        if (!Original) { Status=TEXT("Empty slot. Assign the original material first."); return; }

        UTexture* Image=nullptr;
        FLinearColor Tint=FLinearColor::White;
        for (const TCHAR* Key : {TEXT("BaseColorTexture"),TEXT("Base Color Texture"),TEXT("Albedo"),TEXT("BaseColor"),TEXT("Base Color"),TEXT("DiffuseTexture"),TEXT("Diffuse"),TEXT("MainTex"),TEXT("_MainTex")})
        {
            UTexture* Value=nullptr;
            if (Original->GetTextureParameterValue(FMaterialParameterInfo(Key),Value) && Value)
            { Image=Value; break; }
        }
        bool HasTint=false;
        for (const TCHAR* Key : {TEXT("BaseColorFactor"),TEXT("BaseTint"),TEXT("BaseColor"),TEXT("Base Color"),TEXT("Base Color Tint"),TEXT("DiffuseColor"),TEXT("Tint"),TEXT("Color"),TEXT("_Color")})
        {
            FLinearColor Value;
            if (Original->GetVectorParameterValue(FMaterialParameterInfo(Key),Value))
            { Tint=Value; HasTint=true; break; }
        }
        if (!Image && !HasTint)
        { Status=TEXT("No supported base texture or tint parameter. Original material kept."); return; }
        if (Image && (!Image->IsA<UTexture2D>() || !Image->SRGB || Image->VirtualTextureStreaming))
        { Status=TEXT("Albedo requires a non-virtual sRGB Texture2D. Original material kept."); return; }
        auto* Source=LoadObject<UMaterialInstanceConstant>(nullptr,Body ? TEXT("/Game/VRL/MI_VRLBodySkin.MI_VRLBodySkin") : TEXT("/Game/VRL/MI_VRLToon_Auto.MI_VRLToon_Auto"));
        if (!Source) { Status=TEXT("Missing Toon template. Run build_toon.py."); return; }
        UMaterialInstanceConstant* Copy=nullptr;
        if (Test)
        {
            Copy=DuplicateObject<UMaterialInstanceConstant>(Source,GetTransientPackage(),MakeUniqueObjectName(GetTransientPackage(),Source->GetClass(),TEXT("VRLTest")));
            Copy->ClearFlags(RF_Public|RF_Standalone);
            Copy->SetFlags(RF_Transient);
        }
        else
        {
            auto& Tools=FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
            FString Package, Name;
            Tools.CreateUniqueAssetName((Body?FString(TEXT("/Game/VRL/Instances/MI_Skin_")):FString(TEXT("/Game/VRL/Instances/MI_Toon_")))+Original->GetName(),TEXT(""),Package,Name);
            Copy=Cast<UMaterialInstanceConstant>(Tools.DuplicateAsset(Name,TEXT("/Game/VRL/Instances"),Source));
        }
        if (!Copy) { Status=TEXT("Could not create the material instance."); return; }
        if (Image) Copy->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Albedo")),Image);
        Copy->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseTint")),Tint);
        if (Body && Current())
        {
            FLinearColor Dir;
            FMaterialParameterInfo Key(TEXT("LightWS"));
            if (Original->GetVectorParameterValue(Key,Dir)) Copy->SetVectorParameterValueEditorOnly(Key,Dir);
        }
        auto& Props=Copy->BasePropertyOverrides;
        Props.bOverride_TwoSided=true;
        Props.TwoSided=Original->IsTwoSided();
        Props.bOverride_BlendMode=true;
        Props.BlendMode=Original->GetBlendMode();
        Props.bOverride_OpacityMaskClipValue=Original->GetBlendMode()==BLEND_Masked;
        Props.OpacityMaskClipValue=Original->GetOpacityMaskClipValue();
        Copy->PostEditChange();
        if (!Test) Copy->MarkPackageDirty();
        FScopedTransaction Tx(T(TEXT("Convert Material to VRL Toon")),!Test);
        if (!Test) Mesh->Modify();
        Mesh->SetMaterial(Slot,Copy);
        GEditor->RedrawLevelEditingViewports();
        Status=FString::Printf(TEXT("Converted %s | Albedo: %s | Tint: %s. Save All to keep changes."),
            *Original->GetName(),Image?*Image->GetName():TEXT("white"),HasTint?TEXT("copied"):TEXT("white"));
    }
    UMeshComponent* OutlineMesh() const
    {
        return OwnsMesh() && Slot>=0 && Slot<Mesh->GetNumMaterials()?Cast<UMeshComponent>(Mesh.Get()):nullptr;
    }
    UMaterialInstanceConstant* Outline() const
    {
        auto* P=OutlineMesh();
        auto* MI=P?Cast<UMaterialInstanceConstant>(P->GetOverlayMaterial(true,Slot)):nullptr;
        return MI && MI->GetMaterial() && MI->GetMaterial()->GetPathName()==TEXT("/Game/VRL/M_VRLOutline.M_VRLOutline")?MI:nullptr;
    }
    UMaterialInstanceConstant* Edited(FName K) const
    {
        return K==TEXT("OutlineColor") || K==TEXT("OutlineWidth") || K==TEXT("OutlineOpacity") ? Outline():Current();
    }
    void SetOutline(bool Enable,bool Test=false)
    {
        auto* P=OutlineMesh();
        if (!P || GEditor->PlayWorld) {Status=TEXT("Choose an editor mesh slot first.");return;}
        auto* Old=Outline();
        if (!Enable && !Old) {Status=TEXT("No VRL outline on this slot.");return;}
        if (Enable && Old) {Status=TEXT("Outline already active. Adjust width below.");return;}
        UMaterialInstanceConstant* MI=nullptr;
        if (Enable)
        {
            TArray<TObjectPtr<UMaterialInterface>> Existing;
            P->GetMaterialSlotsOverlayMaterial(Existing);
            if (P->GetOverlayMaterial() || P->GetOverlayMaterial(true,Slot) || (Existing.IsValidIndex(Slot) && Existing[Slot]))
            {Status=TEXT("Existing overlay preserved. Choose another slot.");return;}
            auto* Base=LoadObject<UMaterial>(nullptr,TEXT("/Game/VRL/M_VRLOutline.M_VRLOutline"));
            if(!Base){Status=TEXT("Run build_outline.py first.");return;}
            if (Test)
            {
                MI=NewObject<UMaterialInstanceConstant>(GetTransientPackage(),NAME_None,RF_Transient);
                MI->SetParentEditorOnly(Base);
                MI->PostEditChange();
            }
            else
            {
                auto& Tools=FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
                FString Package,Name;
                Tools.CreateUniqueAssetName(TEXT("/Game/VRL/Instances/MI_Outline"),TEXT(""),Package,Name);
                auto* Factory=NewObject<UMaterialInstanceConstantFactoryNew>();
                Factory->InitialParent=Base;
                MI=Cast<UMaterialInstanceConstant>(Tools.CreateAsset(Name,TEXT("/Game/VRL/Instances"),UMaterialInstanceConstant::StaticClass(),Factory));
                if(!MI){Status=TEXT("Could not create the outline instance.");return;}
            }
        }
        FScopedTransaction Tx(T(TEXT("Change VRL Outline")),!Test);
        if(!Test) P->Modify();
        P->SetOverlayMaterial(MI,true,Slot);
        GEditor->RedrawLevelEditingViewports();
        Status=Enable?TEXT("Outline applied to this slot. Save All to keep it."):TEXT("Outline removed. Base material preserved.");
    }

    float Read(FName Param,int32 Channel) const
    {
        float V=0;
        if (auto* MI=Edited(Param))
        {
            if (Param==TEXT("BaseTint") && MI->GetMaterial()->GetName()==TEXT("M_VRLToon")) return 1;
            if (Channel<0)
            {
                MI->GetScalarParameterValue(FMaterialParameterInfo(Param),V);
                if (V<0 && (Param==TEXT("SocketRotationFollow") || Param==TEXT("SocketHeightFollow")))
                    MI->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SocketLidFollow")),V);
            }
            else
            {
                FLinearColor C=FLinearColor::Black;
                MI->GetVectorParameterValue(FMaterialParameterInfo(Param),C);
                V=C.Component(Channel);
            }
        }
        return V;
    }

    void Write(FName Param,int32 Channel,float V)
    {
        auto* MI=Edited(Param);
        if (!MI || FMath::IsNearlyEqual(Read(Param,Channel),V)) return;
        FScopedTransaction Tx(T(TEXT("Edit VRL Toon")),!Drag.IsValid());
        MI->Modify();
        FMaterialParameterInfo Info(Param);
        if (Channel<0) MI->SetScalarParameterValueEditorOnly(Info,V);
        else
        {
            FLinearColor C=FLinearColor::Black;
            MI->GetVectorParameterValue(Info,C);
            C.Component(Channel)=V;
            MI->SetVectorParameterValueEditorOnly(Info,C);
        }
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
    }

    void SocketPreset()
    {
        if (!IsBody()) { Status=TEXT("Choose the Body Skin material on the head mesh.");return; }
        FScopedTransaction Tx(T(TEXT("Set Unity socket UV regions")));
        auto* MI=Current();
        MI->Modify();
        auto Set=[MI](FName Name,float Value){MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(Name),Value);};
        // Unity uses a bottom origin. UE imports glTF with V increasing downwards.
        Set(TEXT("SocketAU"),.2626953f); Set(TEXT("SocketAV"),.02685547f);
        Set(TEXT("SocketAW"),.02441406f); Set(TEXT("SocketAH"),.02587891f);
        Set(TEXT("SocketBU"),.296875f); Set(TEXT("SocketBV"),.0678711f);
        Set(TEXT("SocketBW"),.02685547f); Set(TEXT("SocketBH"),.02880859f);
        Set(TEXT("SocketFlip"),0.f);
        Set(TEXT("SocketFill"),1.f);
        MI->PostEditChange();
        Preview(0);
        Status=TEXT("Socket lighting enabled. Preview the mask to check both islands.");
    }
    void EyePreview(int32 Mode)
    {
        if(!IsBody()) {Status=TEXT("Choose the Body Skin slot on the head.");return;}
        Preview(Mode);
        Status=Mode?TEXT("Preview only. Hide the separate eye mesh to inspect the full shadow."):TEXT("");
    }

    void BindFace()
    {
        auto* M=Cast<USkeletalMeshComponent>(Mesh.Get());
        if(!IsBody() || !M || !OwnsMesh() || GEditor->PlayWorld)
        {Status=TEXT("Select the skeletal Body Skin slot used by the face.");return;}
        AActor* A=M->GetOwner();
        UVRLFaceFrame* Frame=nullptr;
        TInlineComponentArray<UVRLFaceFrame*> Frames(A);
        for(auto* Item:Frames) if(Item->Target==M) {Frame=Item;break;}
        FScopedTransaction Tx(T(TEXT("Calibrate VRL Face")));
        if(!Frame)
        {
            const auto& Data=M->GetCustomPrimitiveData().Data;
            for(int32 I=12;I<24;++I)
                if(Data.IsValidIndex(I) && Data[I]!=0)
                {Status=TEXT("Custom primitive data 12-23 is occupied. No binding created.");return;}
            A->Modify();
            Frame=NewObject<UVRLFaceFrame>(A,NAME_None,RF_Transactional);
            Frame->Target=M;
            A->AddInstanceComponent(Frame);
            Frame->RegisterComponent();
        }
        Frame->Modify();
        if(!Frame->Detect())
        {Status=TEXT("Set Head Bone, Left Eye and Right Eye in the actor's VRL Face Frame component, then retry.");return;}
        Current()->Modify();
        Current()->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceWeight")),1.f);
        Current()->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("VerticalInfluence")),1.f);
        Current()->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=FString::Printf(TEXT("Tracking %s | %s / %s. Save All to keep the binding."),*Frame->HeadBone.ToString(),*Frame->LeftEye.ToString(),*Frame->RightEye.ToString());
    }
    UVRLFaceFrame* FaceFrame() const
    {
        if(IsBody() && Mesh.IsValid()){
            TInlineComponentArray<UVRLFaceFrame*> Frames(Mesh->GetOwner());
            for(auto* Item:Frames) if(Item->Target==Mesh.Get()) return Item;
        }
        return nullptr;
    }
    UTexture* AssignedBangs() const
    {
        UTexture* Mask=nullptr;
        if(IsBody() && Current()->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeMap")),Mask)
            && Mask && Mask->GetName()!=TEXT("T_VRLFaceSDF")) return Mask;
        return nullptr;
    }
    void Follow(bool Enable)
    {
        auto* Frame=FaceFrame();
        auto* Sun=GEditor->GetSelectedActors()->GetTop<ADirectionalLight>();
        if(!Frame || GEditor->PlayWorld){Status=TEXT("Calibrate the face first.");return;}
        if(Enable && !Sun){Status=TEXT("Pin the head and select a Directional Light in the Outliner.");return;}
        FScopedTransaction Tx(T(TEXT("Change VRL light tracking")));
        Frame->Modify();
        Frame->FollowLight=Enable?Sun:nullptr;
        Frame->Refresh();
        GEditor->RedrawLevelEditingViewports();
        Status=Enable?TEXT("Tracking the light. Enable Realtime in the viewport."):TEXT("Using material Light XYZ.");
    }
    void BindDynamicHair(UMeshComponent* Source)
    {
        auto* Frame=FaceFrame();
        if(!Frame || GEditor->PlayWorld || !Frame->Refresh()){
            Status=TEXT("Pin the head and calibrate Body Skin first.");return;
        }
        if(!Source || Source==Mesh.Get() || !Source->IsRegistered()){
            Status=TEXT("Select a separate front hair mesh in the Outliner.");return;
        }
        if(!AssignedBangs()){
            BakeBangs(Source);
            if(!AssignedBangs()) return;
        }
        auto* MI=Current();
        UTexture* Input=nullptr;
        if(!MI->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeLive")),Input)){
            Status=TEXT("Upgrade the Body Skin graph first.");return;
        }
        for(TActorIterator<AActor> It(Mesh->GetWorld());It;++It){
            TInlineComponentArray<UVRLFaceFrame*> Frames(*It);
            for(auto* Other:Frames)
                if(Other!=Frame && Other->DynamicHair && Other->Target && Other->HairSlot>=0 &&
                   Other->Target->GetMaterial(Other->HairSlot)==MI){
                    Status=TEXT("Another character uses this live material. Choose a separate Body Skin instance.");return;
                }
        }
        FScopedTransaction Tx(T(TEXT("Bind dynamic hair shadow")));
        Frame->Modify();
        MI->Modify();
        if(!Frame->EditorMask){
            FString Path,Name;
            FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/RT_VRLHair"),TEXT(""),Path,Name);
            auto* RT=NewObject<UTextureRenderTarget2D>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
            RT->ClearColor=FLinearColor::Black;
            RT->bAutoGenerateMips=true;
            RT->InitCustomFormat(512,512,PF_B8G8R8A8,true);
            RT->UpdateResourceImmediate(true);
            FAssetRegistryModule::AssetCreated(RT);
            RT->MarkPackageDirty();
            Frame->EditorMask=RT;
        }
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FringeLive")),Frame->EditorMask);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FringeEnabled")),1);
        MI->PostEditChange();
        Frame->HairSlot=Slot;
        Frame->HairSource=Source;
        Frame->DynamicHair=true;
        Frame->Refresh();
        Status=TEXT("Live hair bound. Save All. Enable Realtime and play the hair animation.");
    }
    void BakeBangs(UPrimitiveComponent* Source)
    {
        auto* Frame=FaceFrame();
        if(!Frame || GEditor->PlayWorld || !Frame->Refresh()){Status=TEXT("Pin the head, choose Body Skin and calibrate from eye bones first.");return;}
        if(!Source || Source==Mesh.Get()){Status=TEXT("Select a separate front hair mesh in the Outliner. Keep the face pinned.");return;}
        const auto D=Mesh->GetCustomPrimitiveData().Data;
        if(D.Num()<24) return;
        const FVector Origin=Mesh->Bounds.Origin+FVector(D[12],D[13],D[14]);
        const FVector R(D[16],D[17],D[18]), F(D[20],D[21],D[22]);
        const FVector U=FVector::CrossProduct(F.GetSafeNormal(),R);
        constexpr int N=512;
        TArray<FColor> Pixels;
        Pixels.Init(FColor::Black,N*N);
        int Count=0;
        auto Project=[&](FVector P){
            FVector Q=Source->GetComponentTransform().TransformPosition(P)-Origin;
            return FVector((.5+(Q|R)/R.SizeSquared()/3.)*N,(.5-(Q|U)/R.SizeSquared()/3.4)*N,(Q|F.GetSafeNormal())/R.Size());
        };
        auto Triangle=[&](FVector A,FVector B,FVector C){
            if(FMath::Max3(A.Z,B.Z,C.Z)<-.1) return;
            FVector E=B-A,G=C-A;
            double Det=E.X*G.Y-E.Y*G.X;
            if(FMath::Abs(Det)<1.e-6) return;
            int X0=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.X,B.X,C.X)));
            int X1=FMath::Min(N-1,FMath::CeilToInt(FMath::Max3(A.X,B.X,C.X)));
            int Y0=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.Y,B.Y,C.Y)));
            int Y1=FMath::Min(N-1,FMath::CeilToInt(FMath::Max3(A.Y,B.Y,C.Y)));
            for(int Y=Y0;Y<=Y1;++Y) for(int X=X0;X<=X1;++X){
                double I=((X+.5-A.X)*G.Y-(Y+.5-A.Y)*G.X)/Det;
                double J=((Y+.5-A.Y)*E.X-(X+.5-A.X)*E.Y)/Det;
                if(I>=0 && J>=0 && I+J<=1 && A.Z+I*E.Z+J*G.Z>=-.1){
                    Pixels[Y*N+X]=FColor::White; ++Count;
                }
            }
        };
        if(auto* Sk=Cast<USkeletalMeshComponent>(Source);Sk && Sk->GetSkeletalMeshAsset() && Sk->IsRegistered()){
            TArray<FFinalSkinVertex> V;
            Sk->GetCPUSkinnedVertices(V,0);
            auto* Render=Sk->GetSkeletalMeshRenderData();
            if(Render && Render->LODRenderData.Num()){
                auto* IB=Render->LODRenderData[0].MultiSizeIndexContainer.GetIndexBuffer();
                if(IB) for(int I=0;I+2<IB->Num();I+=3){
                    int A=IB->Get(I),B=IB->Get(I+1),C=IB->Get(I+2);
                    if(V.IsValidIndex(A)&&V.IsValidIndex(B)&&V.IsValidIndex(C))
                        Triangle(Project(FVector(V[A].Position)),Project(FVector(V[B].Position)),Project(FVector(V[C].Position)));
                }
            }
        }else if(auto* Sm=Cast<UStaticMeshComponent>(Source);Sm && Sm->GetStaticMesh() && Sm->GetStaticMesh()->GetRenderData() && Sm->GetStaticMesh()->GetRenderData()->LODResources.Num()){
            auto& LOD=Sm->GetStaticMesh()->GetRenderData()->LODResources[0];
            auto P=[&](int I){return Project(FVector(LOD.VertexBuffers.PositionVertexBuffer.VertexPosition(LOD.IndexBuffer.GetIndex(I))));};
            for(int I=0;I+2<LOD.IndexBuffer.GetNumIndices();I+=3) Triangle(P(I),P(I+1),P(I+2));
        }
        if(!Count){Status=TEXT("Empty mask. Check the hair geometry, neutral pose and face direction.");return;}
        FString Path,Name;
        FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/T_BangsMask"),TEXT(""),Path,Name);
        auto* Mask=NewObject<UTexture2D>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
        Mask->Source.Init(N,N,1,1,TSF_BGRA8,reinterpret_cast<uint8*>(Pixels.GetData()));
        Mask->SRGB=false;
        Mask->CompressionSettings=TC_VectorDisplacementmap;
        Mask->AddressX=Mask->AddressY=TA_Clamp;
        Mask->PostEditChange();
        FAssetRegistryModule::AssetCreated(Mask);
        Mask->MarkPackageDirty();
        FScopedTransaction Tx(T(TEXT("Assign bangs shadow")));
        auto* MI=Current();
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FringeMap")),Mask);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FringeEnabled")),1);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Baked ")+Source->GetOwner()->GetActorLabel()+TEXT(" to ")+Path+TEXT(". Save All to keep it.");
    }
    UVRLFaceFrame* NormalFrame() const
    {
        if(!Mesh.IsValid()) return nullptr;
        for(TObjectIterator<UVRLFaceFrame> It;It;++It)
            if(It->GetWorld()==Mesh->GetWorld() && It->NormalReceivers.ContainsByPredicate(
                [this](const auto& Ref){return Ref.Get()==Mesh.Get();})) return *It;
        return nullptr;
    }
    void LinkNormals(UVRLFaceFrame* Frame,bool Remove=false)
    {
        auto* Part=Cast<UMeshComponent>(Mesh.Get());
        auto* MI=Current();
        if(!Part || !MI || GEditor->PlayWorld){Status=TEXT("Select a Toon hair slot in the editor.");return;}
        auto* Existing=NormalFrame();
        if(Remove){
            if(!Existing){Status=TEXT("No shared head bound.");return;}
            FScopedTransaction Tx(T(TEXT("Unbind hair normals")));
            Existing->Modify();
            Existing->NormalReceivers.RemoveAll([Part](const auto& Ref){return Ref.Get()==Part;});
            Existing->Refresh();
            Status=TEXT("Original mesh normals restored.");
        }else{
            if(!Frame || !Frame->Refresh()){
                Status=TEXT("Pin the hair first. Select the calibrated head actor in the Outliner, then bind.");return;
            }
            if(Existing && Existing!=Frame){Status=TEXT("Unbind the previous head first.");return;}
            if(!Existing){
                const auto& Data=Part->GetCustomPrimitiveData().Data;
                for(int32 I=0;I<12;++I) if(Data.IsValidIndex(I) && Data[I]!=0){
                    Status=TEXT("Custom primitive data 0-11 is occupied. No change made.");return;
                }
            }
            FScopedTransaction Tx(T(TEXT("Bind hair normals")));
            Frame->Modify();
            Frame->NormalReceivers.AddUnique(TSoftObjectPtr<UMeshComponent>(Part));
            Frame->Refresh();
            if(Read(TEXT("HairNormalSmooth"),-1)<=0) Write(TEXT("HairNormalSmooth"),-1,.65f);
            Status=TEXT("Shared head: ")+Frame->GetOwner()->GetActorLabel()+TEXT(". Save All to keep this binding.");
        }
        GEditor->RedrawLevelEditingViewports();
    }
    void SpecPreset(int32 Index)
    {
        auto* MI=Current();
        if(!MI || Read(TEXT("HairEnabled"),-1)>.5f) return;
        struct FSpecStyle { float R,G,B,Intensity,Size,Softness; };
        static const FSpecStyle Styles[]={
            {1,.88f,.84f,.16f,.17f,.65f},
            {.88f,.92f,1,.10f,.38f,.85f},
            {1,1,1,1.1f,.24f,.08f}
        };
        if(Index<0 || Index>=3) return;
        const auto& S=Styles[Index];
        auto Linear=[](float X){return FMath::Pow((X+.055f)/1.055f,2.4f);};
        FScopedTransaction Tx(T(TEXT("Apply stylized specular preset")));
        MI->Modify();
        MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpecTint")),FLinearColor(Linear(S.R),Linear(S.G),Linear(S.B)));
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpecIntensity")),S.Intensity);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpecSize")),S.Size);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpecFeather")),S.Softness);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("StylizedSpecular")),1.f);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Specular preset applied. Mask and light source preserved.");
    }

    void AssignSurfaceTexture(const FString& Sample,FName Key=TEXT("MatCapMap"))
    {
        auto* MI=Current();
        if(!MI){Status=TEXT("Choose a Toon material slot first.");return;}
        UTexture2D* Tex=nullptr;
        const bool Mask=Key!=TEXT("MatCapMap");
        if(!Sample.IsEmpty()){
            const FString Name=Mask?TEXT("T_HairWhite"):FString(TEXT("T_MatCap"))+Sample;
            Tex=LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/VRL/")+Name+TEXT(".")+Name));
        }else{
            TArray<FAssetData> Assets;
            FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().GetSelectedAssets(Assets);
            if(Assets.Num()==1) Tex=Cast<UTexture2D>(Assets[0].GetAsset());
        }
        if(!Tex){Status=Sample.IsEmpty()?TEXT("Select one Texture2D in the Content Browser."):TEXT("Run the MatCap material upgrade to install presets.");return;}
        if(Tex->CompressionSettings==TC_Normalmap || (Mask && Tex->SRGB)){
            Status=TEXT("Use a color texture for MatCap or a linear mask with sRGB off.");return;
        }
        FScopedTransaction Tx(T(TEXT("Assign Toon texture")));
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(Key),Tex);
        if(!Mask) MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MatCapEnabled")),1.f);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Assigned ")+Tex->GetName()+TEXT(". Save All to keep changes.");
    }

    void HairTexture(bool Flow,bool Clear,bool Generate=false)
    {
        auto* MI=Current();
        if(!MI){Status=TEXT("Apply Toon to the hair slot first.");return;}
        FScopedTransaction Tx(T(TEXT("Change hair texture")));
        UTexture2D* Tex=nullptr;
        if(Generate){
            constexpr int N=128;
            TArray<FColor> Pixels;
            Pixels.Reserve(N*N);
            for(int Y=0;Y<N;++Y) for(int X=0;X<N;++X){
                float Angle=.65f*FMath::Sin(2.f*PI*(2*X+Y)/N);
                Pixels.Add(FLinearColor(.5f+.5f*FMath::Sin(Angle),.5f+.5f*FMath::Cos(Angle),0,1).ToFColor(false));
            }
            FString Path,Name;
            FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/T_HairFlow"),TEXT(""),Path,Name);
            Tex=NewObject<UTexture2D>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
            Tex->Source.Init(N,N,1,1,TSF_BGRA8,reinterpret_cast<uint8*>(Pixels.GetData()));
            Tex->SRGB=false;
            Tex->CompressionSettings=TC_VectorDisplacementmap;
            Tex->PostEditChange();
            FAssetRegistryModule::AssetCreated(Tex);
            Tex->MarkPackageDirty();
        }else if(Clear){
            Tex=LoadObject<UTexture2D>(nullptr,Flow?TEXT("/Game/VRL/T_HairNeutral.T_HairNeutral"):TEXT("/Game/VRL/T_HairWhite.T_HairWhite"));
        }else{
            TArray<FAssetData> SelectedTextures;
            FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().GetSelectedAssets(SelectedTextures);
            if(SelectedTextures.Num()==1) Tex=Cast<UTexture2D>(SelectedTextures[0].GetAsset());
        }
        if(!Tex){Status=TEXT("Select a Texture2D in the Content Browser.");return;}
        if(Tex->SRGB || Tex->CompressionSettings==TC_Normalmap){
            Status=TEXT("Use linear data. Disable sRGB and use Default compression on a copy of the texture.");return;
        }
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(Flow?TEXT("HairFlow"):TEXT("HairMask")),Tex);
        if(Flow) MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("HairFlowStrength")),Clear?0.f:1.f);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Assigned ")+Tex->GetName()+TEXT(". Save All to keep changes.");
    }
    void CopyLight()
    {
        auto* MI=Current();
        auto* Light=GEditor->GetSelectedActors()->GetTop<ADirectionalLight>();
        if (!Light || !MI) { Status=TEXT("Select a Directional Light after applying Toon."); return; }
        const FVector L=-Light->GetActorForwardVector();
        FScopedTransaction Tx(T(TEXT("Copy VRL Light")));
        MI->Modify();
        MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("LightWS")),FLinearColor(L.X,L.Y,L.Z,1));
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Direction copied. Repeat after rotating the light.");
    }

public:
    int32 Page=0, Debug=0;
    bool Pinned=false, Favorites=false;
    FString Query;
    TSharedPtr<SSearchBox> Search;
    TSharedPtr<SScrollBox> Scroll;
    TWeakObjectPtr<UPrimitiveComponent> DebugMesh;
    float Previous=0;
    void Preview(int32 Mode)
    {
        if (DebugMesh.IsValid()) DebugMesh->SetCustomPrimitiveDataFloat(31,Previous);
        DebugMesh.Reset();
        Debug=0;
        if (Mode && IsBody())
        {
            DebugMesh=Mesh;
            auto& Values=Mesh->GetCustomPrimitiveData().Data;
            Previous=Values.IsValidIndex(31)?Values[31]:0;
            Mesh->SetCustomPrimitiveDataFloat(31,9300.f+Mode);
            Debug=Mode;
        }
        if (GEditor) GEditor->RedrawLevelEditingViewports();
    }
    struct FChoice { TWeakObjectPtr<UPrimitiveComponent> Part; int32 Index; };
    TArray<FChoice> Choices() const
    {
        TArray<FChoice> List;
        if (!Target.IsValid()) return List;
        TArray<AActor*> Actors;
        Target->GetAttachedActors(Actors,true,true);
        Actors.Insert(Target.Get(),0);
        for (auto* A:Actors)
        {
            if (!IsValid(A)) continue;
            TInlineComponentArray<UPrimitiveComponent*> Parts(A);
            for (auto* P:Parts)
                if (IsValid(P) && (P->IsA<UStaticMeshComponent>() || P->IsA<USkinnedMeshComponent>()))
                    for(int32 I=0;I<P->GetNumMaterials();++I) List.Add(FChoice{P,I});
        }
        return List;
    }
    FString SlotText(UPrimitiveComponent* P,int32 I) const
    {
        if (!IsValid(P) || !P->GetOwner() || I>=P->GetNumMaterials()) return TEXT("No material selected");
        return FString::Printf(TEXT("%s  |  %s [%d]"),*GetNameSafe(P->GetMaterial(I)),*P->GetOwner()->GetActorLabel(),I);
    }
    TSharedRef<SWidget> SlotsMenu()
    {
        FMenuBuilder Menu(true,nullptr);
        for (auto Item:Choices())
            Menu.AddMenuEntry(T(SlotText(Item.Part.Get(),Item.Index)),FText(),FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this,&SPanelTools::Pick,Item)));
        return Menu.MakeWidget();
    }
    void Pick(FChoice Item)
    {
        Preview(0);
        Mesh=Item.Part; Slot=Item.Index; Status.Empty();
        if (Current()) Navigate(1); else Navigate(0);
    }
    void Navigate(int32 Next)
    {
        Page=Next; Favorites=false; Query.Empty();
        if (Search) Search->SetText(FText::GetEmpty());
        if (Scroll) Scroll->ScrollToStart();
    }
    bool Favorite(const FString& Name) const
    {
        bool Value=false;
        GConfig->GetBool(TEXT("VRLFavorites"),*Name,Value,GEditorPerProjectIni);
        return Value;
    }
    void Style(bool Save)
    {
        auto* MI=Current();
        if(!MI || !IsBody()) {Status=TEXT("Choose a Body Skin instance first.");return;}
        FScopedTransaction Tx(T(TEXT("Load Skin Preset")),!Save);
        if(!Save) MI->Modify();
        TArray<FMaterialParameterInfo> Infos;
        TArray<FGuid> Ids;
        MI->GetAllScalarParameterInfo(Infos,Ids);
        for(auto& Info:Infos)
        {
            if(Info.Name==TEXT("StylizedSpecular") || Info.Name.ToString().StartsWith(TEXT("Spec")) || Info.Name.ToString().StartsWith(TEXT("MatCap")) || Info.Name.ToString().StartsWith(TEXT("Hair")) || Info.Name.ToString().StartsWith(TEXT("Fringe")) || Info.Name.ToString().StartsWith(TEXT("Sun")) || Info.Name.ToString().StartsWith(TEXT("Socket")) || Info.Name==TEXT("DebugView") || Info.Name.ToString().StartsWith(TEXT("Face"))) continue;
            float X=0;
            if(Save && MI->GetScalarParameterValue(Info,X)) GConfig->SetFloat(TEXT("VRLSkin"),*Info.Name.ToString(),X,GEditorPerProjectIni);
            if(!Save && GConfig->GetFloat(TEXT("VRLSkin"),*Info.Name.ToString(),X,GEditorPerProjectIni)) MI->SetScalarParameterValueEditorOnly(Info,X);
        }
        for (FName N : {FName("ArtLight"),FName("ArtShadow"),FName("ShadowTint"),FName("Warmth"),FName("LineColor")})
        {
            FLinearColor C=FLinearColor::White;
            FString S;
            if(Save && MI->GetVectorParameterValue(FMaterialParameterInfo(N),C)) GConfig->SetString(TEXT("VRLSkin"),*N.ToString(),*C.ToString(),GEditorPerProjectIni);
            if(!Save && GConfig->GetString(TEXT("VRLSkin"),*N.ToString(),S,GEditorPerProjectIni) && C.InitFromString(S)) MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(N),C);
        }
        if(Save) GConfig->Flush(false,GEditorPerProjectIni);
        else {MI->PostEditChange();GEditor->RedrawLevelEditingViewports();}
        Status=Save?TEXT("Saved one local skin preset."):TEXT("Applied saved skin parameters.");
    }
public:
    virtual ~SPanelTools(){ if(DebugMesh.IsValid()) Preview(0); }
    virtual void Tick(const FGeometry& Geometry,const double Now,const float Delta) override
    {
        SCompoundWidget::Tick(Geometry,Now,Delta);
        if (!GEditor || GEditor->PlayWorld || Pinned || Drag || !GEditor->GetSelectedActors()) return;
        auto* A=GEditor->GetSelectedActors()->GetTop<AActor>();
        if(A!=Target.Get())
        {
            Preview(0); Target=A; Mesh.Reset(); Status.Empty();
            if(A) SelectSlot(false);
        }
    }

    SLATE_BEGIN_ARGS(SPanelTools) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        auto Header=SNew(SVerticalBox);
        auto Sections=SNew(SVerticalBox);
        ChildSlot.Padding(8)[SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Header]
            +SVerticalBox::Slot().FillHeight(1)[SAssignNew(Scroll,SScrollBox)+SScrollBox::Slot()[Sections]]];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).Text(T(TEXT("VRL Stylized Model"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",13))];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).Text_Lambda([this](){
            return T(FString(TEXT("Target model     "))+(Target.IsValid()?Target->GetActorLabel():TEXT("None")));})];
        Header->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("Use selected model"))).HAlign(HAlign_Center)
                .OnClicked_Lambda([this](){Preview(0);UseSelected();Pinned=Target.IsValid();return FReply::Handled();})]
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("Clear target"))).HAlign(HAlign_Center)
                .OnClicked_Lambda([this](){Preview(0);Pinned=false;Target.Reset();Mesh.Reset();Status.Empty();return FReply::Handled();})]];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            return T(FString(Pinned?TEXT("Target pinned"):TEXT("Following current selection"))+(Debug?TEXT("  |  DEBUG"):TEXT("")));})];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)[SNew(STextBlock).Text(T(TEXT("Material to edit")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::SlotsMenu)
                .ButtonContent()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return T(SlotText(Mesh.Get(),Slot));})]]];
        Header->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return T(Status);})];
        auto Tabs=SNew(SWrapBox).UseAllottedSize(true);
        int32 Index=0;
        for(const TCHAR* Name:{TEXT("Setup"),TEXT("Material"),TEXT("Character"),TEXT("Lighting"),TEXT("Rendering"),TEXT("Performance"),TEXT("Presets")})
        {
            const int32 I=Index++;
            Tabs->AddSlot().Padding(1)[SNew(SButton).Text(T(Name)).HAlign(HAlign_Center)
                .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(Page==I?FLinearColor(.12f,.36f,.65f):FLinearColor::White);})
                .OnClicked_Lambda([this,I](){Navigate(I);return FReply::Handled();})];
        }
        Header->AddSlot().AutoHeight().Padding(0,4)[Tabs];
        Header->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SAssignNew(Search,SSearchBox).HintText(T(TEXT("Find a tool...")))
                .OnTextChanged_Lambda([this](const FText& X){Query=X.ToString().TrimStartAndEnd();Scroll->ScrollToStart();})]
            +SHorizontalBox::Slot().AutoWidth().Padding(3,0)[SNew(SCheckBox)
                .IsChecked_Lambda([this](){return Favorites?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
                .OnCheckStateChanged_Lambda([this](ECheckBoxState X){Favorites=X==ECheckBoxState::Checked;Scroll->ScrollToStart();})
                [SNew(STextBlock).Text(T(TEXT("Favorites")))]]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Reset"))).OnClicked_Lambda([this](){Navigate(0);return FReply::Handled();})]];
        auto Box=SNew(SVerticalBox);
        auto Section=[this,Sections,&Box](int32 I,FString Name,FString Keywords,bool Open=true){
            Box=SNew(SVerticalBox);
            Sections->AddSlot().AutoHeight().Padding(0,5)[SNew(SExpandableArea).InitiallyCollapsed(!Open)
                .Visibility_Lambda([this,I,Name,Keywords](){
                    bool Show=Query.IsEmpty()?(Favorites || Page==I):(Name+TEXT(" ")+Keywords).Contains(Query);
                    return Show && (!Favorites || Favorite(Name)) ? EVisibility::Visible:EVisibility::Collapsed;
                })
                .HeaderContent()[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot()[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10)).Text(T(Name))]
                    +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text_Lambda([this,Name](){return T(Favorite(Name)?TEXT("Unpin"):TEXT("Pin"));})
                        .OnClicked_Lambda([this,Name](){GConfig->SetBool(TEXT("VRLFavorites"),*Name,!Favorite(Name),GEditorPerProjectIni);GConfig->Flush(false,GEditorPerProjectIni);return FReply::Handled();})]]
                .BodyContent()[Box]];
        };
        auto Help=[&Box](FString S){Box->AddSlot().AutoHeight().Padding(2,4)[SNew(STextBlock).AutoWrapText(true).Text(T(S))];};
        auto Button=[&Box](const TCHAR* Label,TFunction<void()> Fn){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SButton).Text(T(Label)).HAlign(HAlign_Center)
                .OnClicked_Lambda([Fn](){Fn();return FReply::Handled();})];};

        auto Field=[this,&Box](const TCHAR* Label,FName Param,float Min,float Max,int32 Channel=-1,bool SkinOnly=false)
        {
            Box->AddSlot().AutoHeight().Padding(2,3)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text_Lambda([this,Param,Title=T(Label)](){
                    return Param==TEXT("Softness") && IsBody() ? T(TEXT("Body Shadow Softness")) : Title;
                })]
                +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(Min).MaxValue_Lambda([this,Param,Max]()->TOptional<float>{
                    return Param==TEXT("Softness") && IsBody() ? .5f : Max;
                }).Delta(Param==TEXT("ShadowSteps")?1.f:(Param==TEXT("SocketAngle") || Param==TEXT("MatCapRotation"))?.5f:.005f)
                    .IsEnabled_Lambda([this,Param,SkinOnly](){auto* MI=Edited(Param); return MI && (!SkinOnly || IsBody()) && (Param!=TEXT("BaseTint") || MI->GetMaterial()->GetName()!=TEXT("M_VRLToon"));})
                    .Value_Lambda([this,Param,Channel](){return Read(Param,Channel);})
                    .OnBeginSliderMovement_Lambda([this](){
                        Drag=MakeUnique<FScopedTransaction>(T(TEXT("Adjust VRL Toon")));
                    })
                    .OnEndSliderMovement_Lambda([this](float){ Drag.Reset(); })
                    .OnValueChanged_Lambda([this,Param,Channel](float V){Write(Param,Channel,V);})
                    .OnValueCommitted_Lambda([this,Param,Channel](float V,ETextCommit::Type){Write(Param,Channel,V);})
                ]
            ];
        };
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLSelectionTest"))) UseSelected();
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLConversionTest"))) { UseSelected(); Apply(true); }
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLBodyTest"))) { UseSelected(); Apply(true,true); }
        auto Swatch=[this,&Box](const TCHAR* Label,FName Key){
            auto Color=[this,Key](){
                FLinearColor Value=FLinearColor::White;
                if(auto* MI=Edited(Key)) MI->GetVectorParameterValue(FMaterialParameterInfo(Key),Value);
                return Value;
            };
            Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(Label))]
                +SHorizontalBox::Slot()[SNew(SButton).ContentPadding(1)
                    .IsEnabled_Lambda([this,Key](){auto* MI=Edited(Key);FLinearColor C=FLinearColor::White;return MI && MI->GetVectorParameterValue(FMaterialParameterInfo(Key),C);})
                    .OnClicked_Lambda([this,Key,Color](){
                        TWeakObjectPtr<UMaterialInstanceConstant> MI=Edited(Key);
                        const float Alpha=Color().A;
                        FColorPickerArgs Args(Color(),FOnLinearColorValueChanged::CreateLambda([MI,Key,Alpha](FLinearColor C){
                            if(!MI.IsValid()) return;
                            C.A=Alpha;
                            FScopedTransaction Tx(T(TEXT("Change Toon Color")));
                            MI->Modify();
                            MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(Key),C);
                            MI->PostEditChange();
                            GEditor->RedrawLevelEditingViewports();
                        }));
                        Args.ParentWidget=AsShared();
                        Args.bOnlyRefreshOnOk=true;
                        OpenColorPicker(Args);
                        return FReply::Handled();
                    })[SNew(SColorBlock).Color_Lambda(Color).Size(FVector2D(80,16))]]];
        };

        Section(0,TEXT("Model Compatibility Checker"),TEXT("mesh slots scan"));
        Button(TEXT("Check selected model"),[this](){
            auto Items=Choices();int32 Missing=0;
            for(auto Item:Items) if(!Item.Part->GetMaterial(Item.Index)) ++Missing;
            Status=FString::Printf(TEXT("%d mesh slots | %d empty slots"),Items.Num(),Missing);
        });
        Section(0,TEXT("Apply Toon"),TEXT("convert original body"));
        Help(TEXT("Choose a slot above. Apply Body Skin for Artistic Skin and debug views. Each conversion creates a new instance."));
        Button(TEXT("Apply Toon to This Slot"),[this](){Apply();if(Current()) Navigate(1);});
        Button(TEXT("Apply Body Skin to This Slot"),[this](){Apply(false,true);if(IsBody()) Navigate(1);});
        Section(1,TEXT("Base Shading"),TEXT("base color tint"));
        Help(TEXT("Edits affect the displayed material instance. Ctrl+Z undoes changes."));
        Swatch(TEXT("Base Color"),TEXT("BaseTint"));
        Section(1,TEXT("MatCap"),TEXT("material capture pearl steel satin reflection tint rotation blend mask"));
        Help(TEXT("Pick a preset or select a color texture in the Content Browser. Orbit the camera to see the reflection. Reduce Intensity when layering with Hair Shading."));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsEnabled_Lambda([this](){return Current()!=nullptr;})
            .IsChecked_Lambda([this](){return Read(TEXT("MatCapEnabled"),-1)>.5f?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Write(TEXT("MatCapEnabled"),-1,State==ECheckBoxState::Checked?1.f:0.f);})
            [SNew(STextBlock).Text(T(TEXT("Enable MatCap")))]];
        auto CapLabel=[this,&Box](FName Key,FString Label){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this,Key,Label](){
                UTexture* Tex=nullptr;
                if(auto* MI=Current()) MI->GetTextureParameterValue(FMaterialParameterInfo(Key),Tex);
                return T(Label+(Tex?Tex->GetName():FString(TEXT("None"))));
            })];
        };
        CapLabel(TEXT("MatCapMap"),TEXT("MatCap Texture   "));
        Button(TEXT("Use Selected MatCap Texture"),[this](){AssignSurfaceTexture(TEXT(""));});
        auto Samples=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[Samples];
        for(const TCHAR* Name:{TEXT("Pearl"),TEXT("Steel"),TEXT("Satin")})
            Samples->AddSlot().Padding(1)[SNew(SButton).Text(T(Name)).HAlign(HAlign_Center)
                .OnClicked_Lambda([this,Name](){AssignSurfaceTexture(Name);return FReply::Handled();})];
        Help(TEXT("Blend Mode"));
        auto Blends=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[Blends];
        int32 BlendIndex=0;
        for(const TCHAR* Name:{TEXT("Add"),TEXT("Multiply"),TEXT("Replace")}){
            const int32 I=BlendIndex++;
            Blends->AddSlot().Padding(1)[SNew(SButton).Text(T(Name)).HAlign(HAlign_Center)
                .IsEnabled_Lambda([this](){return Current()!=nullptr;})
                .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(FMath::RoundToInt(Read(TEXT("MatCapBlend"),-1))==I?FLinearColor(.15f,.4f,.72f):FLinearColor::White);})
                .OnClicked_Lambda([this,I](){Write(TEXT("MatCapBlend"),-1,I);return FReply::Handled();})];
        }
        Field(TEXT("Intensity"),TEXT("MatCapIntensity"),0,1);
        Swatch(TEXT("Tint"),TEXT("MatCapTint"));
        Field(TEXT("Rotation (degrees)"),TEXT("MatCapRotation"),-180,180);
        CapLabel(TEXT("MatCapMask"),TEXT("Mask (red channel)   "));
        Help(TEXT("Use a linear mask with sRGB off. White reveals MatCap and black hides it."));
        Button(TEXT("Use Selected MatCap Mask"),[this](){AssignSurfaceTexture(TEXT(""),TEXT("MatCapMask"));});
        Button(TEXT("Clear MatCap Mask"),[this](){AssignSurfaceTexture(TEXT("White"),TEXT("MatCapMask"));});

        Section(1,TEXT("Stylized Specular"),TEXT("highlight spot tint intensity size softness skin fabric metal mask"));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            if(!Current()) return T(TEXT("Select a Toon material slot first."));
            if(Read(TEXT("HairEnabled"),-1)>.5f) return T(TEXT("Hair Shading takes priority. Turn it off below to use Stylized Specular."));
            return T(TEXT("Try Metal on a curved surface. Orbit the camera or adjust Lighting > Light XYZ. Size widens the spot. MatCap stays independent."));
        })];
        auto SpecParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Current() && Read(TEXT("HairEnabled"),-1)<.5f?EVisibility::Visible:EVisibility::Collapsed;});
        SpecParent->AddSlot().AutoHeight()[Box];
        auto SpecToggle=[this,&Box](FName Param,FString Label){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SCheckBox)
                .IsChecked_Lambda([this,Param](){return Read(Param,-1)>.5f?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
                .OnCheckStateChanged_Lambda([this,Param](ECheckBoxState State){Write(Param,-1,State==ECheckBoxState::Checked?1.f:0.f);})
                [SNew(STextBlock).Text(T(Label))]];
        };
        SpecToggle(TEXT("StylizedSpecular"),TEXT("Enable Stylized Specular"));
        auto SpecGroup=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("StylizedSpecular"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        SpecGroup->AddSlot().AutoHeight()[Box];
        auto SpecStyles=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[SpecStyles];
        int32 SpecIndex=0;
        for(const TCHAR* Name:{TEXT("Skin"),TEXT("Fabric"),TEXT("Metal")}){
            const int32 I=SpecIndex++;
            SpecStyles->AddSlot().Padding(1)[SNew(SButton).Text(T(Name)).HAlign(HAlign_Center)
                .OnClicked_Lambda([this,I](){SpecPreset(I);return FReply::Handled();})];
        }
        SpecToggle(TEXT("SpecFollowSun"),TEXT("Follow Atmosphere Sun Light (Index 0)"));
        Swatch(TEXT("Highlight Tint"),TEXT("SpecTint"));
        Field(TEXT("Intensity"),TEXT("SpecIntensity"),0,2);
        Field(TEXT("Size"),TEXT("SpecSize"),.01f,.7f);
        Field(TEXT("Edge Softness"),TEXT("SpecFeather"),0,1);
        CapLabel(TEXT("SpecMask"),TEXT("Specular Mask (R)   "));
        Help(TEXT("Select a linear mask in the Content Browser. UV0 red controls coverage. White reveals highlights. Black hides them."));
        Button(TEXT("Use Selected Specular Mask"),[this](){AssignSurfaceTexture(TEXT(""),TEXT("SpecMask"));});
        Button(TEXT("Clear Specular Mask"),[this](){AssignSurfaceTexture(TEXT("White"),TEXT("SpecMask"));});

        Section(1,TEXT("Hair Shading"),TEXT("strand highlights anisotropic flow mask ring secondary breakup"));
        Help(TEXT("Choose a hair slot and apply Toon. Highlights follow the camera and Lighting > Light XYZ. Use local Z for upright strands. Shared instances affect all matching slots."));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsEnabled_Lambda([this](){return Current()!=nullptr;})
            .IsChecked_Lambda([this](){return Read(TEXT("HairEnabled"),-1)>.5f?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Write(TEXT("HairEnabled"),-1,State==ECheckBoxState::Checked?1.f:0.f);})
            [SNew(STextBlock).Text(T(TEXT("Enable Hair Shading")))]];
        auto HairParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("HairEnabled"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        HairParent->AddSlot().AutoHeight()[Box];
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return Read(TEXT("HairFollowSun"),-1)>.5f?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Write(TEXT("HairFollowSun"),-1,State==ECheckBoxState::Checked?1.f:0.f);})
            [SNew(STextBlock).Text(T(TEXT("Follow Atmosphere Sun Light (Index 0)")))]];
        Help(TEXT("Hair Normal Smoothing"));
        Help(TEXT("Pin the hair with Use selected model. Select the calibrated head in the Outliner and bind. Repeat for other pieces using the same head. Zero restores the original normals."));
        Button(TEXT("Bind Selected Head"),[this](){
            auto* A=GEditor->GetSelectedActors()->GetTop<AActor>();
            LinkNormals(A?A->FindComponentByClass<UVRLFaceFrame>():nullptr);
        });
        Button(TEXT("Unbind Shared Head"),[this](){LinkNormals(nullptr,true);});
        Field(TEXT("Hair Normal Smoothing"),TEXT("HairNormalSmooth"),0,1);
        Field(TEXT("Center Height"),TEXT("HairCenterHeight"),-1,1);
        Field(TEXT("Center Depth"),TEXT("HairCenterDepth"),-1,1);
        Field(TEXT("Height Ratio"),TEXT("HairHeightRatio"),.4f,2.f);
        Field(TEXT("Depth Ratio"),TEXT("HairDepthRatio"),.4f,2.f);
        Help(TEXT("1   Strand Highlights"));
        Field(TEXT("Strand Direction X (Local)"),TEXT("HairDirection"),-1,1,0);
        Field(TEXT("Strand Direction Y"),TEXT("HairDirection"),-1,1,1);
        Field(TEXT("Strand Direction Z"),TEXT("HairDirection"),-1,1,2);
        Swatch(TEXT("Highlight Color"),TEXT("HairColor"));
        Field(TEXT("Highlight Strength"),TEXT("HairStrength"),0,2);
        Field(TEXT("Highlight Width"),TEXT("HairWidth"),.01f,.5f);
        Field(TEXT("Highlight Softness"),TEXT("HairSoftness"),.001f,.3f);
        Field(TEXT("Highlight Position"),TEXT("HairPosition"),-1,1);
        Field(TEXT("Highlight Breakup"),TEXT("HairBreakup"),0,.15f);
        Swatch(TEXT("Secondary Color"),TEXT("HairSecondaryColor"));
        Field(TEXT("Secondary Strength"),TEXT("HairSecondary"),0,1);
        Field(TEXT("Secondary Offset"),TEXT("HairSecondaryOffset"),-.8f,.8f);
        Help(TEXT("2   Flow Map (RG)\nSelect a linear texture in the Content Browser. Mid-gray uses the local axis. Flow affects both strand bands."));
        auto HairMap=[this,&Box,&Button](bool Flow){
            Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this,Flow](){
                UTexture* Tex=nullptr;
                if(auto* MI=Current()) MI->GetTextureParameterValue(FMaterialParameterInfo(Flow?TEXT("HairFlow"):TEXT("HairMask")),Tex);
                return T(Tex?Tex->GetName():FString(TEXT("None")));
            })];
            Button(Flow?TEXT("Use Selected Flow Map"):TEXT("Use Selected Highlight Mask"),[this,Flow](){HairTexture(Flow,false);});
            Button(Flow?TEXT("Clear Flow Map"):TEXT("Clear Highlight Mask"),[this,Flow](){HairTexture(Flow,true);});
        };
        HairMap(true);
        Button(TEXT("Create and Assign Wavy Flow Sample"),[this](){HairTexture(true,false,true);});
        Field(TEXT("Flow Influence"),TEXT("HairFlowStrength"),0,1);
        Help(TEXT("3   Ring Highlight\nTry Ring Strength 0.45. Set Highlight Strength to zero to isolate the ring. Set Ring Motion to zero to lock its height."));
        Field(TEXT("Ring Strength"),TEXT("HairRing"),0,2);
        Swatch(TEXT("Ring Color"),TEXT("HairRingColor"));
        Field(TEXT("Ring Height"),TEXT("HairRingHeight"),-1,1);
        Field(TEXT("Ring Width"),TEXT("HairRingWidth"),.01f,.4f);
        Field(TEXT("Ring Softness"),TEXT("HairRingSoftness"),.001f,.25f);
        Field(TEXT("Ring Motion"),TEXT("HairRingFollow"),0,1);
        Help(TEXT("4   Highlight Mask (R)\nWhite reveals all three bands. Black hides them."));
        HairMap(false);
        Section(1,TEXT("Skin Shading"),TEXT("artistic skin soft toon hard cel color override steps"));
        Help(TEXT("Body Skin only. Soft Toon keeps the original ramp. Artistic Skin separates lit and shadow colors. Steps 0 or 1 gives a continuous transition."));
        auto Modes=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[Modes];
        int32 ModeIndex=0;
        for(const TCHAR* Name:{TEXT("Soft Toon"),TEXT("Hard Cel"),TEXT("Artistic Skin")})
        {
            const int32 I=ModeIndex++;
            Modes->AddSlot().Padding(1)[SNew(SButton).Text(T(Name)).IsEnabled(this,&SPanelTools::IsBody)
                .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(FMath::RoundToInt(Read(TEXT("SkinMode"),-1))==I?FLinearColor(.15f,.4f,.72f):FLinearColor::White);})
                .OnClicked_Lambda([this,I](){Write(TEXT("SkinMode"),-1,I);return FReply::Handled();})];
        }
        Field(TEXT("Shadow Override"),TEXT("ShadowOverride"),0,1,-1,true);
        Field(TEXT("Shadow Steps"),TEXT("ShadowSteps"),0,8,-1,true);
        Swatch(TEXT("Light Color"),TEXT("ArtLight"));
        Swatch(TEXT("Shadow Color"),TEXT("ArtShadow"));
        Field(TEXT("Skin Amount"),TEXT("SkinAmount"),0,1,-1,true);
        Swatch(TEXT("Skin Warmth"),TEXT("Warmth"));
        Field(TEXT("Scatter"),TEXT("Scatter"),0,1,-1,true);
        Field(TEXT("Scatter Width"),TEXT("SkinWidth"),.001f,1,-1,true);
        Field(TEXT("Backlight"),TEXT("Transmission"),0,2,-1,true);
        Section(1,TEXT("Shadows & Boundary"),TEXT("threshold softness line width ramp"));
        Field(TEXT("Threshold"),TEXT("Threshold"),-1,1);
        Field(TEXT("Softness"),TEXT("Softness"),.001f,1);
        Field(TEXT("Ramp"),TEXT("RampStrength"),0,1,-1,true);
        Field(TEXT("Ramp Start"),TEXT("RampStart"),0,1,-1,true);
        Field(TEXT("Ramp Pivot"),TEXT("RampPivot"),0,1,-1,true);
        Swatch(TEXT("Shadow Tint"),TEXT("ShadowTint"));
        Field(TEXT("Line Width (px)"),TEXT("LineWidth"),0,20,-1,true);
        Field(TEXT("Line Softness"),TEXT("LineFeather"),0,1,-1,true);
        Field(TEXT("Line Opacity"),TEXT("LineOpacity"),0,1,-1,true);
        Swatch(TEXT("Boundary Color"),TEXT("LineColor"));
        Section(1,TEXT("Normal Editing"),TEXT("smoothing smooth normals"),false);
        Help(TEXT("Blend shading normals toward an ellipsoid centered on the mesh bounds. Does not change geometry."));
        Field(TEXT("Normal Smoothing"),TEXT("NormalSmooth"),0,.95f,-1,true);
        Section(1,TEXT("Outline"),TEXT("edge contour silhouette width color"));
        Help(TEXT("Outline the selected slot only. Start at 0.9 px. Closed opaque meshes work best. Use opacity for a quick comparison."));
        Button(TEXT("Apply Outline"),[this](){SetOutline(true);});
        Swatch(TEXT("Outline Color"),TEXT("OutlineColor"));
        Field(TEXT("Width (px)"),TEXT("OutlineWidth"),0,5);
        Field(TEXT("Opacity"),TEXT("OutlineOpacity"),0,1);
        Button(TEXT("Remove Outline"),[this](){SetOutline(false);});
        Section(2,TEXT("Bangs Shadow"),TEXT("hair fringe light shadow bake bangs shadow"));
        Help(TEXT("Pin the head with Use selected model. Choose Body Skin and calibrate above. Select the front hair mesh in the Outliner in a neutral pose, then bake. Re-bake after changing hair geometry."));
        Button(TEXT("Bake and Assign Selected Bangs"),[this](){
            auto* A=GEditor->GetSelectedActors()->GetTop<AActor>();
            UPrimitiveComponent* Source=nullptr;
            if(A){
                TInlineComponentArray<UPrimitiveComponent*> Parts(A);
                for(auto* Part:Parts) if(Part->IsA<USkeletalMeshComponent>() || Part->IsA<UStaticMeshComponent>()){
                    if(Source){Status=TEXT("Select an actor with one front hair mesh.");return;}
                    Source=Part;
                }
            }
            BakeBangs(Source);
        });
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            auto* Mask=AssignedBangs();
            auto* Frame=FaceFrame();
            auto* Sun=Frame?Frame->FollowLight.Get():nullptr;
            return T(FString(TEXT("Mask: "))+(Mask?Mask->GetName():TEXT("Bake first"))+TEXT("  |  Light: ")+(Sun?Sun->GetActorLabel():TEXT("Material XYZ")));
        })];
        Box->AddSlot().AutoHeight()[SNew(SCheckBox).IsEnabled_Lambda([this](){return AssignedBangs()!=nullptr;})
            .IsChecked_Lambda([this](){return Read(TEXT("FringeEnabled"),-1)>.5f?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Write(TEXT("FringeEnabled"),-1,State==ECheckBoxState::Checked?1.f:0.f);})
            [SNew(STextBlock).Text(T(TEXT("Enable Bangs Shadow")))]];
        Swatch(TEXT("Shadow Tint"),TEXT("FringeTint"));
        Field(TEXT("Shadow Strength"),TEXT("FringeStrength"),0,1,-1,true);
        Field(TEXT("Light Travel"),TEXT("FringeDistance"),0,.25f,-1,true);
        Field(TEXT("Vertical Drop"),TEXT("FringeDrop"),-.1f,.2f,-1,true);
        Field(TEXT("Edge Softness"),TEXT("FringeSoftness"),0,4,-1,true);
        Field(TEXT("SDF Shadow Protection"),TEXT("FringeProtection"),0,1,-1,true);
        Help(TEXT("Select a Directional Light and click Follow. Rotate it with Realtime enabled. Increase Vertical Drop to reveal the shadow below the hair."));
        Button(TEXT("Follow Selected Directional Light"),[this](){Follow(true);});
        Button(TEXT("Use Material Light"),[this](){Follow(false);});
        Button(TEXT("Preview Bangs Shadow"),[this](){
            if(!IsBody()) Status=TEXT("Choose the head Body Skin slot first.");
            else if(!FaceFrame()) Status=TEXT("Calibrate from eye bones under Face shading first.");
            else if(!AssignedBangs()) Status=TEXT("Select the front hair actor and click Bake and Assign Selected Bangs.");
            else if(Read(TEXT("FringeEnabled"),-1)<.5f) Status=TEXT("Turn on Enable Bangs Shadow first.");
            else {Preview(12);Status=TEXT("White = shadow. Use front lighting. Click Final to exit.");}
        });
        Button(TEXT("Final"),[this](){Preview(0);});
        Section(2,TEXT("Dynamic Hair Shadow"),TEXT("bangs fringe animation live"));
        Help(TEXT("Pin the calibrated head. Select the front hair actor and bind it. A missing fallback mask is baked automatically. Live capture uses the entire selected mesh. Use a separate face material per character."));
        Button(TEXT("Bind Selected Hair"),[this](){
            auto* A=GEditor->GetSelectedActors()->GetTop<AActor>();
            UMeshComponent* Source=nullptr;
            if(A){
                TInlineComponentArray<UMeshComponent*> Parts(A);
                for(auto* Part:Parts) if(Part->IsA<USkeletalMeshComponent>() || Part->IsA<UStaticMeshComponent>()){
                    if(Source){Status=TEXT("Select an actor with one front hair mesh.");return;}
                    Source=Part;
                }
            }
            BindDynamicHair(Source);
        });
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            auto* Frame=FaceFrame();
            auto* Part=Frame?Frame->HairSource.Get():nullptr;
            if(!Part || Frame->HairSlot!=Slot) return T(TEXT("No live hair source for this slot."));
            return T(Part->GetOwner()->GetActorLabel()+(Frame->IsCapturingHair()?TEXT(" | Live 512 x 512"):TEXT(" | Baked fallback")));
        })];
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsEnabled_Lambda([this](){auto* Frame=FaceFrame();return Frame && Frame->HairSlot==Slot && Frame->HairSource.IsValid();})
            .IsChecked_Lambda([this](){auto* Frame=FaceFrame();return Frame && Frame->HairSlot==Slot && Frame->DynamicHair?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){
                if(auto* Frame=FaceFrame()){
                    FScopedTransaction Tx(T(TEXT("Toggle dynamic hair shadow")));
                    Frame->Modify();Frame->DynamicHair=State==ECheckBoxState::Checked;Frame->Refresh();
                    GEditor->RedrawLevelEditingViewports();
                }
            })[SNew(STextBlock).Text(T(TEXT("Enable Dynamic Hair Shadow")))]];
        Button(TEXT("Preview Hair Shadow"),[this](){if(IsBody()) Preview(12);});
        Button(TEXT("Final"),[this](){Preview(0);});
        Section(2,TEXT("Eye Socket Lighting"),TEXT("eyes socket shadow lid pupil projection cast color line angle mirror rotation"));
        Help(TEXT("Select the head's Body Skin slot. The Unity preset sets both UV regions and enables fill for the original atlas. Other layouts: set UV regions below. Eye textures stay untouched."));
        Button(TEXT("Use Unity Socket UVs + Enable"),[this](){SocketPreset();});
        Field(TEXT("Socket Fill"),TEXT("SocketFill"),0,1,-1,true);
        Swatch(TEXT("Socket Base Color"),TEXT("SocketColor"));
        Swatch(TEXT("Socket Shadow Color"),TEXT("SocketShadowColor"));
        Field(TEXT("Shadow Strength"),TEXT("SocketShadowStrength"),0,1,-1,true);
        Field(TEXT("Shadow Line Height"),TEXT("SocketLineHeight"),0,1,-1,true);
        Field(TEXT("Shadow Line Softness"),TEXT("SocketLineSoftness"),0,1,-1,true);
        Field(TEXT("Shadow Line Angle (deg)"),TEXT("SocketAngle"),-90,90,-1,true);
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SCheckBox).IsEnabled(this,&SPanelTools::IsBody)
            .IsChecked_Lambda([this](){return Read(TEXT("SocketMirror"),-1)>.5f?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Write(TEXT("SocketMirror"),-1,State==ECheckBoxState::Checked?1.f:0.f);})
            [SNew(STextBlock).Text(T(TEXT("Mirror Angle")))]];
        Field(TEXT("Light Rotation Influence"),TEXT("SocketRotationFollow"),0,1,-1,true);
        Field(TEXT("Light Height Influence"),TEXT("SocketHeightFollow"),0,1,-1,true);
        Help(TEXT("Set both influences to 0 for manual control. Mirror Angle tilts the two lids in opposite directions. Use Lid Shadow to preview."));
        Field(TEXT("Pupil Shadow Size"),TEXT("SocketCastRadius"),0,1.5f,-1,true);
        Field(TEXT("Pupil Shadow Softness"),TEXT("SocketShadowSoftness"),0,.5f,-1,true);
        Field(TEXT("Pupil Offset X"),TEXT("SocketCastX"),-1,1,-1,true);
        Field(TEXT("Pupil Offset Y"),TEXT("SocketCastY"),-1,1,-1,true);
        Field(TEXT("Pupil Light Influence"),TEXT("SocketCastFollow"),0,1,-1,true);
        Button(TEXT("Socket Mask"),[this](){EyePreview(9);});
        Button(TEXT("Lid Shadow"),[this](){EyePreview(10);});
        Button(TEXT("Pupil Projection"),[this](){EyePreview(11);});
        Button(TEXT("Final"),[this](){EyePreview(0);});
        Section(2,TEXT("Socket UV Regions"),TEXT("eye atlas islands"),false);
        Help(TEXT("Use UE UV0 coordinates, V down. Set each center and half size. A zero half size disables that island. Use Socket Mask to check for spill."));
        Field(TEXT("A Center U"),TEXT("SocketAU"),0,1,-1,true);
        Field(TEXT("A Center V"),TEXT("SocketAV"),0,1,-1,true);
        Field(TEXT("A Half Width"),TEXT("SocketAW"),0,1,-1,true);
        Field(TEXT("A Half Height"),TEXT("SocketAH"),0,1,-1,true);
        Field(TEXT("B Center U"),TEXT("SocketBU"),0,1,-1,true);
        Field(TEXT("B Center V"),TEXT("SocketBV"),0,1,-1,true);
        Field(TEXT("B Half Width"),TEXT("SocketBW"),0,1,-1,true);
        Field(TEXT("B Half Height"),TEXT("SocketBH"),0,1,-1,true);
        Button(TEXT("Flip Horizontal Light"),[this](){if(IsBody()) Write(TEXT("SocketFlip"),-1,Read(TEXT("SocketFlip"),-1)>.5f?0.f:1.f);});

        Section(2,TEXT("Face shading"),TEXT("face sdf softness boundary strength width scatter ramp"));
        Help(TEXT("For a shared Body Skin slot, calibrate in a neutral pose. White coverage marks the face. Dimensions are in eye distances. Set Face Weight to zero to disable."));
        Button(TEXT("Calibrate from eye bones"),[this](){BindFace();});
        Button(TEXT("Preview Face Coverage"),[this](){if(IsBody()) Preview(7);else Status=TEXT("Select Body Skin first.");});
        Button(TEXT("Preview Face SDF"),[this](){if(IsBody()) Preview(8);else Status=TEXT("Select Body Skin first.");});
        Button(TEXT("Final"),[this](){Preview(0);});
        Field(TEXT("Shadow softness"),TEXT("FaceSoftness"),.001f,.25f,-1,true);
        Help(TEXT("Face SDF and body skin share the same ramp, scattering and shadow boundary. Adjust the body transition under Shadows & Boundary."));
        Field(TEXT("Projection Width"),TEXT("FaceWidth"),.5f,6,-1,true);
        Field(TEXT("Projection Height"),TEXT("FaceHeight"),.5f,6,-1,true);
        Field(TEXT("Horizontal Shift"),TEXT("FaceShiftX"),-2,2,-1,true);
        Field(TEXT("Vertical Shift"),TEXT("FaceShiftY"),-2,2,-1,true);
        Field(TEXT("Depth Shift"),TEXT("FaceDepth"),-2,2,-1,true);
        Field(TEXT("Shadow strength"),TEXT("FaceWeight"),0,1);
        Field(TEXT("Shadow offset"),TEXT("FaceOffset"),-.5f,.5f);
        Field(TEXT("Vertical Influence"),TEXT("VerticalInfluence"),0,1);
        Section(3,TEXT("Lighting Controller"),TEXT("key directional sun fill"));
        Help(TEXT("Copy takes a snapshot. For live Body Skin lighting, use Character > Bangs Shadow > Follow Selected Directional Light. Use Material Light to restore XYZ control."));
        Button(TEXT("Copy Selected Directional Light"),[this](){CopyLight();});
        Field(TEXT("Light X"),TEXT("LightWS"),-1,1,0);
        Field(TEXT("Light Y"),TEXT("LightWS"),-1,1,1);
        Field(TEXT("Light Z"),TEXT("LightWS"),-1,1,2);
        Field(TEXT("Key Strength"),TEXT("KeyStrength"),0,3,-1,true);
        Field(TEXT("Ambient Fill"),TEXT("Fill"),0,1,-1,true);
        Section(4,TEXT("Rendering Debug View"),TEXT("normal mask shadow ramp line boundary albedo"));
        Help(TEXT("Preview Body Skin slots on the selected mesh. Final restores normal shading. Uses custom primitive data index 31."));
        int32 D=0;
        for(const TCHAR* Name:{TEXT("Final"),TEXT("Albedo"),TEXT("Normals"),TEXT("Shadow Mask"),TEXT("Toon Ramp"),TEXT("Shadow Boundary"),TEXT("Skin Mask"),TEXT("Face Coverage"),TEXT("Face SDF"),TEXT("Socket Mask"),TEXT("Lid Shadow"),TEXT("Pupil Projection"),TEXT("Bangs Shadow")})
        {
            int32 I=D++;
            Button(Name,[this,I](){if(I && !IsBody()) Status=TEXT("Select a Body Skin slot first.");else {Preview(I);Status.Empty();}});
        }
        Section(4,TEXT("Environment"),TEXT("rendering exposure bloom studio"),false);
        Box->AddSlot().AutoHeight()[SNew(SEnvironment)];
        Section(5,TEXT("Material Usage"),TEXT("performance mesh slots count"));
        Button(TEXT("Analyze target"),[this](){
            auto Items=Choices();TSet<UPrimitiveComponent*> Parts; TSet<UMaterialInterface*> Materials;
            for(auto Item:Items){Parts.Add(Item.Part.Get());if(auto* M=Item.Part->GetMaterial(Item.Index)) Materials.Add(M);}
            Status=FString::Printf(TEXT("%d meshes | %d slots | %d unique materials"),Parts.Num(),Items.Num(),Materials.Num());
        });
        Section(6,TEXT("Material Presets"),TEXT("save load skin"));
        Help(TEXT("One local Body Skin preset. Saving replaces the previous preset. Textures and light direction stay unchanged."));
        Button(TEXT("Save Skin Preset"),[this](){Style(true);});
        Button(TEXT("Load Skin Preset"),[this](){Style(false);});

        if(FParse::Param(FCommandLine::Get(),TEXT("VRLOutlineTest")))
        {
            UseSelected();
            Pinned=true;
            if(OutlineMesh() && !Outline())
            {
                auto* Original=Mesh->GetMaterial(Slot);
                SetOutline(true,true);
                if(Outline() && FMath::IsNearlyEqual(Read(TEXT("OutlineWidth"),-1),.9f))
                {
                    Write(TEXT("OutlineWidth"),-1,3.f);
                    if(Read(TEXT("OutlineWidth"),-1)==3.f)
                    {
                        SetOutline(false,true);
                        if(!Outline() && Original==Mesh->GetMaterial(Slot))
                            UE_LOG(LogTemp,Display,TEXT("VRLC outline slot PASS %s"),*SlotText(Mesh.Get(),Slot));
                    }
                }
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLNormalTest"))){
            UseSelected();Pinned=true;
            if(Current()){
                for(TActorIterator<AActor> It(Mesh->GetWorld());It;++It)
                    if(auto* Frame=It->FindComponentByClass<UVRLFaceFrame>()){
                        LinkNormals(Frame);
                        UE_LOG(LogTemp,Display,TEXT("VRLNormal %s"),*Status);
                        break;
                    }
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLSpecTest"))){
            UseSelected();Pinned=true;
            if(Current()){
                Write(TEXT("HairEnabled"),-1,0);
                for(int32 I=0;I<3;I++){
                    SpecPreset(I);
                    UE_LOG(LogTemp,Display,TEXT("VRLSpec preset %d %.2f %.2f %.2f"),I,Read(TEXT("SpecIntensity"),-1),Read(TEXT("SpecSize"),-1),Read(TEXT("SpecFeather"),-1));
                }
                AssignSurfaceTexture(TEXT("White"),TEXT("SpecMask"));
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLMatCapTest"))){
            UseSelected();Pinned=true;
            for(const TCHAR* Name:{TEXT("Pearl"),TEXT("Steel"),TEXT("Satin")}){
                AssignSurfaceTexture(Name);
                UE_LOG(LogTemp,Display,TEXT("VRLCap %s"),*Status);
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLHairTest"))){
            UseSelected();Pinned=true;
            if(Current()){
                Write(TEXT("HairEnabled"),-1,1);
                HairTexture(true,false,true);
                UE_LOG(LogTemp,Display,TEXT("VRLHair %s"),*Status);
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLBangsTest")))
        {
            UseSelected();Pinned=true;
            for(auto Choice:Choices()){
                Pick(Choice);
                if(!IsBody()) continue;
                if(!FaceFrame()) BindFace();
                for(TActorIterator<AActor> It(Mesh->GetWorld());It;++It)
                    if(It->GetActorLabel()==TEXT("frontHair") && It->FindComponentByClass<USkeletalMeshComponent>()){
                        BakeBangs(It->FindComponentByClass<USkeletalMeshComponent>());
                        if(FParse::Param(FCommandLine::Get(),TEXT("VRLLiveTest")))
                            BindDynamicHair(It->FindComponentByClass<USkeletalMeshComponent>());
                        UE_LOG(LogTemp,Display,TEXT("VRLBangs %s"),*Status);
                        break;
                    }
                break;
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLEyeTest")))
        {
            UseSelected();Pinned=true;
            for(auto Choice:Choices())
            {
                Pick(Choice);
                if(!IsBody()) continue;
                BindFace();
                SocketPreset();
                UE_LOG(LogTemp,Display,TEXT("VRLEye %s"),*Status);
                EyePreview(9);
                break;
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLFaceTest")))
        {
            UseSelected();Pinned=true;
            for(auto Choice:Choices())
            {
                Pick(Choice);
                if(!IsBody()) continue;
                BindFace();
                UE_LOG(LogTemp,Display,TEXT("VRLF %s"),*Status);
                Preview(7);
                break;
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLPanelTest")))
        {
            UseSelected();
            Pinned=true;
            for (auto Item:Choices())
            {
                Pick(Item);
                if(!IsBody()) continue;
                SlotsMenu();
                for(int32 I=0;I<7;I++) Navigate(I);
                for(int32 I=1;I<=6;I++)
                {
                    Preview(I);
                    const auto& Data=Mesh->GetCustomPrimitiveData().Data;
                    if(!Data.IsValidIndex(31) || Data[31]!=9300+I) return;
                }
                const float Saved=Previous;
                Preview(0);
                if(Mesh->GetCustomPrimitiveData().Data[31]==Saved)
                    UE_LOG(LogTemp,Display,TEXT("VRLC Panel PASS %s"),*SlotText(Mesh.Get(),Slot));
                break;
            }
        }

    }
};
class FEditorModule final : public IModuleInterface
{
    TWeakPtr<SDockTab> OpenTab;
    TSharedRef<SDockTab> Spawn(const FSpawnTabArgs&)
    {
        auto Tab=SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SPanelTools)];
        OpenTab=Tab;
        return Tab;
    }
    void RegisterMenus()
    {
        FToolMenuOwnerScoped Owner(this);
        auto* Menu=UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
        Menu->FindOrAddSection("VRL").AddMenuEntry("VRLTools",T(TEXT("VRL Stylized Tools")),
            T(TEXT("Edit character shading")),FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([](){FGlobalTabmanager::Get()->TryInvokeTab(TabId);})));
    }
public:
    void StartupModule() override
    {
        if (IsRunningCommandlet()) return;
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId,FOnSpawnTab::CreateRaw(this,&FEditorModule::Spawn))
            .SetDisplayName(T(TEXT("VRL Stylized Tools"))).SetMenuType(ETabSpawnerMenuType::Hidden);
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this,&FEditorModule::RegisterMenus));
    }
    void ShutdownModule() override
    {
        if (IsRunningCommandlet()) return;
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        if (auto Tab=OpenTab.Pin()) Tab->RequestCloseTab();
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabId);
    }
};
}
IMPLEMENT_MODULE(VRL::FEditorModule, VRLStylizedEditor)











