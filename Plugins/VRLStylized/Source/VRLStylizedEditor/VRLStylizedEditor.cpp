#include "Settings/ProjectPackagingSettings.h"
#include "CoreMinimal.h"
#include "LevelEditorViewport.h"
#include "ImageUtils.h"
#include "Animation/AnimSequence.h"
#include "VRLAdditivePreview.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/SkeletalMeshActor.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UObject/MetaData.h"
#include "Misc/ScopeExit.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SWindow.h"
#include "Rendering/DrawElements.h"
#include "Modules/ModuleManager.h"
#include "Editor.h"
#include "VRLFaceFrame.h"
#include "VRLDeformationOutline.h"
#include "VRLToonRamp.h"
#include "VRLMaterialBackup.h"
#include "VRLStylePresets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "PixelFormat.h"
#include "Components/DirectionalLightComponent.h"
#include "FileHelpers.h"
#include "PropertyCustomizationHelpers.h"
#include "VRLInnerOutline.h"
#include "VRLLightingController.h"
#include "Components/DirectionalLightComponent.h"
#include "PropertyEditorModule.h"
#include "IDetailsView.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "SkeletalRenderPublic.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Factories/MaterialInstanceConstantFactoryNew.h"
#include "Widgets/Colors/SColorPicker.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/Texture2D.h"
#include "EditorFramework/AssetImportData.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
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

#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionTextureSampleParameter.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "Misc/AutomationTest.h"
#include "VRLEnvironment.h"
namespace VRL
{
static const FName TabId(TEXT("VRLStylizedTools"));
static FText T(const FString& S) { return FText::FromString(S); }

#include "FaceSDF.inl"
#include "AnatomicalFace.inl"
#include "BrowPicker.inl"
#include "BaseInput.inl"
#include "ModelCompatibility.inl"
#include "ToonRamp.inl"
#include "SplitComparison.inl"
#include "BatchMaterials.inl"
#include "CharacterValidation.inl"
#include "MultiModelTest.inl"
#include "PresetStyles.inl"
#include "ShaderPerformance.inl"
#include "DeformationTest.inl"

class SPanelTools final : public SCompoundWidget
{
    TWeakObjectPtr<AVRLInnerOutline> Inner;
    TSharedPtr<IDetailsView> EdgeDetails,RimDetails,ContactDetails,BloomDetails,GradeDetails;
    void ToggleScreenEffect(bool AVRLInnerOutline::*Setting,ECheckBoxState V){
                if(!GEditor || GEditor->PlayWorld)return;
                BindEdges();
                FScopedTransaction Tx(T(TEXT("Toggle VRL screen effect")));
                if(!Inner.IsValid() && V==ECheckBoxState::Checked){
                    auto* World=GEditor->GetEditorWorldContext().World();
                    FActorSpawnParameters Params;
                    Params.OverrideLevel=World->PersistentLevel;
                    Params.ObjectFlags|=RF_Transactional;
                    if(auto* New=World->SpawnActor<AVRLInnerOutline>(Params)){
                        New->SetActorLabel(TEXT("VRL Screen Effects"));
                        New->SetIsSpatiallyLoaded(false);
                    }
                    BindEdges();
                }
                if(Inner.IsValid()){
                    Inner->Modify();
                    if(Setting)(Inner.Get()->*Setting)=V==ECheckBoxState::Checked;
                    Inner->Refresh();
                    GEditor->RedrawLevelEditingViewports();
                }
    }
    TWeakObjectPtr<ADirectionalLight> LightingKey;
    TWeakObjectPtr<UVRLLightingController> LightingRig;
    TSharedPtr<IDetailsView> LightingDetails;
    void BindLighting(){
        if(!GEditor || GEditor->PlayWorld || !LightingDetails)return;
        auto* World=GEditor->GetEditorWorldContext().World();
        LightingKey=UVRLLightingController::FindKey(World);
        auto* Rig=LightingKey.IsValid()?LightingKey->FindComponentByClass<UVRLLightingController>():nullptr;
        if(Rig!=LightingRig.Get() || LightingRig.IsStale()){
            LightingRig=Rig;
            LightingDetails->SetObject(Rig);
        }
    }
    void LightingAction(int32 Index){
        BindLighting();
        if(!GEditor || GEditor->PlayWorld)return;
        auto* World=GEditor->GetEditorWorldContext().World();
        if(!World)return;
        FScopedTransaction Tx(T(TEXT("Edit Stylized Lighting")));
        if(Index==-3 && !LightingKey.IsValid()){
            FActorSpawnParameters P;
            P.ObjectFlags|=RF_Transactional;
            if(auto* Sun=World->SpawnActor<ADirectionalLight>(P)){
                Sun->SetActorLabel(TEXT("VRL Key Light"));
                Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
                Sun->SetActorRotation(FRotator(-35,145,0));
                Sun->GetLightComponent()->SetIntensity(1);
            }
        }else if(Index==-2 && LightingKey.IsValid()){
            UVRLLightingController::AddToKey(LightingKey.Get());
        }else if(LightingRig.IsValid()){
            LightingKey->Modify();
            LightingRig->Modify();
            if(Index==-1)LightingRig->RestoreOriginalKey();
            else LightingRig->ApplyLightingPreset(Index);
            LightingDetails->ForceRefresh();
        }
        BindLighting();
        GEditor->RedrawLevelEditingViewports();
    }
    void BindEdges(){
        AVRLInnerOutline* Actor=nullptr;
        if(GEditor && GEditor->GetEditorWorldContext().World()){
            for(TActorIterator<AVRLInnerOutline> It(GEditor->GetEditorWorldContext().World());It;++It){Actor=*It;break;}
        }
        if(Inner.Get()!=Actor || Inner.IsStale()){
            Inner=Actor;
            EdgeDetails->SetObject(Actor);
            RimDetails->SetObject(Actor);
            ContactDetails->SetObject(Actor);
            BloomDetails->SetObject(Actor);
            GradeDetails->SetObject(Actor);
        }
    }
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
        if (!MI || MI->GetPathName()==TEXT("/VRLStylized/Core/MI_VRLBodySkin.MI_VRLBodySkin") || MI->GetPathName()==TEXT("/VRLStylized/Core/MI_VRLToon_Auto.MI_VRLToon_Auto") || MI->GetPathName()==TEXT("/VRLStylized/Core/MI_VRLToon.MI_VRLToon")) return nullptr;
        auto* Base = MI->GetMaterial();
        return Base && (Base->GetPathName()==TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin") || Base->GetPathName()==TEXT("/VRLStylized/Core/M_VRLToon.M_VRLToon") || Base->GetPathName()==TEXT("/VRLStylized/Core/M_VRLToon_Auto.M_VRLToon_Auto")) ? MI : nullptr;
    }

    bool OwnsMesh() const
    {
        auto* Owner=Mesh.IsValid()?Mesh->GetOwner():nullptr;
        return Target.IsValid() && Owner && (Owner==Target.Get() || Owner->IsAttachedTo(Target.Get()));
    }

    static bool ModelPart(UPrimitiveComponent* P)
    {
        if(!IsValid(P) || P->IsEditorOnly() || P->IsVisualizationComponent() || P->GetNumMaterials()<=0)return false;
        if(auto* Sk=Cast<USkinnedMeshComponent>(P))return Sk->GetSkinnedAsset()!=nullptr;
        if(auto* Sm=Cast<UStaticMeshComponent>(P))return Sm->GetStaticMesh()!=nullptr;
        return false;
    }
    void SelectSlot(bool Next)
    {
        auto All=Choices();
        if(All.IsEmpty()){
            Mesh.Reset();Slot=0;
            Status=TEXT("No usable mesh slots. Choose a character root or use Parent model.");
            return;
        }
        int32 Index=All.IndexOfByPredicate([this](const auto& Item){return Item.Part==Mesh && Item.Index==Slot;});
        Index=Next?(Index+1)%All.Num():0;
        Mesh=All[Index].Part;Slot=All[Index].Index;
        Status=FString::Printf(TEXT("%d slots | %s"),All.Num(),Current()?TEXT("Toon controls active"):TEXT("Select a slot or apply Toon."));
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

    void Batch(EVRLBatch Op){
        if(!GEditor || GEditor->PlayWorld){Status=TEXT("Stop Play mode before changing scene materials.");return;}
        TArray<AActor*> Roots;
        if(Pinned && Target.IsValid())Roots.Add(Target.Get());
        else Roots=GEditor->GetEditorSubsystem<UEditorActorSubsystem>()->GetSelectedLevelActors();
        if(Roots.IsEmpty() && Target.IsValid())Roots.Add(Target.Get());
        TSet<AActor*> Actors;
        for(auto* Root:Roots)if(IsValid(Root) && Root->GetWorld()==GEditor->GetEditorWorldContext().World()){
            Actors.Add(Root);
            TArray<AActor*> Children;Root->GetAttachedActors(Children,true,true);
            for(auto* Child:Children)Actors.Add(Child);
        }
        TArray<UMeshComponent*> Parts;
        for(auto* A:Actors)if(IsValid(A)){
            TInlineComponentArray<UMeshComponent*> Components(A);
            for(auto* P:Components)if(ModelPart(P))Parts.AddUnique(P);
        }
        if(Parts.IsEmpty()){Status=TEXT("Select one or more model roots in the Outliner.");return;}
        Preview(0);ScanTarget.Reset();
        if(Op==EVRLBatch::Restore){
            if(auto Image=SplitImage.Pin();Image && Actors.Contains(Image->ModelRoot())){
                Image->Pose.Release();Image->Anim.Stop();
                if(auto Window=SplitWindow.Pin())Window->RequestDestroyWindow();
            }
        }
        FVRLBatch Job;
        for(auto* A:Actors){
            auto* Root=A;
            while(Root->GetAttachParentActor() && Actors.Contains(Root->GetAttachParentActor()))
                Root=Root->GetAttachParentActor();
            Job.Groups.Add(A,Root);
        }
        Job.Run(Parts,Op);
        Status=Job.Summary(Op);
        if(Op==EVRLBatch::Inspect)FMessageDialog::Open(EAppMsgType::Ok,FText::FromString(Status+TEXT("\n\n")+Job.Report));
        if(Op==EVRLBatch::Setup && Inner.IsValid())Inner->Refresh();
    }
    void Apply(bool Test=false, bool Body=false)
    {
        if (!OwnsMesh() || Slot<0 || Slot>=Mesh->GetNumMaterials() || GEditor->PlayWorld)
        { Status=TEXT("Select a mesh slot in edit mode first."); return; }
        if (Current() && (!Body || IsBody())) { Status=TEXT("Already Toon. Existing edits preserved."); return; }
        auto* P=Cast<UMeshComponent>(Mesh.Get());
        auto* Original=Mesh->GetMaterial(Slot);
        if(!P || !Original || (!Test && !Original->IsAsset())){Status=TEXT("Assign a persistent material first.");return;}
        auto* B=FVRLBatch::Get(P);
        auto* S=B?B->Slots.Find(Slot):nullptr;
        if(S && (S->SlotName!=FVRLBatch::NameAt(P,Slot) || (Original!=S->Original && Original!=S->Applied))){
            Status=TEXT("This slot has a different assignment. Existing backup preserved.");return;
        }
        if(S && Original==S->Original && S->Applied){
            FScopedTransaction Tx(T(TEXT("Resume Toon material")),!Test);
            B->Modify();FVRLBatch::Show(P,Slot,*S,false);
            Status=TEXT("Resumed saved Toon settings. Use Apply Body Skin again to upgrade.");
            GEditor->RedrawLevelEditingViewports();return;
        }
        auto* Copy=FVRLBatch::Convert(Original,Test,Body,Status);
        if(!Copy)return;
        FScopedTransaction Tx(T(TEXT("Convert Material to VRL Toon")),!Test);
        auto* Old=IsToonSurface(Original)?FVRLBatch::Legacy(Original):nullptr;
        FVRLBatch::Remember(P,Slot,Old?Old:Original,Copy,Old!=nullptr);
        P->SetMaterial(Slot,Copy);
        GEditor->RedrawLevelEditingViewports();
    }
    UMeshComponent* OutlineMesh() const
    {
        return OwnsMesh() && Slot>=0 && Slot<Mesh->GetNumMaterials()?Cast<UMeshComponent>(Mesh.Get()):nullptr;
    }
    UMaterialInstanceConstant* Outline() const
    {
        auto* P=OutlineMesh();
        auto* MI=P?Cast<UMaterialInstanceConstant>(P->GetOverlayMaterial(true,Slot)):nullptr;
        return MI && MI->GetMaterial() && MI->GetMaterial()->GetPathName()==TEXT("/VRLStylized/Core/M_VRLOutline.M_VRLOutline")?MI:nullptr;
    }
    UMaterialInstanceConstant* Edited(FName K) const
    {
        return K==TEXT("OutlineColor") || K==TEXT("OutlineWidth") || K==TEXT("OutlineOpacity") || K==TEXT("DeformationInfluence") || K==TEXT("OutlineMinWidth") || K==TEXT("OutlineMaxWidth") ? Outline():Current();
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
            auto* Base=LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLOutline.M_VRLOutline"));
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

    UVRLDeformationOutline* Sampler()const{
        auto* P=Cast<USkeletalMeshComponent>(Mesh.Get());
        if(!P || !P->GetOwner())return nullptr;
        TInlineComponentArray<UVRLDeformationOutline*> All(P->GetOwner());
        for(auto* S:All)if(S->Target==P)return S;
        return nullptr;
    }
    void SetSampling(bool Enable){
        if(!Target.IsValid() || !GEditor || GEditor->PlayWorld){Status=TEXT("Choose a character root in edit mode.");return;}
        FScopedTransaction Tx(T(TEXT("Configure animation-driven outlines")));
        auto PreviousMesh=Mesh;int PreviousSlot=Slot;
        TSet<USkeletalMeshComponent*> Done;
        int Lines=0,Skipped=0;
        for(auto Choice:Choices()){
            auto* P=Cast<USkeletalMeshComponent>(Choice.Part.Get());
            if(!P || !P->GetSkeletalMeshAsset() || !P->GetOwner() || P->IsEditorOnly() || P->IsVisualizationComponent())continue;
            Mesh=P;Slot=Choice.Index;
            auto* S=Sampler();
            if(!Enable){
                if(S && !Done.Contains(P)){S->Modify();S->bEnabled=false;S->Release();Done.Add(P);}
                continue;
            }
            if(!IsToonSurface(P->GetMaterial(Slot)))continue;
            if(!Outline())SetOutline(true);
            auto* Line=Outline();
            if(!Line){++Skipped;continue;}
            if(!Done.Contains(P)){
                if(!S){
                    auto* Owner=P->GetOwner();Owner->Modify();
                    S=NewObject<UVRLDeformationOutline>(Owner,NAME_None,RF_Transactional);
                    S->Target=P;Owner->AddInstanceComponent(S);S->RegisterComponent();
                }
                S->Modify();S->bEnabled=true;Done.Add(P);
            }
            Line->Modify();
            Line->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("DeformationInfluence")),1.f);
            if(FVRLPerformance::Read(Line,TEXT("OutlineWidth"))<=0)
                Line->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("OutlineWidth")),2.f);
            Line->PostEditChange();++Lines;
        }
        Mesh=PreviousMesh;Slot=PreviousSlot;
        Status=Enable?FString::Printf(TEXT("Sampling enabled on %d skeletal meshes / %d Toon slots. %d skipped. Check sampling status per mesh. Save All to keep changes."),Done.Num(),Lines,Skipped):
            FString::Printf(TEXT("Sampling disabled on %d meshes. Static outlines kept."),Done.Num());
        GEditor->RedrawLevelEditingViewports();
    }
    int32 FringeMode()const{return FMath::Clamp(FMath::RoundToInt(Read(TEXT("FringeBlend"),-1)),0,3);}
    static const TCHAR* BlendName(int32 Mode){
        static const TCHAR* Names[]={TEXT("Multiply"),TEXT("Min"),TEXT("Unified Shadow"),TEXT("Artistic Blend")};
        return Names[Mode];
    }
    static const TCHAR* BlendHint(int32 Mode){
        static const TCHAR* Hints[]={
            TEXT("Multiply stacks the fringe tint over the finished face."),
            TEXT("Min keeps the darker tint factor per channel, reducing double shadows."),
            TEXT("Unified Shadow combines the masks before face coloring. The face palette or ramp sets the shadow color. Tint applies outside the face."),
            TEXT("Overlap Protection blends from Multiply (0) to Min (1). Try 0.75 for a softer overlap.")};
        return Hints[Mode];
    }
    void SetFringeMode(int32 Mode){if(IsBody())Write(TEXT("FringeBlend"),-1,float(Mode));}
    TSharedRef<SWidget> BlendMenu(){
        FMenuBuilder Menu(true,nullptr);
        for(int32 I=0;I<4;++I)
            Menu.AddMenuEntry(T(BlendName(I)),T(BlendHint(I)),FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this,&SPanelTools::SetFringeMode,I)));
        return Menu.MakeWidget();
    }
    float Read(FName Param,int32 Channel) const
    {
        float V=0;
        if (auto* MI=Edited(Param))
        {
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

    static float RevealStrength(int Type,int Preset){
        static constexpr float Looks[3][6]={
            {.16f,.32f,.24f,.12f,.22f,.04f},
            {.30f,.65f,.55f,.35f,.50f,.10f},
            {.50f,.88f,.76f,.60f,.78f,.24f}};
        return Looks[Preset][Type-3];
    }
    void SetFeatureType(int Type){
        auto* Mat=Current();
        if(!Mat || GEditor->PlayWorld)return;
        FScopedTransaction Tx(T(TEXT("Set facial feature")));
        Mat->Modify();
        auto Set=[Mat](FName K,float V){Mat->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(K),V);};
        const float OldFeatureType=Read(TEXT("BrowRole"),-1);
        if(OldFeatureType==Type)return;
        Set(TEXT("BrowRole"),Type);
        if(Type>=3){
            Set(TEXT("BrowOpacity"),RevealStrength(Type,1));
            if(OldFeatureType<1.5f){
                Set(TEXT("BrowSource"),2);
                Set(TEXT("BrowDistance"),.12f);
            }
        }else if(Type==1)Set(TEXT("BrowOpacity"),1);
        Mat->PostEditChange();
        if(Inner.IsValid())Inner->Refresh();
        GEditor->RedrawLevelEditingViewports();
    }
    void FeaturePreset(int Preset){
        if(GEditor->PlayWorld)return;
        FScopedTransaction Tx(T(TEXT("Apply hair transparency preset")));
        TSet<UMaterialInstanceConstant*> Done;
        for(const auto& Choice:Choices()){
            auto* Part=Choice.Part.Get();
            auto* Mat=Part?Cast<UMaterialInstanceConstant>(Part->GetMaterial(Choice.Index)):nullptr;
            float Role=0;
            if(!Mat || Done.Contains(Mat) || !Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("BrowRole")),Role))continue;
            int Type=FMath::RoundToInt(Role);
            if(Type<3 || Type>8)continue;
            Done.Add(Mat);
            Mat->Modify();
            Mat->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BrowOpacity")),RevealStrength(Type,Preset));
            Mat->PostEditChange();
        }
        if(Inner.IsValid())Inner->Refresh();
        Status=FString::Printf(TEXT("Updated %d assigned eye and brow materials. Select the character root to include attached parts."),Done.Num());
        GEditor->RedrawLevelEditingViewports();
    }
    bool LiveSkin=true;
    void SyncFaceEdit(UMaterialInstanceConstant* MI){
        if(!LiveSkin || !MI || MI!=Current() || !IsBody() || !GEditor || GEditor->PlayWorld)return;
        auto* Root=Target.Get();
        if(!Root || Root->GetWorld()!=GEditor->GetEditorWorldContext().World())return;
        TArray<AActor*> Actors;
        Root->GetAttachedActors(Actors,true,true);
        Actors.Add(Root);
        FVRLBatch Job;
        TArray<UMeshComponent*> Parts;
        for(auto* Actor:Actors)if(IsValid(Actor)){
            Job.Groups.Add(Actor,Root);
            TInlineComponentArray<UMeshComponent*> Meshes(Actor);
            for(auto* Part:Meshes)if(ModelPart(Part))Parts.Add(Part);
        }
        Job.SyncParts(Parts,false,MI);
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
        if(FVRLBatch::SharedScalar(Param) || FVRLBatch::LinkedColor(Param))SyncFaceEdit(MI);
        GEditor->RedrawLevelEditingViewports();
    }

    bool CoolStyle()const{return Read(TEXT("MaterialStyle"),-1)>.5f;}
    int32 CullModeIndex()const{
        if(Read(TEXT("VRLFrontCull"),-1)>.5f)return 1;
        return Current() && Current()->IsTwoSided()?0:2;
    }
    bool ClipsAlpha()const{
        return Current() && Current()->GetBlendMode()==BLEND_Masked && Read(TEXT("VRLFrontCull"),-1)!=1.f;
    }
    bool CanMask()const{
        auto* M=Current();
        return M && (M->GetBlendMode()==BLEND_Opaque || M->GetBlendMode()==BLEND_Masked);
    }
    float AlphaCutoff()const{
        auto* M=Current();
        return M && (M->GetBlendMode()==BLEND_Masked || M->BasePropertyOverrides.bOverride_OpacityMaskClipValue)
            ? M->GetOpacityMaskClipValue() : .5f;
    }
    void SetSurfaceFlags(int32 Cull,bool Clip,float Cutoff){
        if(!CanMask())return;
        auto* M=Current();
        FScopedTransaction Tx(T(TEXT("Change Toon surface settings")));
        M->Modify();
        auto& P=M->BasePropertyOverrides;
        P.bOverride_TwoSided=true;P.TwoSided=Cull!=2;
        P.bOverride_BlendMode=true;P.BlendMode=Clip || Cull==1?BLEND_Masked:BLEND_Opaque;
        P.bOverride_OpacityMaskClipValue=true;
        P.OpacityMaskClipValue=FMath::Clamp(Cutoff,0.f,1.f);
        M->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("VRLFrontCull")),Cull==1?(Clip?2.f:1.f):0.f);
        M->PostEditChange();GEditor->RedrawLevelEditingViewports();
    }
    static const TCHAR* CullLabel(int32 I){
        static const TCHAR* Modes[]={TEXT("Off"),TEXT("Front"),TEXT("Back")};
        return Modes[I];
    }
    TSharedRef<SWidget> SurfaceMenu(bool Cull){
        FMenuBuilder Menu(true,nullptr);
        for(int32 I=0;I<(Cull?3:2);++I){
            Menu.AddMenuEntry(T(Cull?CullLabel(I):(I?TEXT("Cool / Warm"):TEXT("Toon"))),FText(),FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this,&SPanelTools::ChooseSurface,Cull,I)));
        }
        return Menu.MakeWidget();
    }
    void ChooseSurface(bool Cull,int32 I){
        if(!Current())return;
        if(Cull)SetSurfaceFlags(I,ClipsAlpha(),AlphaCutoff());
        else Write(TEXT("MaterialStyle"),-1,float(I));
    }
    void SetBaseTexture(const FAssetData& Asset){
        auto* M=Current();
        if(!M)return;
        auto* Tex=Asset.IsValid()?Cast<UTexture2D>(Asset.GetAsset()):LoadObject<UTexture2D>(nullptr,TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        if(!Tex || !Tex->SRGB || Tex->VirtualTextureStreaming){
            Status=TEXT("Choose a non-virtual sRGB Texture2D for Base texture.");return;
        }
        FScopedTransaction Tx(T(TEXT("Change Toon base texture")));
        M->Modify();M->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Albedo")),Tex);
        M->PostEditChange();GEditor->RedrawLevelEditingViewports();Status.Empty();
    }
#if WITH_DEV_AUTOMATION_TESTS
    void SampleAtlasForTest()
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
#endif
    void EyePreview(int32 Mode)
    {
        if(!IsBody()) {Status=TEXT("Choose the Body Skin slot on the head.");return;}
        Preview(Mode);
        Status=Mode?TEXT("Preview only. Hide the separate eye mesh to inspect the full shadow."):TEXT("");
    }

    // Manual calibration is stored in the head frame. Markers never become runtime dependencies.
    TWeakObjectPtr<UPrimitiveComponent> AnchorMesh;
    TWeakObjectPtr<AActor> Markers[3];
    FName Anchors[3];
    void SyncAnchors(){
        if(AnchorMesh==Mesh)return;
        AnchorMesh=Mesh;
        for(auto& Marker:Markers)Marker.Reset();
        auto* Frame=FaceFrame();
        auto* Sk=Cast<USkeletalMeshComponent>(Mesh.Get());
        auto Names=UVRLFaceFrame::AnchorNames(Sk);
        auto Suggest=[&](FName Existing,FName Role){
            return Sk && !Existing.IsNone() && Sk->DoesSocketExist(Existing)?Existing:UVRLFaceFrame::FindAnchor(Names,Role);
        };
        Anchors[0]=Suggest(Frame?Frame->HeadBone:NAME_None,TEXT("Head"));
        Anchors[1]=Suggest(Frame?Frame->LeftEye:NAME_None,TEXT("LeftEye"));
        Anchors[2]=Suggest(Frame?Frame->RightEye:NAME_None,TEXT("RightEye"));
    }
    TSharedRef<SWidget> AnchorMenu(int I){
        SyncAnchors();
        FMenuBuilder Menu(true,nullptr);
        if(auto* M=Cast<USkeletalMeshComponent>(Mesh.Get())){
            auto Names=M->GetAllSocketNames();
            TArray<FName> Bones;M->GetBoneNames(Bones);
            for(auto B:Bones)Names.AddUnique(B);
            for(FName K:Names)Menu.AddMenuEntry(T(K.ToString()),FText(),FSlateIcon(),
                FUIAction(FExecuteAction::CreateSPLambda(this,[this,I,K](){Anchors[I]=K;if(I>0)Markers[I].Reset();})));
        }
        return Menu.MakeWidget();
    }
    bool SocketCenters(USkeletalMeshComponent* M,FVector& A,FVector& B){
        auto* Data=M->GetSkeletalMeshRenderData();
        // Pose followers keep their component-space transforms on the leader.
        auto* PoseSource=M->LeaderPoseComponent.IsValid()?M->LeaderPoseComponent.Get():M;
        if(!Data || Data->LODRenderData.IsEmpty() || PoseSource->GetComponentSpaceTransforms().IsEmpty())return false;
        auto& L=Data->LODRenderData[0];
        auto* IB=L.MultiSizeIndexContainer.GetIndexBuffer();
        auto* Weights=M->GetSkinWeightBuffer(0);
        auto& UVs=L.StaticVertexBuffers.StaticMeshVertexBuffer;
        if(!IB || !Weights || !Weights->GetDataVertexBuffer()->GetWeightData() || !UVs.GetNumTexCoords() ||
            !UVs.GetTexCoordData() || !L.StaticVertexBuffers.PositionVertexBuffer.GetVertexData())return false;
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> P;
        M->GetCurrentRefToLocalMatrices(Matrices,0);
        if(Matrices.IsEmpty())return false;
        USkinnedMeshComponent::ComputeSkinnedPositions(M,P,Matrices,L,*Weights);
        TSet<int32> Used;
        FVector Sum[2]={FVector::ZeroVector,FVector::ZeroVector};int N[2]={};
        float Region[2][4];
        for(int I=0;I<2;I++)for(int K=0;K<4;K++){
            FName Key(*FString::Printf(TEXT("Socket%c%c"),I?'B':'A',TEXT("UVWH")[K]));
            Region[I][K]=Read(Key,-1);
        }
        for(auto& S:L.RenderSections)if(M->GetMaterial(S.MaterialIndex)==Current()){
            for(uint32 J=0;J<S.NumTriangles*3;J++){
                int Id=IB->Get(S.BaseIndex+J);
                if(Used.Contains(Id) || !P.IsValidIndex(Id) || uint32(Id)>=UVs.GetNumVertices())continue;
                Used.Add(Id);
                auto Q=UVs.GetVertexUV(Id,0);
                for(int I=0;I<2;I++){
                    auto* R=Region[I];
                    float X=FMath::Abs(Q.X-FMath::FloorToFloat(Q.X)-R[0]),Y=FMath::Abs(Q.Y-FMath::FloorToFloat(Q.Y)-R[1]);
                    if(X<R[2] && Y<R[3] && X*R[3]+Y*R[2]<1.54f*R[2]*R[3]){Sum[I]+=FVector(P[Id]);++N[I];}
                }
            }
        }
        if(N[0]<3 || N[1]<3)return false;
        A=M->GetComponentTransform().TransformPosition(Sum[0]/N[0]);
        B=M->GetComponentTransform().TransformPosition(Sum[1]/N[1]);
        return true;
    }
    // Read the exact eye frame used by BodySkin.ush, including manual anchors and FlipForward.
    FString FitProjection(UVRLFaceFrame* Frame,SVRLFaceCurve* CurveEditor=nullptr,bool* Built=nullptr){
        auto* M=Cast<USkeletalMeshComponent>(Mesh.Get());
        auto* MI=Current();
        const FString Fail=TEXT("Could not measure face. Existing projection kept. Check the face slot, anchors and LOD 0 skin weights.");
        if(!Frame || !M || !MI || !IsBody() || Frame->Target!=M || !Frame->Refresh())return Fail;
        const auto& D=M->GetCustomPrimitiveData().Data;
        if(D.Num()<24)return Fail;
        auto Axis=[&](int I){return FVector(D[I],D[I+1],D[I+2]);};
        const FVector Eye=M->Bounds.Origin+Axis(12),R=Axis(16).GetSafeNormal(),F=Axis(20).GetSafeNormal();
        const FVector Up=FVector::CrossProduct(F,R);
        const double Span=Axis(16).Size();
        if(Span<.001 || Up.IsNearlyZero() || Eye.ContainsNaN())return Fail;
        auto* Data=M->GetSkeletalMeshRenderData();
        // Pose followers keep their component-space transforms on the leader.
        auto* PoseSource=M->LeaderPoseComponent.IsValid()?M->LeaderPoseComponent.Get():M;
        if(!Data || Data->LODRenderData.IsEmpty() || PoseSource->GetComponentSpaceTransforms().IsEmpty())return Fail;
        auto& L=Data->LODRenderData[0];
        auto* W=M->GetSkinWeightBuffer(0);
        if(!W || !W->GetDataVertexBuffer()->GetWeightData() || !L.StaticVertexBuffers.PositionVertexBuffer.GetVertexData())return Fail;
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> P;
        M->GetCurrentRefToLocalMatrices(Matrices,0);
        if(Matrices.IsEmpty())return Fail;
        USkinnedMeshComponent::ComputeSkinnedPositions(M,P,Matrices,L,*W);
        const FName Head=M->GetBoneIndex(Frame->HeadBone)!=INDEX_NONE ? Frame->HeadBone : M->GetSocketBoneName(Frame->HeadBone);
        const int32 Root=M->GetBoneIndex(Head);
        const double Pivot=FVector::DotProduct(M->GetSocketLocation(Frame->HeadBone)-Eye,F)/Span;
        TArray<float> X,Y,Z;
        TMap<uint32,FVector3f> Points;
        for(const auto& S:L.RenderSections){
            if(S.MaterialIndex!=Slot || S.bDisabled || !S.NumTriangles)continue;
            TSet<int32> HeadBones;
            for(int32 Bone:S.BoneMap)
                if(Bone==Root || M->BoneIsChildOf(M->GetBoneName(Bone),Head))HeadBones.Add(Bone);
            for(uint32 I=S.BaseVertexIndex;I<S.BaseVertexIndex+S.NumVertices;++I){
                if(!P.IsValidIndex(I) || I>=W->GetNumVertices())return Fail;
                const FVector Delta=(M->GetComponentTransform().TransformPosition(FVector(P[I]))-Eye)/Span;
                if(Delta.ContainsNaN())continue;
                const float U=Delta|R,V=Delta|Up,Depth=Delta|F;
                if(FMath::Abs(U)>5 || FMath::Abs(V)>5 || Depth<FMath::Clamp(Pivot-.2,-3.,-.55))continue;
                if(Root!=INDEX_NONE){
                    uint32 Total=0,Influence=0;
                    for(uint32 J=0;J<W->GetMaxBoneInfluences();++J){
                        uint32 Weight=W->GetBoneWeight(I,J);
                        if(!Weight)continue;
                        int32 K=W->GetBoneIndex(I,J);
                        Total+=Weight;
                        if(S.BoneMap.IsValidIndex(K) && HeadBones.Contains(S.BoneMap[K]))Influence+=Weight;
                    }
                    if(!Total || Influence*2<Total)continue;
                }
                X.Add(U);Y.Add(V);Z.Add(Depth);
                if(CurveEditor)Points.Add(I,FVector3f(U,V,Depth));
            }
        }
        if(X.Num()<24)return Fail;
        X.Sort();Y.Sort();Z.Sort();
        // Trim isolated outliers and reserve the shader's outer 7% feather on each side.
        const int32 Lo=X.Num()/100,Hi=X.Num()-1-Lo;
        if(X[Lo]>-.35f || X[Hi]<.35f || Y[Lo]>-.25f || Y[Hi]<.12f)return Fail;
        const float Width=(X[Hi]-X[Lo])/.80f,Height=(Y[Hi]-Y[Lo])/.80f;
        const float SX=(X[Hi]+X[Lo])*.5f,SY=(Y[Hi]+Y[Lo])*.5f;
        if(CurveEditor){
            auto* IB=L.MultiSizeIndexContainer.GetIndexBuffer();
            if(!IB)return Fail;
            FVRLFaceProfile Profile((X[Hi]-X[Lo])*.5f,Y[Lo]);
            for(const auto& S:L.RenderSections){
                if(S.MaterialIndex!=Slot || S.bDisabled)continue;
                for(uint32 J=S.BaseIndex;J<S.BaseIndex+S.NumTriangles*3;J+=3){
                    auto* A=Points.Find(IB->Get(J));
                    auto* B=Points.Find(IB->Get(J+1));
                    auto* C=Points.Find(IB->Get(J+2));
                    if(A && B && C)Profile.Triangle(*A,*B,*C);
                }
            }
            FVRLFaceBoundary Proposed;
            if(!Profile.Build(Read(TEXT("FaceWidth"),-1),Read(TEXT("FaceHeight"),-1),
                    Read(TEXT("FaceShiftX"),-1),Read(TEXT("FaceShiftY"),-1),Proposed))
                return TEXT("Curve unchanged. Refit the projection and check that the selected slot covers the nose and cheeks.");
            Proposed.Smoothness=CurveEditor->Curve.Smoothness;
            CurveEditor->Replace(Proposed);
            if(Built)*Built=true;
            return TEXT("Anatomical curve ready. Edit the points or use Undo Edit. Generate and assign Face SDF to apply.");
        }
        // Full depth weight begins at FaceDepth - 0.12 * FaceWidth.
        const float Depth=FMath::Clamp(Z[Lo]+Width*.1f,-3.f,0.f);
        if(Width>14 || Height>14 || FMath::Abs(SX)>3 || FMath::Abs(SY)>3)return Fail;
        MI->Modify();
        auto Set=[&](const TCHAR* Key,float Value){MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(Key),Value);};
        Set(TEXT("FaceWidth"),Width);Set(TEXT("FaceHeight"),Height);
        Set(TEXT("FaceShiftX"),SX);Set(TEXT("FaceShiftY"),SY);Set(TEXT("FaceDepth"),Depth);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        return FString::Printf(TEXT("Auto fit %.2f x %.2f eye spans from %d vertices. Check Face Coverage, then Save All."),Width,Height,X.Num());
    }
    void ManualFace(bool UV){
        SyncAnchors();
        auto* M=Cast<USkeletalMeshComponent>(Mesh.Get());
        if(!IsBody() || !M || !M->GetSkeletalMeshAsset() || GEditor->PlayWorld){Status=TEXT("Select a skeletal Body Skin slot in edit mode.");return;}
        if(!M->DoesSocketExist(Anchors[0])){Status=TEXT("Choose a valid head bone or socket.");return;}
        auto RootOf=[](AActor* Actor){
            while(Actor && Actor->GetAttachParentActor())Actor=Actor->GetAttachParentActor();
            return Actor;
        };
        for(int I=0;I<(UV?1:3);I++)if(auto* Marker=Markers[I].Get()){
            if(Marker->GetWorld()!=M->GetWorld() || RootOf(Marker)!=RootOf(M->GetOwner())){
                Status=TEXT("Attach all markers under the same scene root as the mesh.");return;
            }
        }
        FVector A,B;
        if(UV){
            if(!SocketCenters(M,A,B)){Status=TEXT("Set both Socket UV Regions on this material. Each needs at least three LOD 0 vertices.");return;}
        }else{
            for(int I=1;I<=2;I++){
                auto* Marker=Markers[I].Get();
                if(!Marker && !M->DoesSocketExist(Anchors[I])){Status=TEXT("Select both eye bones, sockets or marker actors.");return;}
                (I==1?A:B)=Marker?Marker->GetActorLocation():M->GetSocketLocation(Anchors[I]);
            }
        }
        FVector Up=Markers[0].IsValid()?Markers[0]->GetActorUpVector():M->GetUpVector();
        if(A.ContainsNaN() || B.ContainsNaN() || (A-B).Size()<.001 || FVector::CrossProduct((B-A).GetSafeNormal(),Up).IsNearlyZero()){
            Status=TEXT("Use distinct eye centers and a non-parallel up reference.");return;
        }
        auto H=M->GetSocketTransform(Anchors[0]);
        if(H.GetScale3D().GetAbsMin()<.00001){Status=TEXT("Invalid head scale.");return;}
        auto* Frame=FaceFrame();
        FScopedTransaction Tx(T(TEXT("Calibrate face from eye anchors")));
        if(!Frame){
            const auto& Data=M->GetCustomPrimitiveData().Data;
            for(int I=12;I<24;I++)if(Data.IsValidIndex(I) && Data[I]!=0){Status=TEXT("Custom primitive data 12-23 is occupied.");return;}
            auto* Owner=M->GetOwner();Owner->Modify();
            Frame=NewObject<UVRLFaceFrame>(Owner,NAME_None,RF_Transactional);
            Frame->Target=M;Owner->AddInstanceComponent(Frame);
        }
        Frame->Modify();
        Frame->HeadBone=Anchors[0];Frame->FlipForward=false;
        Frame->SetAnchors(A,B,Up);
        if(!Frame->IsRegistered())Frame->RegisterComponent();
        if(!Frame->Refresh()){Status=TEXT("Invalid head frame. Check anchors.");return;}
        auto* MI=Current();MI->Modify();
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceEnabled")),1);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceEnabled")),1.f);
        if(Read(TEXT("FaceWeight"),-1)<=0)MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceWeight")),1);
        MI->PostEditChange();GEditor->RedrawLevelEditingViewports();
        Status=FitProjection(Frame);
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
        {Status=TEXT("Choose a head and two distinct eye anchors, or use the two socket UV regions. Then calibrate manually.");return;}
        Current()->Modify();
        Current()->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceEnabled")),1.f);
        Current()->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceWeight")),1.f);
        Current()->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=FString::Printf(TEXT("Tracking %s | %s / %s. Save All to keep the binding."),*Frame->HeadBone.ToString(),*Frame->LeftEye.ToString(),*Frame->RightEye.ToString());
        Status+=TEXT(" | ");Status+=FitProjection(Frame);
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
    TWeakObjectPtr<UVRLFaceFrame> PendingFrame;
    TWeakObjectPtr<UMaterialInterface> PendingHair;
    UMaterialInterface* BangsMaterial() const
    {
        auto* Frame=FaceFrame();
        if(!Frame)return nullptr;
        return PendingFrame.Get()==Frame?PendingHair.Get():Frame->HairMaterial.Get();
    }
    TArray<FVRLHairPart> HairMatches(UMaterialInterface* Material)const
    {
        TArray<FVRLHairPart> Result;
        if(!Material || Material==Current())return Result;
        for(auto Choice:Choices()){
            auto* P=Cast<UMeshComponent>(Choice.Part.Get());
            if(!P || !(P->IsA<USkeletalMeshComponent>() || P->IsA<UStaticMeshComponent>()) ||
               P->GetMaterial(Choice.Index)!=Material || (P==Mesh.Get() && Choice.Index==Slot))continue;
            if(Result.IsEmpty() || Result.Last().Mesh.Get()!=P)Result.AddDefaulted_GetRef().Mesh=P;
            Result.Last().Slots.AddUnique(Choice.Index);
        }
        return Result;
    }
    TSharedRef<SWidget> HairMenu()
    {
        FMenuBuilder Menu(true,nullptr);
        TSet<UMaterialInterface*> Seen;
        for(auto Choice:Choices()){
            auto* P=Cast<UMeshComponent>(Choice.Part.Get());
            auto* Mat=P?P->GetMaterial(Choice.Index):nullptr;
            if(!Mat || Mat==Current() || Seen.Contains(Mat))continue;
            Seen.Add(Mat);
            float On=0;
            Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HairEnabled")),On);
            FString Name=SlotText(P,Choice.Index)+(On>.5f?TEXT(" (Hair Shading)"):TEXT(""));
            Menu.AddMenuEntry(T(Name),T(Mat->GetPathName()),FSlateIcon(),FUIAction(FExecuteAction::CreateSPLambda(this,
                [this,Weak=TWeakObjectPtr<UMaterialInterface>(Mat)](){PendingFrame=FaceFrame();PendingHair=Weak;})));
        }
        return Menu.MakeWidget();
    }
    FString HairList()const
    {
        auto Parts=HairMatches(BangsMaterial());
        if(Parts.IsEmpty())return TEXT("Choose the character root as Target model, select its face slot and choose a hair material.");
        FString Names;
        for(auto& P:Parts){
            auto* M=P.Mesh.Get();
            Names+=TEXT("\n")+M->GetOwner()->GetActorLabel()+TEXT(" / ")+M->GetName();
            for(int32 I:P.Slots)Names+=FString::Printf(TEXT(" [%d]"),I);
        }
        return FString::Printf(TEXT("Source meshes (%d):"),Parts.Num())+Names;
    }
    void BindDynamicHair(const TArray<FVRLHairPart>& Parts)
    {
        auto* Frame=FaceFrame();
        if(!Frame || GEditor->PlayWorld || !Frame->Refresh()){
            Status=TEXT("Pin the head and calibrate Body Skin first.");return;
        }
        if(!Parts.Num()){Status=TEXT("Select a bangs material first.");return;}
        auto* Caster=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLHairCaster.M_VRLHairCaster"));
        if(!Caster){Status=TEXT("Missing M_VRLHairCaster. Run build_hair_caster.py.");return;}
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
        if(!AssignedBangs() || Frame->HairParts!=Parts || Frame->HairMaterial!=BangsMaterial() || Frame->HairSlot!=Slot){
            if(!BakeBangs(Parts))return;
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
        Frame->HairSource=Parts[0].Mesh;
        Frame->HairParts=Parts;
        Frame->HairMaterial=BangsMaterial();
        Frame->CasterMaterial=Caster;
        Frame->DynamicHair=true;
        Frame->Refresh();
        Status=TEXT("Live hair bound. Save All. Enable Realtime and play the hair animation.");
    }
    bool BakeBangs(const TArray<FVRLHairPart>& Parts)
    {
        auto* Frame=FaceFrame();
        if(!Frame || GEditor->PlayWorld || !Frame->Refresh()){Status=TEXT("Pin the head, choose Body Skin and calibrate from eye bones first.");return false;}
        if(Parts.IsEmpty()){Status=TEXT("Choose a bangs material on the character root.");return false;}
        const auto D=Mesh->GetCustomPrimitiveData().Data;
        if(D.Num()<24) return false;
        const FVector Origin=Mesh->Bounds.Origin+FVector(D[12],D[13],D[14]);
        const FVector R(D[16],D[17],D[18]), F(D[20],D[21],D[22]);
        const FVector U=FVector::CrossProduct(F.GetSafeNormal(),R);
        constexpr int N=512;
        TArray<FColor> Pixels;
        Pixels.Init(FColor::Black,N*N);
        int Count=0;
        for(const auto& Part:Parts){
            auto* Source=Part.Mesh.Get();
            if(!Source || !Source->IsRegistered())continue;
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
                    auto& Sections=Render->LODRenderData[0].RenderSections;
                    const auto* Info=Sk->GetSkeletalMeshAsset()->GetLODInfo(0);
                    if(IB)for(int32 J=0;J<Sections.Num();++J){
                        const auto& Sec=Sections[J];
                        int32 Mat=Sec.MaterialIndex;
                        if(Info && Info->LODMaterialMap.IsValidIndex(J) && Info->LODMaterialMap[J]!=INDEX_NONE)Mat=Info->LODMaterialMap[J];
                        if(!Part.Slots.Contains(Mat) || Sec.bDisabled)continue;
                        for(uint32 I=Sec.BaseIndex;I<Sec.BaseIndex+3*Sec.NumTriangles;I+=3){
                        int A=IB->Get(I),B=IB->Get(I+1),C=IB->Get(I+2);
                        if(V.IsValidIndex(A)&&V.IsValidIndex(B)&&V.IsValidIndex(C))
                            Triangle(Project(FVector(V[A].Position)),Project(FVector(V[B].Position)),Project(FVector(V[C].Position)));
                        }
                    }
                }
            }else if(auto* Sm=Cast<UStaticMeshComponent>(Source);Sm && Sm->GetStaticMesh() && Sm->GetStaticMesh()->GetRenderData() && Sm->GetStaticMesh()->GetRenderData()->LODResources.Num()){
                auto& LOD=Sm->GetStaticMesh()->GetRenderData()->LODResources[0];
                auto P=[&](int I){return Project(FVector(LOD.VertexBuffers.PositionVertexBuffer.VertexPosition(LOD.IndexBuffer.GetIndex(I))));};
                for(const auto& Sec:LOD.Sections)if(Part.Slots.Contains(Sec.MaterialIndex))
                    for(uint32 I=Sec.FirstIndex;I<Sec.FirstIndex+Sec.NumTriangles*3;I+=3) Triangle(P(I),P(I+1),P(I+2));
            }
        }
        if(!Count){Status=TEXT("Empty mask. Check the hair geometry, neutral pose and face direction.");return false;}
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
        Frame->Modify();
        Frame->DynamicHair=false;
        Frame->Refresh();
        Frame->HairParts=Parts;
        Frame->HairMaterial=BangsMaterial();
        Frame->HairSource=Parts[0].Mesh;
        Frame->HairSlot=Slot;
        Frame->CasterMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLHairCaster.M_VRLHairCaster"));
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FringeMap")),Mask);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FringeEnabled")),1);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=FString::Printf(TEXT("Baked %d meshes to %s. Save All to keep it."),Parts.Num(),*Path);
        return true;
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
    void ClothPreset(int32 Index)
    {
        auto* MI=Current();
        if(!MI || Read(TEXT("HairEnabled"),-1)>.5f || Read(TEXT("ClothEnabled"),-1)<.5f)return;
        static const float Fabrics[][4]={
            {.22f,.065f,.85f,.05f}, {.32f,.68f,.36f,.96f}, {.95f,.035f,.95f,0.f}
        };
        if(Index<0 || Index>=UE_ARRAY_COUNT(Fabrics))return;
        const TCHAR* Keys[]={TEXT("ClothSheen"),TEXT("ClothGloss"),TEXT("ClothRoughness"),TEXT("ClothStretch")};
        FScopedTransaction Tx(T(TEXT("Apply fabric preset")));
        MI->Modify();
        for(int32 K=0;K<4;K++)MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(Keys[K]),Fabrics[Index][K]);
        MI->PostEditChange();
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

    void OpenRegionPicker(bool Eye){
        auto* MI=Current();
        if(!MI || !Mesh.IsValid() || (Eye && !IsBody())){
            Status=Eye?TEXT("Select a Body Skin slot for socket UVs."):TEXT("Select a Toon material slot first.");return;
        }
        auto Canvas=SNew(SVRLRegionPicker);
        Canvas->Init(MI,Target.Get(),Eye);
        auto Window=SNew(SWindow).Title(T(FString(TEXT("UV Region Picker / "))+MI->GetName())).ClientSize(FVector2D(680,740));
        auto Tools=SNew(SHorizontalBox);
        for(int32 I=0;I<9;I++){
            const TCHAR* Names[]={TEXT("Region A"),TEXT("Region B"),TEXT("Box"),TEXT("Island"),TEXT("Texture"),TEXT("UVs"),TEXT("Fit"),TEXT("Frame region"),TEXT("Clear")};
            Tools->AddSlot().AutoWidth()[SNew(SButton).Text(T(Names[I]))
                .ButtonColorAndOpacity_Lambda([Canvas,I](){return Canvas->Active(I)?FSlateColor(FLinearColor(.15f,.4f,.72f)):FSlateColor(FLinearColor::White);})
                .OnClicked_Lambda([Canvas,I](){Canvas->Tool(I);return FReply::Handled();})];
        }
        Window->SetContent(SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(4)[SNew(STextBlock).Text(T(FString(Eye?TEXT("Eye Socket Lighting / "):TEXT("Hair Transparency / "))+MI->GetName()))]
            +SVerticalBox::Slot().AutoHeight().Padding(4)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(Canvas,&SVRLRegionPicker::Menu)
                    .ButtonContent()[SNew(STextBlock).Text(Canvas,&SVRLRegionPicker::FilterLabel)]]
                +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Refresh"))).OnClicked_Lambda([Canvas](){Canvas->Refresh();return FReply::Handled();})]]
            +SVerticalBox::Slot().AutoHeight().Padding(4)[Tools]
            +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(T(TEXT("Drag a box or click an island. Scroll to zoom. Right-drag to pan. Shared UVs affect all matching pixels.")))]
            +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([Canvas](){return Canvas->Coverage();})]
            +SVerticalBox::Slot().FillHeight(1)[Canvas]);
        FSlateApplication::Get().AddWindow(Window);
    }
    UTexture2D* FaceTexture() const{
        UTexture* Tex=nullptr;
        if(IsBody())Current()->GetTextureParameterValue(FMaterialParameterInfo(TEXT("ProjectedSDF")),Tex);
        return Cast<UTexture2D>(Tex);
    }
    void LinkMouth(UVRLFaceFrame* Link){
        FVRLFaceBoundary Boundary;
        if(Boundary.Load(FaceTexture())){
            Link->LipCenter=Boundary.Detail.Height;
            Link->LipSpan=Boundary.Detail.Width;
        }
        const int Count=Link->DetectMouth();
        Link->Refresh();
        Status=FString::Printf(TEXT("%d mouth shapes detected. Use an animated face or Debug Mouth Preview."),Count);
    }
    void PreviewSpeech(){
        auto* Link=FaceFrame();
        if(!Link || GEditor->PlayWorld || !Link->DynamicFacialSDF)return;
        Link->DetectMouth();
        FName Name=Link->PreviewMouthName();
        if(Name.IsNone()){Status=TEXT("No supported mouth morph found.");return;}
        TWeakObjectPtr<USkeletalMeshComponent> Part=Link->Target;
        const bool Had=Part->GetMorphTargetCurves().Contains(Name);
        const float Old=Part->GetMorphTarget(Name);
        Status=TEXT("Preview: ")+Name.ToString();
        TWeakObjectPtr<UVRLFaceFrame> Frame=Link;
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Frame,Part,Name,Had,Old,Start=FPlatformTime::Seconds(),Last=Old](float)mutable{
            if(!Frame.IsValid() || !Part.IsValid() || Frame->Target!=Part.Get() || !FMath::IsNearlyEqual(Part->GetMorphTarget(Name),Last))return false;
            const float T=FMath::Min(1.f,float(FPlatformTime::Seconds()-Start)*.5f);
            Last=T>=1?Old:FMath::Lerp(Old,1.f,FMath::Sin(PI*T));
            Frame->PreviewMouthWeight(Name,Last,T>=1 && !Had);
            if(GEditor)GEditor->RedrawLevelEditingViewports();
            return T<1;
        }));
    }
    void AssignFaceSDF(UTexture2D* Tex){
        if(!IsBody()){Status=TEXT("Select a Body Skin material instance first.");return;}
        if(!Tex)Tex=LoadObject<UTexture2D>(nullptr,TEXT("/VRLStylized/Core/T_VRLFaceSDF.T_VRLFaceSDF"));
        if(!Tex || Tex->SRGB || Tex->VirtualTextureStreaming || MaterialExpressionUtils::GetSamplerTypeForTexture(Tex)!=SAMPLERTYPE_LinearColor){
            Status=TEXT("Use a linear color texture with sRGB and virtual streaming off.");return;
        }
        auto* MI=Current();
        FScopedTransaction Tx(T(TEXT("Assign Face SDF")));
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ProjectedSDF")),Tex);
        if(Read(TEXT("FaceWeight"),-1)<=0)MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceWeight")),1.f);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        if(auto* Link=FaceFrame();Link && Link->DynamicFacialSDF){Link->Modify();LinkMouth(Link);}
        Status=TEXT("Assigned ")+Tex->GetPathName()+TEXT(". Save All to keep changes.");
    }
    void GenerateFaceSDF(const FVRLFaceBoundary& Boundary){
        if(!IsBody()){Status=TEXT("Select the head's Body Skin slot first.");return;}
        FString Path,Name;
        FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/FaceSDF/T_FaceSDF"),TEXT(""),Path,Name);
        auto* Tex=NewObject<UTexture2D>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
        Boundary.Bake(Tex);
        FAssetRegistryModule::AssetCreated(Tex);
        AssignFaceSDF(Tex);
    }
    UTexture2D* RampTexture() const {
        UTexture* Tex=nullptr;
        if(auto* MI=Current();MI && Read(TEXT("RampAssigned"),-1)>.5f)
            MI->GetTextureParameterValue(FMaterialParameterInfo(TEXT("RampMap")),Tex);
        return Cast<UTexture2D>(Tex);
    }
    void AssignRamp(UTexture2D* Tex){
        auto* MI=Current();
        if(!MI){Status=TEXT("Select a Toon material slot first.");return;}
        if(Tex && (!Tex->SRGB || Tex->CompressionSettings==TC_Normalmap || Tex->VirtualTextureStreaming)){
            Status=TEXT("Use a non-virtual sRGB color texture for the ramp.");return;
        }
        if(Tex && Tex==RampTexture())return;
        FScopedTransaction Tx(T(TEXT("Assign Toon ramp")));
        MI->Modify();
        UTexture2D* Map=Tex?Tex:LoadObject<UTexture2D>(nullptr,TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("RampMap")),Map);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("RampAssigned")),Tex?1.f:0.f);
        MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("RampStrength")),Tex?1.f:0.f);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        SyncFaceEdit(MI);
        Status=Tex?TEXT("Ramp assigned. Save All to keep the material assignment."):TEXT("Ramp cleared.");
    }
    UTexture2D* NewRamp(bool Copy){
        if(!Current()){Status=TEXT("Select a Toon material slot first.");return nullptr;}
        auto* Source=Copy?SVRLRampStrip::OwnerOf(RampTexture()):nullptr;
        if(Copy && !Source)return nullptr;
        FString Path,Name;
        FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/Ramps/T_ToonRamp"),TEXT(""),Path,Name);
        auto* Tex=NewObject<UTexture2D>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
        auto* R=NewObject<UVRLToonRamp>(Tex,NAME_None,RF_Transactional);
        Tex->AddAssetUserData(R);
        R->Init(Source);
        FAssetRegistryModule::AssetCreated(Tex);
        AssignRamp(Tex);
        Status=TEXT("Created ")+Path+TEXT(". Save All to keep the ramp and material.");
        return Tex;
    }
    void SaveRamp(){
        if(auto* Tex=RampTexture();SVRLRampStrip::OwnerOf(Tex)){
            TArray<UPackage*> Packages={Tex->GetOutermost()};
            Status=UEditorLoadingAndSavingUtils::SavePackages(Packages,false)?TEXT("Saved ramp. Save All to keep material changes."):TEXT("Could not save ramp. See Output Log.");
        }
    }
    void CreateArtMask(FName Key){
        auto* MI=Current();
        if(!MI){Status=TEXT("Choose a Toon slot first.");return;}
        const bool Paint=Key==TEXT("PaintMap");
        const uint8 Value=Paint && Read(TEXT("PaintMode"),-1)>1.5f ? 128:255;
        constexpr int32 N=1024;
        TArray<FColor> Pixels;
        Pixels.Init(FColor(Value,Value,Value,255),N*N);
        TArray64<uint8> Bytes;
        FImageUtils::PNGCompressImageArray(N,N,MakeArrayView(Pixels),Bytes);
        const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("SourceArt/VRL"));
        IFileManager::Get().MakeDirectory(*Folder,true);
        const FString Stem=Paint?TEXT("T_ShadowMask"):Key==TEXT("SkinMask")?TEXT("T_SkinMask"):TEXT("T_NormalEditMask");
        FString Path,Name,File;
        for(int32 I=0;I<10000;++I){
            const FString Suffix=I?FString::Printf(TEXT("_%d"),I):FString();
            FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/Masks/")+Stem,Suffix,Path,Name);
            File=Folder/(Name+TEXT(".png"));
            if(!IFileManager::Get().FileExists(*File)) break;
        }
        if(Bytes.IsEmpty() || !FFileHelper::SaveArrayToFile(Bytes,*File,&IFileManager::Get(),FILEWRITE_NoReplaceExisting)){
            Status=TEXT("Could not create the PNG in SourceArt/VRL.");return;
        }
        auto* Mask=NewObject<UTexture2D>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
        Mask->Source.Init(N,N,1,1,TSF_BGRA8,reinterpret_cast<uint8*>(Pixels.GetData()));
        Mask->SRGB=false;
        Mask->CompressionSettings=TC_VectorDisplacementmap;
        Mask->AddressX=Mask->AddressY=TA_Wrap;
        if(!Mask->AssetImportData) Mask->AssetImportData=NewObject<UAssetImportData>(Mask);
        Mask->AssetImportData->Update(File);
        Mask->PostEditChange();
        FAssetRegistryModule::AssetCreated(Mask);
        Mask->MarkPackageDirty();
        FScopedTransaction Tx(T(TEXT("Assign linear mask")));
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(Key),Mask);
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Created ")+File+TEXT(". Paint the PNG and reimport the texture. Save All to keep changes.");
    }

    void FitNormals(UPrimitiveComponent* Part){
        auto* MI=Current();
        if(!MI || !IsValid(Part))return;
        const auto Bounds=Part->CalcBounds(FTransform::Identity);
        if(Bounds.BoxExtent.IsNearlyZero()){Status=TEXT("Mesh bounds are empty.");return;}
        const auto Center=Bounds.Origin;
        const auto Radius=Bounds.BoxExtent.ComponentMax(FVector(.01));
        FScopedTransaction Tx(T(TEXT("Fit shading normals to mesh")));
        MI->Modify();
        MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("EditCenter")),FLinearColor(Center.X,Center.Y,Center.Z,1));
        MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("EditRadii")),FLinearColor(Radius.X,Radius.Y,Radius.Z,1));
        MI->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Status=TEXT("Fitted to ")+Part->GetOwner()->GetActorLabel()+TEXT(" in local centimeters.");
    }

    TSharedRef<SWidget> NormalFitMenu(){
        FMenuBuilder Menu(true,nullptr);
        TArray<AActor*> Actors;
        if(Target.IsValid()){
            Target->GetAttachedActors(Actors,true,true);
            Actors.Insert(Target.Get(),0);
        }
        auto* MI=Current();
        for(auto* A:Actors){
            if(!MI || !IsValid(A))continue;
            TInlineComponentArray<UMeshComponent*> Parts(A);
            for(auto* Part:Parts){
                if(!Part || !Part->GetMaterials().Contains(MI))continue;
                TWeakObjectPtr<UPrimitiveComponent> Ref=Part;
                Menu.AddMenuEntry(T(A->GetActorLabel()+TEXT(" / ")+Part->GetName()),FText::GetEmpty(),FSlateIcon(),
                    FUIAction(FExecuteAction::CreateSP(this,&SPanelTools::FitFromMenu,Ref)));
            }
        }
        return Menu.MakeWidget();
    }
    void FitFromMenu(TWeakObjectPtr<UPrimitiveComponent> Ref){FitNormals(Ref.Get());}

    void AssignSurfaceTexture(const FString& Sample,FName Key=TEXT("MatCapMap"),UTexture2D* Picked=nullptr)
    {
        auto* MI=Current();
        if(!MI){Status=TEXT("Choose a Toon material slot first.");return;}
        UTexture2D* Tex=nullptr;
        const bool Mask=Key!=TEXT("MatCapMap");
        if(Picked) Tex=Picked;
        else if(!Sample.IsEmpty()){
            const FString Name=Mask?TEXT("T_HairWhite"):FString(TEXT("T_MatCap"))+Sample;
            Tex=LoadObject<UTexture2D>(nullptr,*(TEXT("/VRLStylized/Core/")+Name+TEXT(".")+Name));
        }else{
            TArray<FAssetData> Assets;
            FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().GetSelectedAssets(Assets);
            if(Assets.Num()==1) Tex=Cast<UTexture2D>(Assets[0].GetAsset());
        }
        if(!Tex){Status=Sample.IsEmpty()?TEXT("Select one Texture2D in the Content Browser."):TEXT("Run the MatCap material upgrade to install presets.");return;}
        if(Tex->CompressionSettings==TC_Normalmap || (Mask && Key!=TEXT("GlowMap") && Tex->SRGB)){
            Status=TEXT("Use a color texture for MatCap or a linear mask with sRGB off.");return;
        }
        FScopedTransaction Tx(T(TEXT("Assign Toon texture")));
        MI->Modify();
        MI->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(Key),Tex);
        if(Key==TEXT("FeatureMask")) MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FeatureMaskSet")),Sample.IsEmpty()?1.f:0.f);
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
            Tex=LoadObject<UTexture2D>(nullptr,Flow?TEXT("/VRLStylized/Core/T_HairNeutral.T_HairNeutral"):TEXT("/VRLStylized/Core/T_HairWhite.T_HairWhite"));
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
    TWeakObjectPtr<AActor> ScanTarget;
    bool Pinned=false, Favorites=false;
    FString Query;
    TSharedPtr<SSearchBox> Search;
    TSharedPtr<SScrollBox> Scroll;
    TWeakObjectPtr<UPrimitiveComponent> DebugMesh;
    float Previous=0;
    struct FDebugChoice { const TCHAR* Name; const TCHAR* Hint; };
    inline static constexpr FDebugChoice Views[]={
        {TEXT("Final"),TEXT("Preview all VRL Toon surfaces in the editor and Play in Editor without editing materials.")},
        {TEXT("Base Color"),TEXT("Base texture multiplied by its tint, before lighting and color simplification.")},
        {TEXT("World Normal"),TEXT("Edited world normals mapped to RGB. Look for abrupt color changes along seams.")},
        {TEXT("Shadow"),TEXT("Main light band after painted and face adjustments. White is lit. Black is shadow.")},
        {TEXT("Face SDF"),TEXT("Directional face lighting inside the SDF mask. Rotate the main light. Inactive areas are black.")},
        {TEXT("Specular"),TEXT("Stylized specular, hair highlights and cloth reflection. Black means no contribution.")},
        {TEXT("Rim Light"),TEXT("Material and lighting controller rim before compositing. Screen space rim is paused.")},
        {TEXT("UV Checker"),TEXT("Check the tiled base UVs. Stretched squares indicate distortion.")},
        {TEXT("Emission"),TEXT("Surface emission before bloom. Non-emissive areas are black.")},
        {TEXT("Hair Shadow"),TEXT("White shows stronger bangs shadow before socket lighting. Check binding and light direction.")},
        {TEXT("Shadow Mask"),TEXT("Applied paint adjustment. Gray is neutral, black darkens and white lightens.")},
        {TEXT("Shadow Overlap"),TEXT("Red shows Face SDF shadow, green shows bangs and yellow shows overlap. Brighter channels indicate stronger masks.")}
    };
    int32 ViewIndex=0, CheckerTiles=16;
    TWeakObjectPtr<UMaterialParameterCollection> DebugCollection;
    FTSTicker::FDelegateHandle ViewTicker;
    bool SyncView(float){
        if(!GEngine || !DebugCollection.IsValid()) return true;
        for(const auto& Context:GEngine->GetWorldContexts()){
            UWorld* World=Context.World();
            if(!IsValid(World) || !World->IsInitialized() || (Context.WorldType!=EWorldType::Editor && Context.WorldType!=EWorldType::PIE))continue;
            if(auto* Instance=World->GetParameterCollectionInstance(DebugCollection.Get())){
                const FLinearColor Requested(ViewIndex,ViewIndex?CheckerTiles:16,0,0);
                FLinearColor Current;
                if(Instance->GetVectorParameterValue(TEXT("VRLDebugSettings"),Current) && Current!=Requested)
                    Instance->SetVectorParameterValue(TEXT("VRLDebugSettings"),Requested);
            }
            for(TActorIterator<AVRLInnerOutline> It(World);It;++It) It->SetDebugPaused(ViewIndex!=0);
        }
        return true;
    }
    void SetGlobalDebug(int32 Index){
        if(DebugMesh.IsValid()) Preview(0);
        if(!DebugCollection.IsValid()) DebugCollection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/VRLStylized/Core/MPC_VRLDebug.MPC_VRLDebug"));
        if(!DebugCollection.IsValid()){ Status=TEXT("Missing MPC_VRLDebug. Rebuild the Toon masters.");return; }
        ViewIndex=Index;
        SyncView(0);
        if(!Index && ViewTicker.IsValid()){FTSTicker::GetCoreTicker().RemoveTicker(ViewTicker);ViewTicker.Reset();}
        if(Index && !ViewTicker.IsValid())ViewTicker=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this,&SPanelTools::SyncView),.2f);
        if(GEditor)GEditor->RedrawLevelEditingViewports();
    }
    TSharedRef<SWidget> ViewMenu(){
        FMenuBuilder Menu(true,nullptr);
        for(int32 I=0;I<UE_ARRAY_COUNT(Views);++I)
            Menu.AddMenuEntry(T(Views[I].Name),T(Views[I].Hint),FSlateIcon(),FUIAction(FExecuteAction::CreateSP(this,&SPanelTools::SetGlobalDebug,I)));
        return Menu.MakeWidget();
    }
    void Preview(int32 Mode)
    {
        if(Mode && ViewIndex) SetGlobalDebug(0);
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
                if (ModelPart(P))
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
#include "PanelNavigation.inl"
    bool Favorite(const FString& Name) const
    {
        bool Value=false;
        GConfig->GetBool(TEXT("VRLFavorites"),*Name,Value,GEditorPerProjectIni);
        return Value;
    }
#include "PresetPanel.inl"
#include "PerformancePanel.inl"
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
        else {MI->PostEditChange();SyncFaceEdit(MI);GEditor->RedrawLevelEditingViewports();}
        Status=Save?TEXT("Saved one local skin preset."):TEXT("Applied saved skin parameters.");
    }
public:
    virtual ~SPanelTools(){ if(ViewIndex) SetGlobalDebug(0); if(DebugMesh.IsValid()) Preview(0); }
    virtual void Tick(const FGeometry& Geometry,const double Now,const float Delta) override
    {
        SCompoundWidget::Tick(Geometry,Now,Delta);
        if(MappingBox && (Page==6 || Favorites || !Query.IsEmpty()) && Now>=NextStyles && GEditor && !GEditor->PlayWorld){NextStyles=Now+.4;SyncStyles();}
        if(Page==3 || Favorites || !Query.IsEmpty())BindLighting();
        if(EdgeDetails && (Page==4 || Favorites || !Query.IsEmpty()) && GEditor && !GEditor->PlayWorld)BindEdges();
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
            +SVerticalBox::Slot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
                .Visibility_Lambda([this](){return ViewIndex?EVisibility::Visible:EVisibility::Collapsed;})
                +SHorizontalBox::Slot()[SNew(STextBlock).Text_Lambda([this](){return T(FString(TEXT("Debug - "))+Views[ViewIndex].Name);})]
                +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Return to Final"))).OnClicked_Lambda([this](){SetGlobalDebug(0);return FReply::Handled();})]]
            +SVerticalBox::Slot().FillHeight(1)[SAssignNew(Scroll,SScrollBox)+SScrollBox::Slot()[Sections]]
            +SVerticalBox::Slot().AutoHeight().Padding(2,4)[SNew(SBox).MaxDesiredHeight(65)
                .Visibility_Lambda([this](){return Status.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})
                [SNew(SScrollBox)+SScrollBox::Slot()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return T(Status);})]]]];
        Sections->AddSlot().AutoHeight().Padding(8,14)[SNew(STextBlock).AutoWrapText(true)
            .Visibility_Lambda([this](){return (VisibleCount || ShortcutCount)?EVisibility::Collapsed:EVisibility::Visible;})
            .Text_Lambda([this](){return T(Favorites?TEXT("No matching favorites. Clear Favorites and pin a group from its header."):TEXT("No matching groups. Try a shorter name or choose a tab to clear the search."));})];
        Header->AddSlot().AutoHeight().Padding(2,2,2,5)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(TEXT("VRL Stylized Tools"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",12))]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Before / After")))
                .ButtonColorAndOpacity(FLinearColor(.18f,.68f,1.25f))
                .ToolTipText(T(TEXT("Compare this target, preview animation or rotate the key light.")))
                .IsEnabled_Lambda([this](){return Target.IsValid() && !GEditor->PlayWorld;})
                .OnClicked_Lambda([this](){if(Target.IsValid())OpenSplit(Target.Get());return FReply::Handled();})]];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).Text_Lambda([this](){
            return T(FString(TEXT("Target    "))+(Target.IsValid()?Target->GetActorLabel():TEXT("Select a character in the Outliner")));})];
        Header->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("Use selected model"))).HAlign(HAlign_Center)
                .OnClicked_Lambda([this](){Preview(0);UseSelected();Pinned=Target.IsValid();return FReply::Handled();})]
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("Parent model"))).HAlign(HAlign_Center)
                .ToolTipText(T(TEXT("Include sibling parts by moving up one attached actor. Keep the current slot.")))
                .IsEnabled_Lambda([this](){return Target.IsValid() && Target->GetAttachParentActor();})
                .OnClicked_Lambda([this](){
                    if(auto* Parent=Target.IsValid()?Target->GetAttachParentActor():nullptr){
                        Preview(0);Target=Parent;Pinned=true;ScanTarget.Reset();
                        if(!OwnsMesh() || !ModelPart(Mesh.Get()))SelectSlot(false);
                        Status=FString::Printf(TEXT("%s | %d material slots. Check the target before applying changes."),*Parent->GetActorLabel(),Choices().Num());
                    }
                    return FReply::Handled();
                })]
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("Clear target"))).HAlign(HAlign_Center)
                .OnClicked_Lambda([this](){Preview(0);Pinned=false;Target.Reset();Mesh.Reset();Status.Empty();return FReply::Handled();})]];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            return T(FString(Pinned?TEXT("Pinned to target"):TEXT("Following Outliner selection"))+(Debug?TEXT("  |  DEBUG"):TEXT("")));})];
        Header->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)[SNew(STextBlock).Text(T(TEXT("Material to edit")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::SlotsMenu)
                .ButtonContent()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return T(SlotText(Mesh.Get(),Slot));})]]];
        BuildNavigation(Header);
        auto Box=SNew(SVerticalBox);
        TArray<int32> SectionOrder;
        auto Section=[this,Sections,&Box,&SectionOrder](int32 I,FString Name,FString Keywords,bool Open=true){
            Box=SNew(SVerticalBox);
            int32 GIndex=Groups.Num();
            auto& Group=Groups.AddDefaulted_GetRef();
            Group.Name=Name;Group.Tab=I;Group.Terms=Name+TEXT(" ")+Keywords+TEXT(" ")+TabLabel(I);
            static const TMap<FString,int32> Order={
                {TEXT("0:Automatic Character Setup"),0},
                {TEXT("0:Automated Character Validation"),1},
                {TEXT("8:Animation & Comparison"),0},
                {TEXT("1:Material Preview"),0},
                {TEXT("1:Base Shading"),1},
                {TEXT("1:Shadow Mask"),2},
                {TEXT("1:Normal Editing"),3},
                {TEXT("1:Shadows & Boundary"),4},
                {TEXT("1:Emission"),5},
                {TEXT("1:Stylized Specular"),6},
                {TEXT("1:Skin Shading"),7},
                {TEXT("1:Artistic Skin"),8},
                {TEXT("1:Cloth Shading"),9},
                {TEXT("7:Hair Transparency"),1},
                {TEXT("7:Hair Shading"),0},
                {TEXT("1:MatCap"),12},
                {TEXT("1:Rim Light"),13},
                {TEXT("1:Outline"),14},
                {TEXT("2:Eye Socket Lighting"),1},
                {TEXT("2:Socket UV Regions"),2},
                {TEXT("2:Face shading"),0},
                {TEXT("7:Bangs Shadow"),3},
                {TEXT("7:Dynamic Hair Shadow"),4},
                {TEXT("8:Animation-driven outlines"),5},
                {TEXT("4:Performance Scalability Settings"),0},
                {TEXT("4:Rendering Debug View"),0},
                {TEXT("4:Hair Transparency Pass"),1},
                {TEXT("4:Contact Shadow"),2},
                {TEXT("4:Stylized Color Grading"),3},
                {TEXT("4:Stylized Bloom"),4},
                {TEXT("4:Screen Space Rim Light"),5},
                {TEXT("4:Inner Outline"),6},
            };
            const int32* Rank=Order.Find(FString::FromInt(I)+TEXT(":")+Name);
            const int32 SortKey=I*100+(Rank?*Rank:90);
            int32 At=0;
            while(At<SectionOrder.Num() && SectionOrder[At]<=SortKey)++At;
            SectionOrder.Insert(SortKey,At);
            TSharedPtr<SExpandableArea> Area;
            Sections->InsertSlot(At).AutoHeight().Padding(0,3)[SAssignNew(Area,SExpandableArea)
                .InitiallyCollapsed(!Open || (I==0 && Name!=TEXT("Automatic Character Setup")))
                .HeaderPadding(FMargin(7,5)).Padding(FMargin(6,3,6,7))
                .BorderBackgroundColor(FLinearColor(.13f,.18f,.24f)).BodyBorderBackgroundColor(FLinearColor(.065f,.07f,.08f))
                .Visibility_Lambda([this,GIndex](){return Groups.IsValidIndex(GIndex) && Groups[GIndex].Visible?EVisibility::Visible:EVisibility::Collapsed;})
                .HeaderContent()[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot()[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10)).AutoWrapText(true)
                        .Text_Lambda([this,I,Name](){return T(Query.IsEmpty() && !Favorites?Name:FString(TabLabel(I))+TEXT("  /  ")+Name);})]
                    +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text_Lambda([this,Name](){return T(Favorite(Name)?TEXT("Unpin"):TEXT("Pin"));})
                        .OnClicked_Lambda([this,Name](){GConfig->SetBool(TEXT("VRLFavorites"),*Name,!Favorite(Name),GEditorPerProjectIni);GConfig->Flush(false,GEditorPerProjectIni);FilterTools(Query,false);return FReply::Handled();})]]
                .BodyContent()[Box]];
            Group.Area=Area;
        };
        auto Help=[&Box](FString S){Box->AddSlot().AutoHeight().Padding(2,4)[SNew(STextBlock).AutoWrapText(true).Text(T(S))];};
        auto Button=[this,&Box](const TCHAR* Label,TFunction<void()> Fn){
            IndexControl(Label);
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SButton).Text(T(Label)).HAlign(HAlign_Center)
                .OnClicked_Lambda([Fn](){Fn();return FReply::Handled();})];};

        auto Field=[this,&Box](const TCHAR* Label,FName Param,float Min,float Max,int32 Channel=-1,bool SkinOnly=false)
        {
            IndexControl(FString(Label)+TEXT(" ")+Param.ToString());
            const bool Highlight=Param==TEXT("SpecularStrength") || Param==TEXT("SpecularPower");
            Box->AddSlot().AutoHeight().Padding(2,3)
            [SNew(SHorizontalBox)
                .Visibility_Lambda([this,Highlight](){return Highlight && (Read(TEXT("HairEnabled"),-1)>.5f || Read(TEXT("StylizedSpecular"),-1)>.5f) ? EVisibility::Collapsed : EVisibility::Visible;})
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text_Lambda([Title=T(Label)](){
                    return Title;
                }).AutoWrapText(true)]
                +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(Min).MaxValue_Lambda([this,Param,Max]()->TOptional<float>{
                    return Param==TEXT("Softness") && IsBody() ? .5f : Max;
                }).Delta(Param==TEXT("ShadowSteps")?1.f:(Param==TEXT("SocketAngle") || Param==TEXT("MatCapRotation"))?.5f:.005f)
                    .IsEnabled_Lambda([this,Param,SkinOnly](){auto* MI=Edited(Param); return MI && (!SkinOnly || IsBody());})
                    .Value_Lambda([this,Param,Channel](){return Read(Param,Channel);})
                    .OnBeginSliderMovement_Lambda([this](){
                        Drag=MakeUnique<FScopedTransaction>(T(TEXT("Adjust VRL Toon")));
                    })
                    .OnEndSliderMovement_Lambda([this](float){ Drag.Reset(); })
                    .OnValueChanged_Lambda([this,Param,Channel](float V){Write(Param,Channel,V);})
                    .OnValueCommitted_Lambda([this,Param,Channel](float V,ETextCommit::Type){Write(Param,Channel,V);})
                ]
                +SHorizontalBox::Slot().AutoWidth().Padding(3,0,0,0)[ResetControl(Param,Channel,SkinOnly)]
                +SHorizontalBox::Slot().AutoWidth().Padding(2,0,0,0)[Bookmark(Label,Param,Channel)]
            ];
        };
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLSelectionTest"))) UseSelected();
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLConversionTest"))) { UseSelected(); Apply(true); }
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLBodyTest"))) { UseSelected(); Apply(true,true); }
        auto Swatch=[this,&Box](const TCHAR* Label,FName Key){
            IndexControl(FString(Label)+TEXT(" ")+Key.ToString());
            auto Color=[this,Key](){
                FLinearColor Value=FLinearColor::White;
                if(auto* MI=Edited(Key)) MI->GetVectorParameterValue(FMaterialParameterInfo(Key),Value);
                return Value;
            };
            Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text_Lambda([this,Key,Title=T(Label)](){
                    return Key==TEXT("FringeTint") && FringeMode()==2?T(TEXT("Fallback Tint")):Title;
                })]
                +SHorizontalBox::Slot()[SNew(SButton).ContentPadding(1)
                    .IsEnabled_Lambda([this,Key](){auto* MI=Edited(Key);FLinearColor C=FLinearColor::White;return MI && MI->GetVectorParameterValue(FMaterialParameterInfo(Key),C);})
                    .OnClicked_Lambda([this,Key,Color](){
                        TWeakObjectPtr<UMaterialInstanceConstant> MI=Edited(Key);
                        const float Alpha=Color().A;
                        const bool LiveColor=LiveSkin && IsBody() && FVRLBatch::LinkedColor(Key);
                        TWeakPtr<SPanelTools> Weak=SharedThis(this);
                        auto Commit=[Weak,MI,Key,Alpha](FLinearColor C){
                            if(!MI.IsValid()) return;
                            if(Key!=TEXT("BaseTint"))C.A=Alpha;
                            FScopedTransaction Tx(T(TEXT("Change Toon Color")));
                            MI->Modify();
                            MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(Key),C);
                            MI->PostEditChange();
                            if(auto Panel=Weak.Pin();Panel && FVRLBatch::LinkedColor(Key))Panel->SyncFaceEdit(MI.Get());
                            GEditor->RedrawLevelEditingViewports();
                        };
                        FColorPickerArgs Args(Color(),FOnLinearColorValueChanged::CreateLambda(Commit));
                        if(LiveColor)Args.OnColorPickerCancelled=FOnColorPickerCancelled::CreateLambda(Commit);
                        Args.ParentWidget=AsShared();
                        Args.bUseAlpha=Key==TEXT("BaseTint");
                        Args.bOnlyRefreshOnOk=!LiveColor;
                        OpenColorPicker(Args);
                        return FReply::Handled();
                    })[SNew(SColorBlock).Color_Lambda(Color).Size(FVector2D(80,16))]]
                +SHorizontalBox::Slot().AutoWidth().Padding(3,0,0,0)[ResetControl(Key,-2)]
                +SHorizontalBox::Slot().AutoWidth().Padding(2,0,0,0)[Bookmark(Label,Key,-2)]];
        };

        Section(0,TEXT("Automated Character Validation"),TEXT("Model Compatibility Checker auto fix mesh slots scan UV overlap bones skeleton materials normals tangents"));
        Help(TEXT("Scan the selected root and its attached meshes. Results use LOD 0 render data. UV sampling checks repeated UV0 per material, before any custom shader transforms."));
        auto DeepScan=SNew(SCheckBox).IsChecked(ECheckBoxState::Checked)[SNew(STextBlock).Text(T(TEXT("Sample UV overlap")))];
        Box->AddSlot().AutoHeight().Padding(2)[DeepScan];
        auto Results=SNew(SVerticalBox).Visibility_Lambda([this](){return ScanTarget.IsValid() && Target.Get()==ScanTarget.Get()?EVisibility::Visible:EVisibility::Collapsed;});
        Help(TEXT("Validate before repairing. Auto Fix checks the current root again and only repairs named empty slots with backups, missing bone bindings and stale lip calibration. Undo with Ctrl+Z. Review shading and transparency manually."));
        auto Validate=[this,DeepScan,Results](bool Apply){
            if(Apply && (GEditor->PlayWorld || !Target.IsValid() || Target->GetWorld()!=GEditor->GetEditorWorldContext().World())){
                Status=TEXT("Select a character in the editor world and stop Play first.");return;
            }
            Results->ClearChildren();ScanTarget=Target;
            if(!Target.IsValid()){Status=TEXT("Select the character root in the Outliner first.");return;}
            TArray<AActor*> Actors;
            Target->GetAttachedActors(Actors,true,true);Actors.Insert(Target.Get(),0);
            FVRLModelScan Report;
            bool Deep=DeepScan->IsChecked();
            FVRLCharacterValidation Check;
            int Repaired=0;
            if(Apply){
                Check.Run(Actors,Report,true);
                Repaired=Check.Fixed;
                if(Repaired)GEditor->RedrawLevelEditingViewports();
            }
            Report.Run(Actors,Deep);
            Check.Run(Actors,Report,false);
            Status=FString::Printf(TEXT("%d fixable issues. Review the report below."),Check.Available);
            auto Summary=FString::Printf(TEXT("%s  /  %d meshes, %d slots, %d materials\n%d errors   %d warnings   %d notes   |   UV sampling %s"),
                *Target->GetActorLabel(),Report.Meshes,Report.Slots,Report.Materials,Report.Counts[0],Report.Counts[1],Report.Counts[2],Deep?TEXT("on"):TEXT("off"));
            Summary+=FString::Printf(TEXT("\n%d fixable issues"),Check.Available);
            if(Apply)Summary+=FString::Printf(TEXT("   |   %d repaired and rescanned"),Repaired);
            Results->AddSlot().AutoHeight().Padding(2,5)[SNew(STextBlock).AutoWrapText(true).Text(T(Summary))];
            for(auto& N:Report.Notes){
                auto* Part=N.Part.Get();
                FString Title=N.Level==FVRLModelScan::Error?TEXT("Error"):N.Level==FVRLModelScan::Warning?TEXT("Warning"):TEXT("Info");
                if(Part && Part->GetOwner())Title+=TEXT(" / ")+Part->GetOwner()->GetActorLabel()+TEXT(" / ")+Part->GetName();
                if(N.Slot>=0)Title+=FString::Printf(TEXT(" [%d]"),N.Slot);
                auto Row=SNew(SHorizontalBox);
                Results->AddSlot().AutoHeight().Padding(2,4)[Row];
                Row->AddSlot().FillWidth(1).Padding(0,0,6,0)[SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text(T(Title))
                    .ColorAndOpacity(N.Level==FVRLModelScan::Error?FLinearColor(1,.22f,.16f):N.Level==FVRLModelScan::Warning?FLinearColor(1,.65f,.14f):FLinearColor(.43f,.76f,1))]
                    +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text(T(N.Message))]];
                if(Part)Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SButton).Text(T(TEXT("Ping")))
                    .ToolTipText(T(TEXT("Pin this root, select the mesh actor and show its material slot.")))
                    .OnClicked_Lambda([this,Weak=N.Part,Index=N.Slot](){
                        auto* P=Weak.Get();
                        if(!P || !Target.IsValid() || !P->GetOwner() || (P->GetOwner()!=Target.Get() && !P->GetOwner()->IsAttachedTo(Target.Get()))){
                            Status=TEXT("Mesh changed. Scan again.");return FReply::Handled();
                        }
                        Preview(0);Pinned=true;Mesh=P;Slot=Index>=0 && Index<P->GetNumMaterials()?Index:0;
                        GEditor->SelectNone(false,true,false);
                        GEditor->SelectActor(P->GetOwner(),true,true);
                        Status=TEXT("Root pinned. ")+SlotText(P,Slot);
                        return FReply::Handled();})];
            }
        };
        Button(TEXT("Validate Character"),[Validate](){Validate(false);});
        Button(TEXT("Auto Fix and Revalidate"),[Validate](){Validate(true);});
        Box->AddSlot().AutoHeight()[Results];
        Section(0,TEXT("Automatic Character Setup"),TEXT("auto detect skin face hair eye cloth setup"));
        Help(TEXT("Select one character root. Preview material and slot names first. Setup converts recognized slots, syncs skin and assigns hair, eye and cloth shading. Unknown slots and conflicting backups stay unchanged. Use dedicated slots for eyes. Shared atlases need manual UV masks."));
        Button(TEXT("Preview Detected Slots"),[this](){Batch(EVRLBatch::Inspect);});
        Button(TEXT("Apply Automatic Character Setup"),[this](){Batch(EVRLBatch::Setup);});
        Help(TEXT("Check the result before Save All. Calibrate Face SDF separately. Enable Hair Transparency Pass in Rendering for dedicated bangs and eye features."));
        Section(0,TEXT("Apply Toon"),TEXT("model setup batch convert original restore comparison cool warm body"));
        Help(TEXT("A pinned root includes its attached meshes. Unpin to use all selected Outliner roots. Opaque, Masked and Translucent slots share one instance per source. Translucent opacity uses Albedo alpha multiplied by Base Tint alpha. Check separate opacity maps manually."));
        Button(TEXT("Apply Toon to selected models"),[this](){Batch(EVRLBatch::Apply);});
        Help(TEXT("Skin detection uses material and slot names. Select one attached root per character. Apply upgrades matching Toon slots to Body Skin and syncs shading from the calibrated face, named face or first skin. Shared material edits affect other users of that asset."));
        Button(TEXT("Sync Skin Parameters"),[this](){Batch(EVRLBatch::Sync);});
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return LiveSkin?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){LiveSkin=V==ECheckBoxState::Checked;})
            [SNew(STextBlock).Text(T(TEXT("Live Skin Sync")))]];
        Help(TEXT("Pin one character root and edit its face in this panel. Body Skin follows face lighting, ramp and softness. Albedo, masks, SDF and eyes stay local. Use separate instances per character. Sync Skin Parameters also works with live edits off."));
        Help(TEXT("Compare model (keep settings). Toon and Cool / Warm also convert eligible new slots. Style changes affect shared instances."));
        auto CompareRow=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[CompareRow];
        for(auto Mode:{EVRLBatch::Original,EVRLBatch::Toon,EVRLBatch::Cool}){
            CompareRow->AddSlot().Padding(1)[SNew(SButton).HAlign(HAlign_Center)
                .Text(T(Mode==EVRLBatch::Original?TEXT("Original"):Mode==EVRLBatch::Toon?TEXT("Toon"):TEXT("Cool / Warm")))
                .OnClicked_Lambda([this,Mode](){Batch(Mode);return FReply::Handled();})];
        }
        Help(TEXT("Switch to Toon or Cool / Warm before opening the split. The split uses the displayed root."));
        Button(TEXT("Open Before / After"),[this](){if(Target.IsValid())OpenSplit(Target.Get());else Status=TEXT("Select a character root first.");});
        Help(TEXT("Drag the divider to compare saved originals with live Toon. Older slots use mesh defaults. Reopen to change the target."));
        Button(TEXT("Restore originals and end comparison"),[this](){Batch(EVRLBatch::Restore);});
        Help(TEXT("Restore ends comparison for backed-up slots. Generated assets are retained. Older slots require a recorded source. Save All to keep the scene and materials."));
        Help(TEXT("Older Toon slots only: if the original is unknown, you can explicitly record mesh defaults as the baseline. This cannot recover earlier custom overrides. Existing backups stay intact."));
        Button(TEXT("Use mesh defaults as originals for older slots"),[this](){Batch(EVRLBatch::Adopt);});
        Help(TEXT("Single slot / Apply Body Skin to the face for socket and face shading."));
        Button(TEXT("Apply Toon to This Slot"),[this](){Apply();if(Current()) Navigate(1);});
        Button(TEXT("Apply Body Skin to This Slot"),[this](){Apply(false,true);if(IsBody()) Navigate(1);});
        auto BrowOptions=[this,&Box](FName Key,const TCHAR* Title,TArray<FString> Options){
            IndexControl(Title);
            Box->AddSlot().AutoHeight()[SNew(STextBlock).Text(T(Title))];
            auto Row=SNew(SHorizontalBox);
            Box->AddSlot().AutoHeight()[Row];
            for(int32 I=0;I<Options.Num();I++){
                Row->AddSlot().FillWidth(1)[SNew(SButton).Text(T(Options[I]))
                    .IsEnabled_Lambda([this](){return Current()!=nullptr;})
                    .ButtonColorAndOpacity_Lambda([this,Key,I](){return FMath::RoundToInt(Read(Key,-1))==I?FSlateColor(FLinearColor(.15f,.4f,.72f)):FSlateColor(FLinearColor::White);})
                    .OnClicked_Lambda([this,Key,I](){Write(Key,-1,I);if(Inner.IsValid() && Key==TEXT("BrowRole"))Inner->Refresh();return FReply::Handled();})];
            }
        };
        Section(1,TEXT("Material Preview"),TEXT("final shadow mask edited normals normal mask"),false);
        BrowOptions(TEXT("ArtPreview"),TEXT("Material Preview"),{TEXT("Final"),TEXT("Shadow Mask"),TEXT("Edited Normals"),TEXT("Normal Mask")});
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text(T(TEXT("Preview is active on this material. Return to Final before saving or switching materials.")))
            .Visibility_Lambda([this](){return Read(TEXT("ArtPreview"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;})];
        Section(1,TEXT("Base Shading"),TEXT("base texture color tint cool warm saturation lighting ambient environment sky culling alpha clipping simplification steps"));
        Help(TEXT("Edits affect the displayed material instance. Ctrl+Z undoes changes."));
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(TEXT("Base texture")))]
            +SHorizontalBox::Slot()[SNew(SObjectPropertyEntryBox).AllowedClass(UTexture2D::StaticClass())
                .ObjectPath_Lambda([this](){UTexture* Tex=nullptr;
                    if(auto* M=Current())M->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Albedo")),Tex);
                    return Tex?Tex->GetPathName():FString();})
                .OnObjectChanged(this,&SPanelTools::SetBaseTexture)]];
        Swatch(TEXT("Base color"),TEXT("BaseTint"));
        Swatch(TEXT("Final shadow tint"),TEXT("DarkGrade"));
        Swatch(TEXT("Final light tint"),TEXT("LightGrade"));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true)
            .Visibility_Lambda([this](){return !CoolStyle() && Read(TEXT("RampStrength"),-1)>=.999f?EVisibility::Visible:EVisibility::Collapsed;})
            .Text(T(TEXT("The ramp controls the main light palette. Edit the gradient or adjust the final tints above. White preserves the original color.")))];
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Material style")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::SurfaceMenu,false)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this](){return T(CoolStyle()?TEXT("Cool / Warm"):TEXT("Toon"));})]]];
        {
            auto Parent=Box;
            Box=SNew(SVerticalBox).Visibility_Lambda([this](){return CoolStyle()?EVisibility::Visible:EVisibility::Collapsed;});
            Parent->AddSlot().AutoHeight()[Box];
            Swatch(TEXT("Cool color (shadows)"),TEXT("CoolColor"));
            Swatch(TEXT("Warm color (light)"),TEXT("WarmColor"));
            Help(TEXT("Cool / Warm replaces the Toon ramp. Switch back to Toon to use the saved gradient."));
            Box=Parent;
        }
        Box->AddSlot().AutoHeight()[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10)).Text(T(TEXT("Lighting")))];
        Field(TEXT("Environment fill"),TEXT("AmbientStrength"),0,2);
        Help(TEXT("Uses the level Sky Light. Start at 0.5 or set to 0 to disable. Clean face and Match Face use uniform fill. Other surfaces follow their normals."));
        Field(TEXT("Highlight strength"),TEXT("SpecularStrength"),0,2);
        Field(TEXT("Highlight tightness"),TEXT("SpecularPower"),4,128);
        Field(TEXT("Cel shading strength"),TEXT("CelStrength"),0,1);
        Field(TEXT("Texture simplification"),TEXT("TextureSimplify"),0,1);
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Color steps")))]
            +SHorizontalBox::Slot()[SNew(SSpinBox<int32>).MinValue(2).MaxValue(16)
                .Value_Lambda([this](){return FMath::RoundToInt(Read(TEXT("ColorSteps"),-1));})
                .OnValueChanged_Lambda([this](int32 I){Write(TEXT("ColorSteps"),-1,float(I));})]];
        Field(TEXT("Color saturation"),TEXT("ColorSaturation"),0,2);
        Box->AddSlot().AutoHeight()[SNew(SCheckBox).IsEnabled_Lambda([this](){return CanMask();})
            .IsChecked_Lambda([this](){return ClipsAlpha()?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){if(Current())SetSurfaceFlags(CullModeIndex(),V==ECheckBoxState::Checked,AlphaCutoff());})
            [SNew(STextBlock).Text(T(TEXT("Alpha clipping")))]];
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
            .Visibility_Lambda([this](){return ClipsAlpha()?EVisibility::Visible:EVisibility::Collapsed;})
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Alpha cutoff")))]
            +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(0).MaxValue(1).Delta(.01f)
                .Value_Lambda([this](){return AlphaCutoff();})
                .OnValueCommitted_Lambda([this](float V,ETextCommit::Type){if(ClipsAlpha())SetSurfaceFlags(CullModeIndex(),true,V);})]];
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Culling")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).IsEnabled_Lambda([this](){return CanMask();}).OnGetMenuContent(this,&SPanelTools::SurfaceMenu,true)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this](){return T(CullLabel(CullModeIndex()));})]]];
        Help(TEXT("Alpha clipping and culling apply to opaque and masked materials. Unreal may compile a shader when they change."));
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
            if(Read(TEXT("ClothEnabled"),-1)>.5f) return T(TEXT("Cloth Shading overrides these highlights in white areas of the cloth mask."));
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

        Section(1,TEXT("Emission"),TEXT("glow map bloom HDR"));
        SpecToggle(TEXT("GlowEnabled"),TEXT("Enable Emission"));
        auto EmissionParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("GlowEnabled"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        EmissionParent->AddSlot().AutoHeight()[Box];
        Swatch(TEXT("Emission Color (HDR)"),TEXT("GlowColor"));
        Field(TEXT("Emission Intensity"),TEXT("GlowPower"),0,8);
        CapLabel(TEXT("GlowMap"),TEXT("Emission Map (RGB)   "));
        Button(TEXT("Use Selected Emission Map"),[this](){AssignSurfaceTexture(TEXT(""),TEXT("GlowMap"));});
        Button(TEXT("Clear Emission Map"),[this](){AssignSurfaceTexture(TEXT("White"),TEXT("GlowMap"));});
        Field(TEXT("Bloom Contribution"),TEXT("GlowContribution"),0,2);
        Help(TEXT("Black pixels stay dark. A white map lights the entire material. For a halo, enable Rendering > Stylized Bloom > Emission Only. Set Contribution to zero to keep the surface bright without feeding that halo."));
        Box=EmissionParent;
        Section(7,TEXT("Hair Transparency"),TEXT("eyebrows bangs reveal UV region picker"));
        Help(TEXT("Enable Rendering > Hair Transparency. Set fringe slots to Bangs. Choose one feature per dedicated material. For a shared atlas, select UV Regions or Painted Mask before saving."));
        const TCHAR* Types[]={TEXT("Off"),TEXT("Bangs"),TEXT("Feature"),TEXT("Eyebrow"),TEXT("Eyelash"),TEXT("Eyeliner"),TEXT("Iris"),TEXT("Highlight"),TEXT("Sclera")};
        for(int Row=0;Row<3;Row++){
            auto Buttons=SNew(SHorizontalBox);
            Box->AddSlot().AutoHeight()[Buttons];
            for(int I=Row*3;I<Row*3+3;I++)
                Buttons->AddSlot().FillWidth(1)[SNew(SButton).Text(T(Types[I]))
                    .ButtonColorAndOpacity_Lambda([this,I](){return FMath::RoundToInt(Read(TEXT("BrowRole"),-1))==I?FSlateColor(FLinearColor(.15f,.4f,.72f)):FSlateColor(FLinearColor::White);})
                    .OnClicked_Lambda([this,I](){SetFeatureType(I);return FReply::Handled();})];
        }
        Help(TEXT("Presets change visibility on all named features under the target. Bangs strength multiplies every feature. Feature keeps the original UV and mask workflow."));
        auto FeatureLooks=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[FeatureLooks];
        const TCHAR* Titles[]={TEXT("Subtle"),TEXT("Anime"),TEXT("Strong")};
        for(int I=0;I<3;I++)FeatureLooks->AddSlot().FillWidth(1)[SNew(SButton).Text(T(Titles[I])).OnClicked_Lambda([this,I](){FeaturePreset(I);return FReply::Handled();})];
        auto RevealBox=Box;
        auto RevealGroup=[this,&Box,RevealBox](int32 Role,int32 Source=-1){
            Box=SNew(SVerticalBox).Visibility_Lambda([this,Role,Source](){
                const int Type=FMath::RoundToInt(Read(TEXT("BrowRole"),-1));
                return (Role==2?Type>=2:Role==3?Type>=3:Type==Role) && (Source<0 || FMath::RoundToInt(Read(TEXT("BrowSource"),-1))==Source)?EVisibility::Visible:EVisibility::Collapsed;
            });
            RevealBox->AddSlot().AutoHeight()[Box];
        };
        RevealGroup(1);
        Field(TEXT("Bangs Strength"),TEXT("BrowOpacity"),0,1);
        Help(TEXT("White allows features through. Black blocks them. Empty includes the entire material."));
        Button(TEXT("Use Selected Bangs Mask (R)"),[this](){AssignSurfaceTexture(TEXT(""),TEXT("BrowMask"));});
        Button(TEXT("Clear Bangs Mask"),[this](){AssignSurfaceTexture(TEXT("White"),TEXT("BrowMask"));});
        RevealGroup(3);
        Field(TEXT("Feature Visibility"),TEXT("BrowOpacity"),0,1);
        RevealGroup(2);
        BrowOptions(TEXT("BrowSource"),TEXT("Feature Source"),{TEXT("UV Regions"),TEXT("Painted Mask"),TEXT("Dedicated Mesh")});
        RevealGroup(2,0);
        Help(TEXT("Empty regions reveal nothing. Bounds use Unity UVs with V increasing upwards."));
        Button(TEXT("Open UV Region Picker"),[this](){OpenRegionPicker(false);});
        for(int32 I=0;I<2;I++){
            const FString Prefix=I?TEXT("Brow B "):TEXT("Brow A ");
            for(int32 K=0;K<4;K++){
                const TCHAR* Label[]={TEXT("Min U"),TEXT("Min V"),TEXT("Max U"),TEXT("Max V")};
                const FString Title=Prefix+Label[K];
                Field(*Title,*FString::Printf(TEXT("Brow%d%d"),I,K),0,1);
            }
        }
        RevealGroup(2,1);
        Help(TEXT("Select a linear mask with white features on black. An empty mask reveals nothing."));
        Button(TEXT("Use Selected Brow Mask (R)"),[this](){AssignSurfaceTexture(TEXT(""),TEXT("FeatureMask"));});
        Button(TEXT("Clear Brow Mask"),[this](){AssignSurfaceTexture(TEXT("White"),TEXT("FeatureMask"));});
        RevealGroup(2,2);
        Help(TEXT("Only use this for an isolated feature slot. Use UV Regions or Painted Mask on a shared face material."));
        RevealGroup(2);
        Swatch(TEXT("Feature Tint"),TEXT("BrowTint"));
        Field(TEXT("Maximum Gap"),TEXT("BrowDistance"),.001f,.5f);
        Field(TEXT("Side Fade"),TEXT("BrowFade"),0,1);
        Help(TEXT("Maximum Gap is measured in metres. Reduce it to exclude distant surfaces."));
        Section(1,TEXT("Cloth Shading"),TEXT("fabric silk cotton velvet fiber sheen roughness anisotropy mask"));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            if(!Current())return T(TEXT("Select a clothing slot. Use Setup > Apply Toon to This Slot if needed."));
            if(Read(TEXT("HairEnabled"),-1)>.5f)return T(TEXT("Hair Shading takes priority. Disable it below to use Cloth Shading."));
            return FText::GetEmpty();
        })];
        auto ClothParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Current() && Read(TEXT("HairEnabled"),-1)<.5f?EVisibility::Visible:EVisibility::Collapsed;});
        ClothParent->AddSlot().AutoHeight()[Box];
        SpecToggle(TEXT("ClothEnabled"),TEXT("Enable Cloth Shading"));
        auto ClothGroup=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("ClothEnabled"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        ClothGroup->AddSlot().AutoHeight()[Box];
        Help(TEXT("Choose a fabric, then rotate the atmosphere sun or orbit the camera. Cloth replaces standard and stylized highlights inside the mask. MatCap and rim lights remain independent."));
        auto Fabrics=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[Fabrics];
        int32 FabricIndex=0;
        for(const TCHAR* Name:{TEXT("Cotton"),TEXT("Silk"),TEXT("Velvet")}){
            const int32 I=FabricIndex++;
            Fabrics->AddSlot().Padding(1)[SNew(SButton).Text(T(Name)).HAlign(HAlign_Center)
                .OnClicked_Lambda([this,I](){ClothPreset(I);return FReply::Handled();})];
        }
        Swatch(TEXT("Fiber Tint"),TEXT("ClothTint"));
        Field(TEXT("Edge Sheen"),TEXT("ClothSheen"),0,2);
        Field(TEXT("Surface Reflection"),TEXT("ClothGloss"),0,2);
        Field(TEXT("Roughness"),TEXT("ClothRoughness"),0,1);
        Field(TEXT("Anisotropy"),TEXT("ClothStretch"),0,1);
        auto ClothFields=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("ClothStretch"),-1)>0?EVisibility::Visible:EVisibility::Collapsed;});
        ClothFields->AddSlot().AutoHeight()[Box];
        Field(TEXT("Fiber Angle (degrees)"),TEXT("ClothAngle"),-90,90);
        Box=ClothFields;
        CapLabel(TEXT("ClothMask"),TEXT("Cloth Mask (R)   "));
        Button(TEXT("Use Selected Cloth Mask"),[this](){AssignSurfaceTexture(TEXT(""),TEXT("ClothMask"));});
        Button(TEXT("Clear Cloth Mask"),[this](){AssignSurfaceTexture(TEXT("White"),TEXT("ClothMask"));});
        Help(TEXT("Roughness widens reflections. Anisotropy stretches them along UVs. Try 0 and 90 degrees on Silk. Pick a linear texture in the Content Browser. White or empty applies cloth. Black keeps the original highlights."));
        Section(7,TEXT("Hair Shading"),TEXT("strand highlights anisotropic flow mask ring secondary breakup"));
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
        Section(1,TEXT("Artistic Skin"),TEXT("artistic skin soft toon hard cel color override steps"),false);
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

        Section(1,TEXT("Skin Shading"),TEXT("diffuse wrap transmission mask thin areas ears backlight"));
        SpecToggle(TEXT("SkinAmount"),TEXT("Enable Skin Shading"));
        auto SkinParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("SkinAmount"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        SkinParent->AddSlot().AutoHeight()[Box];
        Help(TEXT("Rotate the key to the side to inspect warm shadow transitions. Move it behind the character for edge transmission. This is a stylized approximation."));
        auto SkinRow=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[SkinRow];
        auto SkinPreset=[this,SkinRow](const TCHAR* Label,float Wrap,float Width,float Back){
            SkinRow->AddSlot().Padding(1)[SNew(SButton).Text(T(Label)).HAlign(HAlign_Center)
                .OnClicked_Lambda([this,Wrap,Width,Back](){
                    FScopedTransaction Tx(T(TEXT("Apply skin preset")));
                    Write(TEXT("Scatter"),-1,Wrap);Write(TEXT("SkinWidth"),-1,Width);Write(TEXT("Transmission"),-1,Back);
                    return FReply::Handled();
                })];
        };
        SkinPreset(TEXT("Soft Face"),.12f,.35f,.15f);
        SkinPreset(TEXT("Body"),.22f,.5f,.4f);
        SkinPreset(TEXT("Ears"),.25f,.6f,1.3f);
        Swatch(TEXT("Scattering Tint"),TEXT("Warmth"));
        Field(TEXT("Diffuse Wrap"),TEXT("Scatter"),0,1);
        Field(TEXT("Wrap Width"),TEXT("SkinWidth"),.02f,1);
        Field(TEXT("Backlight Strength"),TEXT("Transmission"),0,2);
        auto SkinTexture=[this,&Box](const TCHAR* Title,FName Key){
            Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
                +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(Title))]
                +SHorizontalBox::Slot()[SNew(SObjectPropertyEntryBox).AllowedClass(UTexture2D::StaticClass()).AllowClear(true)
                .ObjectPath_Lambda([this,Key](){
                    UTexture* Tex=nullptr;
                    if(auto* MI=Current()) MI->GetTextureParameterValue(FMaterialParameterInfo(Key),Tex);
                    return Tex && Tex->GetName()!=TEXT("T_HairWhite")?Tex->GetPathName():FString();
                }).OnObjectChanged_Lambda([this,Key](const FAssetData& Asset){
                    AssignSurfaceTexture(Asset.IsValid()?TEXT(""):TEXT("White"),Key,Cast<UTexture2D>(Asset.GetAsset()));
                })]];
        };
        SkinTexture(TEXT("Thin Areas (R)"),TEXT("ThinMap"));
        Help(TEXT("Thin Areas controls backlight only. Paint ears white and thick areas black. Skin Mask below controls both effects. Empty maps are white."));
        SkinTexture(TEXT("Mask (R)"),TEXT("SkinMask"));
        Button(TEXT("Create and Assign Linear PNG"),[this](){CreateArtMask(TEXT("SkinMask"));});
        Box=SkinParent;
        Section(1,TEXT("Shadows & Boundary"),TEXT("body shading match face threshold softness line width ramp custom toon gradient stop preset"));
        Swatch(TEXT("Shadow tint"),TEXT("ShadowTint"));
        Field(TEXT("Light threshold"),TEXT("Threshold"),-1,1);
        Field(TEXT("Band softness"),TEXT("Softness"),.005f,.5f);
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Body Shading")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent_Lambda([this](){
                FMenuBuilder Menu(true,nullptr);
                int32 I=0;
                for(const TCHAR* Name:{TEXT("Auto"),TEXT("Match Face"),TEXT("Original")}){
                    Menu.AddMenuEntry(T(Name),FText(),FSlateIcon(),FUIAction(FExecuteAction::CreateLambda([this,I](){Write(TEXT("BodyShading"),-1,I);})));
                    ++I;
                }
                return Menu.MakeWidget();
            }).ButtonContent()[SNew(STextBlock).Text_Lambda([this](){
                float Mode=Read(TEXT("BodyShading"),-1);
                return T(Mode<.5f?TEXT("Auto"):Mode<1.5f?TEXT("Match Face"):TEXT("Original"));
            })]]];
        auto BodyParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("BodyShading"),-1)<1.5f?EVisibility::Visible:EVisibility::Collapsed;});
        BodyParent->AddSlot().AutoHeight()[Box];
        Field(TEXT("Body Shadow Softness"),TEXT("BodySoftness"),.001f,.5f);
        Help(TEXT("Auto matches clean face lighting on shared two-socket skin materials. Live Skin Sync selects Match Face for separate body materials when Clean Face Lighting is on. Matched areas skip cast shadows and MatCap."));
        Box=BodyParent;
        Field(TEXT("Contact Shadow Receive"),TEXT("ContactReceive"),0,1);
        Field(TEXT("Shadow ramp position"),TEXT("RampStart"),0,1,-1,true);
        Field(TEXT("Ramp boundary"),TEXT("RampPivot"),0,1);
        Field(TEXT("Line Width (px)"),TEXT("LineWidth"),0,20);
        Field(TEXT("Line Softness"),TEXT("LineFeather"),0,1);
        Field(TEXT("Line Opacity"),TEXT("LineOpacity"),0,1);
        Swatch(TEXT("Boundary Color"),TEXT("LineColor"));
        Help(TEXT("Custom Toon Ramp Editor"));
        Help(TEXT("Ramp texture / Ramp preset"));
        Box->AddSlot().AutoHeight()[SNew(SObjectPropertyEntryBox).AllowedClass(UTexture2D::StaticClass())
            .ObjectPath_Lambda([this](){auto* Tex=RampTexture();return Tex?Tex->GetPathName():FString();})
            .OnObjectChanged_Lambda([this](const FAssetData& Asset){AssignRamp(Cast<UTexture2D>(Asset.GetAsset()));})];
        auto RampBar=SNew(SVRLRampStrip).Texture_Lambda([this](){return RampTexture();});
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("New Ramp"))).HAlign(HAlign_Center)
                .OnClicked_Lambda([this](){NewRamp(false);return FReply::Handled();})]
            +SHorizontalBox::Slot().Padding(1)[SNew(SButton).Text(T(TEXT("Make Unique"))).HAlign(HAlign_Center)
                .IsEnabled_Lambda([RampBar](){return RampBar->Ramp()!=nullptr;})
                .OnClicked_Lambda([this](){NewRamp(true);return FReply::Handled();})]];
        Field(TEXT("Ramp strength"),TEXT("RampStrength"),0,1);
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true)
            .Visibility_Lambda([RampBar](){return RampBar->Ramp()?EVisibility::Collapsed:EVisibility::Visible;})
            .Text_Lambda([this](){return T(RampTexture()?TEXT("External texture. Use Clamp and select New Ramp to edit stops."):IsBody()?TEXT("Using the built-in skin gradient. New Ramp creates an editable preset in VRL/Ramps."):TEXT("Choose a texture or create a new ramp to enable gradient shading."));})];
        auto ShadowParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([RampBar](){return RampBar->Ramp()?EVisibility::Visible:EVisibility::Collapsed;});
        ShadowParent->AddSlot().AutoHeight()[Box];
        Help(TEXT("Shadow to light, left to right. Double-click the strip to add a stop. Drag a handle to move it. Edits affect all users of this preset."));
        Box->AddSlot().AutoHeight()[RampBar];
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Previous"))).OnClicked_Lambda([RampBar](){RampBar->Cycle(-1);return FReply::Handled();})]
            +SHorizontalBox::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock).Text_Lambda([RampBar](){
                auto* R=RampBar->Ramp();return R?T(FString::Printf(TEXT("Stop %d of %d"),RampBar->Index()+1,R->Stops.Num())):FText::GetEmpty();})]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Next"))).OnClicked_Lambda([RampBar](){RampBar->Cycle(1);return FReply::Handled();})]];
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Color")))]
            +SHorizontalBox::Slot()[SNew(SButton).OnClicked_Lambda([RampBar](){RampBar->PickColor();return FReply::Handled();})
                [SNew(SColorBlock).Color_Lambda([RampBar](){return SVRLRampStrip::Display(RampBar->Stop().RGB);}).Size(FVector2D(80,16))]]];
        auto RampSlider=[&Box,RampBar](bool Position){
            Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
                .Visibility_Lambda([RampBar,Position](){return (Position?RampBar->Interior():RampBar->Index()>0 && RampBar->Stop().Edge!=EVRLRampEdge::Hard)?EVisibility::Visible:EVisibility::Collapsed;})
                +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(Position?TEXT("Position"):TEXT("Softness")))]
                +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(0).MaxValue(1).Delta(.001f)
                    .Value_Lambda([RampBar,Position](){return Position?RampBar->Stop().Position:RampBar->Stop().Width;})
                    .OnBeginSliderMovement_Lambda([RampBar](){RampBar->Begin();})
                    .OnEndSliderMovement_Lambda([RampBar](float){RampBar->End();})
                    .OnValueChanged_Lambda([RampBar,Position](float V){
                        if(Position)RampBar->MoveStop(V);
                        else if(!FMath::IsNearlyEqual(V,RampBar->Stop().Width))RampBar->Change([V](FVRLRampStop& S){S.Width=V;});
                    })]];
        };
        RampSlider(true);
        auto EdgeRow=SNew(SHorizontalBox).Visibility_Lambda([RampBar](){return RampBar->Index()>0?EVisibility::Visible:EVisibility::Collapsed;});
        Box->AddSlot().AutoHeight()[EdgeRow];
        EdgeRow->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(TEXT("Incoming edge ")))];
        const TCHAR* EdgeNames[]={TEXT("Linear"),TEXT("Smooth"),TEXT("Hard")};
        for(int32 I=0;I<3;++I){
            EdgeRow->AddSlot().Padding(1)[SNew(SButton).Text(T(EdgeNames[I])).HAlign(HAlign_Center)
                .ButtonColorAndOpacity_Lambda([RampBar,I](){return int32(RampBar->Stop().Edge)==I?FSlateColor(FLinearColor(.15f,.4f,.72f)):FSlateColor(FLinearColor::White);})
                .OnClicked_Lambda([RampBar,I](){RampBar->Change([I](FVRLRampStop& S){S.Edge=EVRLRampEdge(I);});return FReply::Handled();})];
        }
        RampSlider(false);
        Help(TEXT("Softness controls how much of the preceding interval blends into this stop. Zero makes a hard edge."));
        Box->AddSlot().AutoHeight()[SNew(SButton).Text(T(TEXT("Remove Stop"))).HAlign(HAlign_Center)
            .IsEnabled_Lambda([RampBar](){return RampBar->Interior();}).OnClicked_Lambda([RampBar](){RampBar->Remove();return FReply::Handled();})];
        Box->AddSlot().AutoHeight()[SNew(SButton).Text(T(TEXT("Set Ramp Boundary to Stop"))).HAlign(HAlign_Center)
            .IsEnabled_Lambda([this,RampBar](){return RampBar->Interior();})
            .ToolTipText(T(TEXT("Align the boundary to an interior stop. Raise Line Width to see the line on a regular Toon material.")))
            .OnClicked_Lambda([this,RampBar](){Write(TEXT("RampPivot"),-1,RampBar->Stop().Position);return FReply::Handled();})];
        Button(TEXT("Save Ramp"),[this](){SaveRamp();});
        Box=ShadowParent;
        auto ArtMask=[this,&Button,&CapLabel](FName Key){
            CapLabel(Key,TEXT("Mask (R)   "));
            Button(TEXT("Use Selected Mask"),[this,Key](){AssignSurfaceTexture(TEXT(""),Key);});
            Button(TEXT("Create and Assign Linear PNG"),[this,Key](){CreateArtMask(Key);});
            Button(TEXT("Clear Mask"),[this,Key](){AssignSurfaceTexture(TEXT("White"),Key);});
        };
        Section(1,TEXT("Shadow Mask"),TEXT("paint darken lift both invert linear png"));
        SpecToggle(TEXT("PaintEnabled"),TEXT("Enable Shadow Mask"));
        auto PaintParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("PaintEnabled"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        PaintParent->AddSlot().AutoHeight()[Box];
        BrowOptions(TEXT("PaintMode"),TEXT("Mode"),{TEXT("Darken"),TEXT("Lift"),TEXT("Both")});
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            const float Mode=Read(TEXT("PaintMode"),-1);
            return T(Mode>1.5f?TEXT("Black adds shadow, 50% gray preserves lighting and white lifts shadows. An empty mask is white."):Mode>.5f?TEXT("Black lifts shadows. White keeps the current lighting."):TEXT("Black adds shadow. White keeps the current lighting."));
        })];
        ArtMask(TEXT("PaintMap"));
        SpecToggle(TEXT("PaintInvert"),TEXT("Invert"));
        Field(TEXT("Strength"),TEXT("PaintStrength"),0,1);
        Help(TEXT("Paint the red channel on UV0 with sRGB off. Edit the PNG in SourceArt/VRL and reimport the asset in VRL/Masks. Preview shows shadow in black, unchanged lighting in gray and lift in white. Contact and bangs shadows stay separate."));
        Box=PaintParent;
        Section(1,TEXT("Normal Editing"),TEXT("smoothing smooth normals shape cylinder ellipsoid direction fit mask"));
        SpecToggle(TEXT("EditNormals"),TEXT("Enable Normal Editing"));
        auto NormalParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("EditNormals"),-1)>.5f?EVisibility::Visible:EVisibility::Collapsed;});
        NormalParent->AddSlot().AutoHeight()[Box];
        BrowOptions(TEXT("EditShape"),TEXT("Shape"),{TEXT("Direction"),TEXT("Ellipsoid"),TEXT("Cylinder")});
        Field(TEXT("Normal Blend"),TEXT("EditWeight"),0,1);
        auto NormalFields=Box;
        auto ShapeGroup=[this,&Box,NormalFields](int32 Bits){
            Box=SNew(SVerticalBox).Visibility_Lambda([this,Bits](){
                const int32 Shape=FMath::Clamp(FMath::RoundToInt(Read(TEXT("EditShape"),-1)),0,2);
                return (Bits & (1<<Shape))?EVisibility::Visible:EVisibility::Collapsed;
            });
            NormalFields->AddSlot().AutoHeight()[Box];
        };
        auto NormalVector=[&Field](FName Param,float Min,float Max){
            Field(TEXT("X"),Param,Min,Max,0);
            Field(TEXT("Y"),Param,Min,Max,1);
            Field(TEXT("Z"),Param,Min,Max,2);
        };
        ShapeGroup(5);
        Box->AddSlot().AutoHeight()[SNew(STextBlock).Text_Lambda([this](){return T(Read(TEXT("EditShape"),-1)<.5f?TEXT("Local Direction"):TEXT("Cylinder Axis"));})];
        NormalVector(TEXT("EditAxis"),-1,1);
        Box->AddSlot().AutoHeight()[SNew(STextBlock).Text(T(TEXT("Enter a nonzero direction."))).Visibility_Lambda([this](){
            return FVector(Read(TEXT("EditAxis"),0),Read(TEXT("EditAxis"),1),Read(TEXT("EditAxis"),2)).IsNearlyZero()?EVisibility::Visible:EVisibility::Collapsed;
        })];
        ShapeGroup(6);
        Box->AddSlot().AutoHeight()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::NormalFitMenu)
            .ButtonContent()[SNew(STextBlock).Text(T(TEXT("Fit to Mesh Bounds")))]];
        Help(TEXT("Local Center (cm)"));
        NormalVector(TEXT("EditCenter"),-100000,100000);
        ShapeGroup(2);
        Help(TEXT("Local Radii (cm)"));
        NormalVector(TEXT("EditRadii"),.01f,100000);
        ShapeGroup(6);
        Help(TEXT("Fit uses the entire mesh. Adjust the center for a smaller region. Shapes stay in mesh space and do not follow individual bones."));
        Box=NormalFields;
        ArtMask(TEXT("EditMask"));
        Help(TEXT("White or empty applies the edit. Black preserves shading normals. Inspect Edited Normals in Material Preview. Face SDF keeps its own boundary. Mesh and outline normals stay unchanged."));
        Box=NormalParent;
        Field(TEXT("Normal Smoothing"),TEXT("NormalSmooth"),0,.95f,-1,true);
        Section(1,TEXT("Rim Light"),TEXT("material rim light color strength tightness fresnel"));
        Help(TEXT("Raise Rim strength and orbit the camera. Tightness narrows the lit edge. Use Rendering Debug View > Rim Light to isolate it with the lighting rig rim."));
        Field(TEXT("Rim strength"),TEXT("RimStrength"),0,1);
        Swatch(TEXT("Rim color"),TEXT("RimColor"));
        Field(TEXT("Rim tightness"),TEXT("RimPower"),1,8);
        Section(1,TEXT("Outline"),TEXT("edge contour silhouette width color"));
        Help(TEXT("Outline the selected slot only. Start at 0.9 px. Closed opaque meshes work best. Use opacity for a quick comparison."));
        Button(TEXT("Apply Outline"),[this](){SetOutline(true);});
        Swatch(TEXT("Outline Color"),TEXT("OutlineColor"));
        Field(TEXT("Width (px)"),TEXT("OutlineWidth"),0,5);
        Field(TEXT("Opacity"),TEXT("OutlineOpacity"),0,1);
        Field(TEXT("Deformation influence"),TEXT("DeformationInfluence"),0,1);
        Field(TEXT("Minimum dynamic width"),TEXT("OutlineMinWidth"),0,5);
        Field(TEXT("Maximum dynamic width"),TEXT("OutlineMaxWidth"),0,5);
        Help(TEXT("Enable animation-driven outlines in Motion first. Stretch widens the line and compression narrows it. Zero influence keeps the base width."));
        Button(TEXT("Remove Outline"),[this](){SetOutline(false);});
        Section(8,TEXT("Animation & Comparison"),TEXT("before after split shadow comparison animation preview controller clips freeze pose light rotation additive base pose"));
        Help(TEXT("Select the character root. Open Before / After and choose a clip in Animation Preview Controller. Freeze a frame and use Shadow Comparison to rotate the light across the face."));
        Button(TEXT("Open Animation & Comparison"),[this](){if(Target.IsValid() && !GEditor->PlayWorld)OpenSplit(Target.Get());else Status=TEXT("Select a character root in edit mode.");});
        Section(8,TEXT("Animation-driven outlines"),TEXT("skeletal deformation dynamic strain stretch compression width"));
        Help(TEXT("Select the character root. Enable adds missing VRL outlines to skeletal Toon slots and sets influence to 1. Other overlays are preserved. CPU skinning samples bone animation only."));
        Button(TEXT("Enable animation-driven outlines on selected model"),[this](){SetSampling(true);});
        Button(TEXT("Disable sampling and keep outlines"),[this](){SetSampling(false);});
        Help(TEXT("Choose a skeletal material slot above to inspect its sampler. Width controls are in Material > Outline. Existing vertex overrides and painted alpha are protected. Reserve custom primitive data 30 and enable Allow CPU Access on each LOD for builds."));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            auto* S=Sampler();return T(!S?FString(TEXT("No sampler on this mesh.")):!S->bEnabled?FString(TEXT("Sampling disabled.")):S->Status);
        })];
        for(int I=0;I<3;I++){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(I==0?TEXT("Sensitivity"):I==1?TEXT("Smoothing"):TEXT("Updates per second")))]
                +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(I==0?1.f:I==1?0.f:5.f).MaxValue(I==0?12.f:I==1?30.f:60.f)
                    .IsEnabled_Lambda([this](){return Sampler()!=nullptr;}).Delta(.5f)
                    .Value_Lambda([this,I](){auto* S=Sampler();return !S?0.f:I==0?S->Sensitivity:I==1?S->Smoothing:S->UpdatesPerSecond;})
                    .OnValueCommitted_Lambda([this,I](float V,ETextCommit::Type){if(auto* S=Sampler()){
                        FScopedTransaction Tx(T(TEXT("Adjust outline sampling")));S->Modify();
                        (I==0?S->Sensitivity:I==1?S->Smoothing:S->UpdatesPerSecond)=V;
                    }})]];
        }
        Help(TEXT("Capture uses the current scene pose for this mesh and LOD until reset, disable or reload. Split animation previews use the imported pose."));
        Button(TEXT("Capture current pose as reference"),[this](){if(auto* S=Sampler())S->CaptureReferencePose();});
        Button(TEXT("Reset reference pose"),[this](){if(auto* S=Sampler())S->ResetReferencePose();});

        Section(7,TEXT("Bangs Shadow"),TEXT("hair fringe light shadow bake bangs shadow blending multiply min unified artistic overlap protection"));
        Help(TEXT("Choose the character root and calibrated Body Skin slot. All matching slots cast together. Use a separate material for rear hair if it shares the bangs material."));
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Bangs material")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::HairMenu)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this](){
                    auto* Mat=BangsMaterial();return T(Mat?Mat->GetName():FString(TEXT("Select hair material...")));
                })]]];
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return T(HairList());})];
        Button(TEXT("Bake and Assign Bangs Mask"),[this](){BakeBangs(HairMatches(BangsMaterial()));});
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
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(TEXT("Shadow Blending")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).IsEnabled_Lambda([this](){return IsBody();})
                .OnGetMenuContent(this,&SPanelTools::BlendMenu)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this](){return T(BlendName(FringeMode()));})]]];
        {
            auto ParentBox=Box;
            Box=SNew(SVerticalBox).Visibility_Lambda([this](){return FringeMode()==3?EVisibility::Visible:EVisibility::Collapsed;});
            ParentBox->AddSlot().AutoHeight()[Box];
            Field(TEXT("Overlap Protection"),TEXT("FringeProtection"),0,1,-1,true);
            Box=ParentBox;
        }
        Box->AddSlot().AutoHeight().Padding(2,3)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            if(!IsBody())return T(TEXT("Choose the face Body Skin material to edit shadow blending."));
            if(FringeMode() && (!FaceFrame() || Read(TEXT("FaceWeight"),-1)<=0 || Read(TEXT("FaceEnabled"),-1)<.5f))
                return T(TEXT("Calibrate Face SDF and raise Shadow Strength in Face & Eyes > Face shading to blend shadows."));
            return T(BlendHint(FringeMode()));
        })];
        Swatch(TEXT("Shadow Tint"),TEXT("FringeTint"));
        Field(TEXT("Shadow Strength"),TEXT("FringeStrength"),0,1,-1,true);
        Field(TEXT("Light Travel"),TEXT("FringeDistance"),0,.25f,-1,true);
        Field(TEXT("Vertical Drop"),TEXT("FringeDrop"),-.1f,.2f,-1,true);
        Field(TEXT("Edge Softness"),TEXT("FringeSoftness"),0,4,-1,true);
        Help(TEXT("Select a Directional Light and click Follow. Rotate it with Realtime enabled. Increase Vertical Drop to reveal the shadow below the hair."));
        Button(TEXT("Follow Selected Directional Light"),[this](){Follow(true);});
        Button(TEXT("Use Material Light"),[this](){Follow(false);});
        Button(TEXT("Preview Bangs Shadow"),[this](){
            if(!IsBody()) Status=TEXT("Choose the head Body Skin slot first.");
            else if(!FaceFrame()) Status=TEXT("Calibrate from eye bones under Face shading first.");
            else if(!AssignedBangs()) Status=TEXT("Choose a bangs material and click Bake and Assign Bangs Mask.");
            else if(Read(TEXT("FringeEnabled"),-1)<.5f) Status=TEXT("Turn on Enable Bangs Shadow first.");
            else {Preview(12);Status=TEXT("White = shadow. Use front lighting. Click Final to exit.");}
        });
        Button(TEXT("Final"),[this](){Preview(0);});
        Section(7,TEXT("Dynamic Hair Shadow"),TEXT("bangs fringe animation live"));
        Help(TEXT("Bind the selected bangs material in a neutral pose. Rebind after changing slots or meshes. Use a separate face material per character."));
        Button(TEXT("Bind Dynamic Hair"),[this](){BindDynamicHair(HairMatches(BangsMaterial()));});
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            auto* Frame=FaceFrame();
            if(!Frame || !Frame->HasHairSource() || Frame->HairSlot!=Slot)return T(TEXT("No live hair source for this slot."));
            return T((Frame->HairMaterial?Frame->HairMaterial->GetName():FString(TEXT("Legacy whole mesh"))) +
                       (Frame->IsCapturingHair()?TEXT(" | Live 512 x 512"):TEXT(" | Baked fallback")));
        })];
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsEnabled_Lambda([this](){auto* Frame=FaceFrame();return Frame && Frame->HairSlot==Slot && Frame->HasHairSource() && Frame->EditorMask && Frame->HairMaterial==BangsMaterial();})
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
        Help(TEXT("Pick the two socket islands on this face material in UV0. Check Socket Mask before raising Socket Fill. Separate eyeballs do not need a socket atlas."));
        Button(TEXT("Open UV Region Picker"),[this](){OpenRegionPicker(true);});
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
        Section(2,TEXT("Socket UV Regions"),TEXT("eye atlas islands UV region picker"),false);
        Button(TEXT("Open UV Region Picker"),[this](){OpenRegionPicker(true);});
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

        Section(2,TEXT("Face shading"),TEXT("face sdf generator texture curve softness boundary strength width scatter ramp clean match material shadows anchors bones calibration"));
        Help(TEXT("For a shared Body Skin slot, calibrate in a neutral pose. White coverage marks the face. Dimensions are in eye distances. Set Face Weight to zero to disable."));
        auto FaceGroup=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return IsBody()?EVisibility::Visible:EVisibility::Collapsed;});
        FaceGroup->AddSlot().AutoHeight()[Box];
        SpecToggle(TEXT("FaceEnabled"),TEXT("Enable Face SDF"));
        SpecToggle(TEXT("FaceClean"),TEXT("Clean Face Lighting"));
        Help(TEXT("Keep the face free of MatCap, highlights, rim and rig fill. Bangs and socket shadows remain active."));
        SpecToggle(TEXT("FaceMatchShadow"),TEXT("Match Material Shadows"));
        auto SharedFace=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("FaceMatchShadow"),-1)<.5f?EVisibility::Visible:EVisibility::Collapsed;});
        SharedFace->AddSlot().AutoHeight()[Box];
        Swatch(TEXT("Face shadow color"),TEXT("FaceTint"));
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Read(TEXT("FaceMatchShadow"),-1)>.5f && !CoolStyle() && Read(TEXT("RampStrength"),-1)>0?EVisibility::Visible:EVisibility::Collapsed;});
        SharedFace->AddSlot().AutoHeight()[Box];
        Field(TEXT("Shadow ramp position"),TEXT("FaceRampPoint"),0,1,-1,true);
        Box=SharedFace;
        Button(TEXT("Calibrate from eye bones"),[this](){BindFace();AnchorMesh.Reset();});
        Button(TEXT("Refit Face Projection"),[this](){
            if(GEditor->PlayWorld || !IsBody() || !FaceFrame()){Status=TEXT("Calibrate a Body Skin face in edit mode first.");return;}
            FScopedTransaction Tx(T(TEXT("Refit Face Projection")));
            Status=FitProjection(FaceFrame());
        });
        Help(TEXT("Calibration fits the selected face slot in a neutral pose. Refit updates width, height and shifts on this material without changing the anchors. Shared instances affect every user."));
        Help(TEXT("Head Calibration / Use a neutral pose. Select bones or sockets below. Optional eye marker actors override the bone selection. Up uses the mesh Z axis unless a reference actor is assigned."));
        for(int I=0;I<3;I++){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(I==0?TEXT("Head anchor"):I==1?TEXT("Eye A"):TEXT("Eye B")))]
                +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::AnchorMenu,I)
                    .ButtonContent()[SNew(STextBlock).Text_Lambda([this,I](){SyncAnchors();return T(Anchors[I].ToString());})]]];
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(T(I==0?TEXT("Up reference"):I==1?TEXT("Eye A marker"):TEXT("Eye B marker")))]
                +SHorizontalBox::Slot()[SNew(SObjectPropertyEntryBox).AllowedClass(AActor::StaticClass())
                    .ObjectPath_Lambda([this,I](){SyncAnchors();return Markers[I].IsValid()?Markers[I]->GetPathName():FString();})
                    .OnObjectChanged_Lambda([this,I](const FAssetData& A){SyncAnchors();Markers[I]=Cast<AActor>(A.GetAsset());})]];
        }
        Button(TEXT("Calibrate from eye anchors"),[this](){ManualFace(false);});
        Button(TEXT("Calibrate from eye sockets"),[this](){ManualFace(true);});
        Help(TEXT("Eye sockets uses both Socket UV Regions on this material. If the projection faces backwards, flip the tracked frame."));
        Button(TEXT("Flip tracked frame"),[this](){if(auto* F=FaceFrame()){
            FScopedTransaction Tx(T(TEXT("Flip face frame")));F->Modify();F->FlipForward=!F->FlipForward;F->Refresh();GEditor->RedrawLevelEditingViewports();
        }else Status=TEXT("Calibrate the face first.");});
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            auto* F=FaceFrame();
            return T(F?FString(TEXT("Tracked head / "))+F->HeadBone.ToString()+(F->bUseAnchors?TEXT(" / calibrated anchors"):TEXT(" / live eye bones")):FString(TEXT("No tracked head.")));
        })];
        Box=FaceGroup;
        Button(TEXT("Preview Face Coverage"),[this](){if(IsBody()) Preview(7);else Status=TEXT("Select Body Skin first.");});
        Button(TEXT("Preview Face SDF"),[this](){if(IsBody()) Preview(8);else Status=TEXT("Select Body Skin first.");});
        Button(TEXT("Final"),[this](){Preview(0);});
        Help(TEXT("Face SDF texture / Body Skin only. Clear to restore the built-in texture."));
        Box->AddSlot().AutoHeight()[SNew(SObjectPropertyEntryBox).AllowedClass(UTexture2D::StaticClass())
            .IsEnabled_Lambda([this](){return IsBody();})
            .ObjectPath_Lambda([this](){auto* Tex=FaceTexture();return Tex?Tex->GetPathName():FString();})
            .OnObjectChanged_Lambda([this](const FAssetData& Asset){AssignFaceSDF(Cast<UTexture2D>(Asset.GetAsset()));})];
        Help(TEXT("Face SDF generator   /   Shadow boundary"));
        Help(TEXT("X runs from chin to forehead. Y moves the boundary from left to right. Drag points, double-click to add, right-click to remove. The grayscale preview shows the draft, not the assigned texture."));
        auto BoundaryEditor=SNew(SVRLFaceCurve);
        Button(TEXT("Generate and Apply Anatomical SDF"),[this,BoundaryEditor](){
            if(GEditor->PlayWorld || !IsBody() || !FaceFrame()){Status=TEXT("Calibrate the face skin in edit mode first.");return;}
            bool Built=false;
            Status=FitProjection(FaceFrame(),&BoundaryEditor.Get(),&Built);
            if(Built)GenerateFaceSDF(BoundaryEditor->Curve);
        });
        Help(TEXT("Generate and Apply creates a new texture immediately. Save All to keep it. For manual changes, preview the curve below before baking."));
        Button(TEXT("Preview Anatomical Curve Only"),[this,BoundaryEditor](){
            if(GEditor->PlayWorld || !IsBody() || !FaceFrame()){Status=TEXT("Calibrate the face skin in edit mode first.");return;}
            Status=FitProjection(FaceFrame(),&BoundaryEditor.Get());
        });
        Help(TEXT("Use a neutral expression. Calibrate first, then build a curve from the nose and cheeks. Drag points to refine it. The assigned texture stays unchanged until you generate a new one."));
        Box->AddSlot().AutoHeight().Padding(2)[BoundaryEditor];
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(TEXT("Contour Smoothness")))]
            +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(0.f).MaxValue(1.f).Delta(.01f)
                .Value_Lambda([BoundaryEditor](){return BoundaryEditor->Curve.Smoothness;})
                .OnBeginSliderMovement_Lambda([BoundaryEditor](){BoundaryEditor->Remember();})
                .OnValueChanged_Lambda([BoundaryEditor](float V){BoundaryEditor->SetSmoothness(V);})
                .OnValueCommitted_Lambda([BoundaryEditor](float V,ETextCommit::Type){if(V!=BoundaryEditor->Curve.Smoothness){BoundaryEditor->Remember();BoundaryEditor->SetSmoothness(V);}})]];
        Help(TEXT("Load Curve first to edit an existing SDF. Cyan shows manual points, gold shows the smoothed contour. Zero follows the original curve. Generate to apply the shape. Shadow Softness changes the transition live."));
        Button(TEXT("Fit Facial Details to Draft"),[this,BoundaryEditor](){
            if(GEditor->PlayWorld || !IsBody() || !FaceFrame()){Status=TEXT("Calibrate a face first.");return;}
            auto Sample=SNew(SVRLFaceCurve);
            bool Built=false;
            Status=FitProjection(FaceFrame(),&Sample.Get(),&Built);
            if(Built){
                auto Draft=BoundaryEditor->Curve;
                Draft.Detail=Sample->Curve.Detail;
                Draft.NoseHeight=Sample->Curve.NoseHeight;
                Draft.Center=Sample->Curve.Center;
                BoundaryEditor->Replace(Draft);
                Status=Draft.Detail.Lips>0?TEXT("Details fitted. Original control points retained. Generate to apply."):TEXT("No reliable lip crease. Set Lip Height and Lip Definition manually.");
            }
        });
        Help(TEXT("Fit details in a neutral pose. Lip Height runs from chin to forehead. Lip Width controls the vertical extent of both lips. Zero lip or chin definition removes that detail. Nose Definition 1 preserves the original nose. Generate to apply."));
        for(int I=0;I<5;++I){
            const TCHAR* Labels[]={TEXT("Nose Definition"),TEXT("Lip Definition"),TEXT("Lip Height"),TEXT("Lip Width"),TEXT("Chin Definition")};
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(Labels[I]))]
                +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(I==3?.005f:0.f).MaxValue(I==3?.08f:I==2?1.f:2.f).Delta(I==2 || I==3?.001f:.01f)
                    .Value_Lambda([BoundaryEditor,I](){return BoundaryEditor->Curve.Detail.Control(I);})
                    .OnBeginSliderMovement_Lambda([BoundaryEditor](){BoundaryEditor->Remember();})
                    .OnValueChanged_Lambda([BoundaryEditor,I](float V){BoundaryEditor->SetDetail(I,V);})
                    .OnValueCommitted_Lambda([BoundaryEditor,I](float V,ETextCommit::Type){if(V!=BoundaryEditor->Curve.Detail.Control(I)){BoundaryEditor->Remember();BoundaryEditor->SetDetail(I,V);}})]];
        }
        auto Inputs=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[Inputs];
        for(int I=0;I<3;I++){
            Inputs->AddSlot().Padding(2)[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(T(I==0?TEXT("Height"):I==1?TEXT("Boundary"):TEXT("Tangent")))]
                +SVerticalBox::Slot().AutoHeight()[SNew(SSpinBox<float>).MinValue(I==2?-64.f:0.f).MaxValue(I==2?64.f:1.f).Delta(.001f)
                    .Value_Lambda([BoundaryEditor,I](){return BoundaryEditor->Value(I);})
                    .OnBeginSliderMovement_Lambda([BoundaryEditor](){BoundaryEditor->Remember();})
                    .OnValueChanged_Lambda([BoundaryEditor,I](float V){BoundaryEditor->Set(I,V);})
                    .OnValueCommitted_Lambda([BoundaryEditor,I](float V,ETextCommit::Type){if(V!=BoundaryEditor->Value(I)){BoundaryEditor->Remember();BoundaryEditor->Set(I,V);}})]];
        }
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().Padding(2)[SNew(SButton).Text(T(TEXT("Undo Edit"))).OnClicked_Lambda([BoundaryEditor](){BoundaryEditor->Undo();return FReply::Handled();})]
            +SHorizontalBox::Slot().Padding(2)[SNew(SButton).Text(T(TEXT("Reset Curve"))).OnClicked_Lambda([BoundaryEditor](){BoundaryEditor->Replace(FVRLFaceBoundary());return FReply::Handled();})]
            +SHorizontalBox::Slot().Padding(2)[SNew(SButton).Text(T(TEXT("Load Curve"))).OnClicked_Lambda([this,BoundaryEditor](){
                FVRLFaceBoundary Saved;
                if(Saved.Load(FaceTexture())){BoundaryEditor->Replace(Saved);Status=TEXT("Loaded curve from the assigned texture.");}
                else Status=TEXT("No stored curve. Use Reset Curve for the built-in shape.");
                return FReply::Handled();})]];
        Button(TEXT("Generate and assign Face SDF"),[this,BoundaryEditor](){GenerateFaceSDF(BoundaryEditor->Curve);});
        Help(TEXT("Each generation creates a new 512 x 512 half-float texture in VRL/FaceSDF. All users of this material instance share the change. Save All to keep it. Load Curve reads the assigned asset after switching characters."));
        Field(TEXT("Shadow softness"),TEXT("FaceSoftness"),.001f,.25f,-1,true);
        Help(TEXT("Match Material Shadows uses the shared palette. Set the face ramp position here and the body ramp position under Shadows & Boundary."));
        Field(TEXT("Projection Width"),TEXT("FaceWidth"),.5f,14,-1,true);
        Field(TEXT("Projection Height"),TEXT("FaceHeight"),.5f,14,-1,true);
        Field(TEXT("Horizontal Shift"),TEXT("FaceShiftX"),-3,3,-1,true);
        Field(TEXT("Vertical Shift"),TEXT("FaceShiftY"),-3,3,-1,true);
        Field(TEXT("Depth Shift"),TEXT("FaceDepth"),-3,3,-1,true);
        Field(TEXT("Shadow strength"),TEXT("FaceWeight"),0,1);
        Field(TEXT("Shadow offset"),TEXT("FaceOffset"),-.5f,.5f);
        Field(TEXT("Vertical Influence"),TEXT("VerticalInfluence"),0,1);
        Section(2,TEXT("Dynamic Facial SDF"),TEXT("mouth speech lips jaw morph viseme animation"));
        Help(TEXT("Select a calibrated face. Use an anatomical SDF with lip detail. Play a clip with mouth morphs or use the two-second preview. Save the level to keep settings."));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsEnabled_Lambda([this](){return FaceFrame() && !GEditor->PlayWorld;})
            .IsChecked_Lambda([this](){auto* F=FaceFrame();return F && F->DynamicFacialSDF?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){
                if(auto* F=FaceFrame()){
                    FScopedTransaction Tx(T(TEXT("Toggle Dynamic Facial SDF")));
                    F->Modify();F->DynamicFacialSDF=V==ECheckBoxState::Checked;
                    if(F->DynamicFacialSDF)LinkMouth(F);else F->Refresh();
                }
            })[SNew(STextBlock).Text(T(TEXT("Enable Dynamic Facial SDF")))]];
        Button(TEXT("Auto Detect Morph Targets"),[this](){
            if(auto* F=FaceFrame();F && !GEditor->PlayWorld){FScopedTransaction Tx(T(TEXT("Detect mouth shapes")));F->Modify();LinkMouth(F);}
            else Status=TEXT("Select a calibrated face in edit mode.");
        });
        Box->AddSlot().AutoHeight()[SNew(STextBlock).Text_Lambda([this](){
            auto* F=FaceFrame();return F?T(FString::Printf(TEXT("%d mouth shapes | Preview: %s"),F->MouthCount(),*F->PreviewMouthName().ToString())):T(TEXT("Calibrate Face SDF first."));
        })];
        auto MouthField=[this,&Box](const TCHAR* Label,float UVRLFaceFrame::*Key,float Max){
            IndexControl(Label);
            Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
                +SHorizontalBox::Slot()[SNew(STextBlock).Text(T(Label))]
                +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(0.f).MaxValue(Max).Delta(.005f)
                    .IsEnabled_Lambda([this](){auto* F=FaceFrame();return F && F->DynamicFacialSDF && !GEditor->PlayWorld;})
                    .Value_Lambda([this,Key](){auto* F=FaceFrame();return F?F->*Key:0.f;})
                    .OnBeginSliderMovement_Lambda([this](){Drag=MakeUnique<FScopedTransaction>(T(TEXT("Adjust mouth motion")));})
                    .OnEndSliderMovement_Lambda([this](float){Drag.Reset();})
                    .OnValueChanged_Lambda([this,Key](float V){
                        if(auto* F=FaceFrame();F && F->*Key!=V){
                            FScopedTransaction Tx(T(TEXT("Edit mouth motion")),!Drag.IsValid());
                            F->Modify();F->*Key=V;F->Refresh();
                        }
                    })]];
        };
        MouthField(TEXT("Lip Motion Strength"),&UVRLFaceFrame::LipMotionStrength,2);
        MouthField(TEXT("Lip Volume"),&UVRLFaceFrame::LipVolume,2);
        MouthField(TEXT("Jaw Influence"),&UVRLFaceFrame::JawInfluence,2);
        MouthField(TEXT("Expression Smoothing (s)"),&UVRLFaceFrame::ExpressionSmoothing,.3f);
        Button(TEXT("Debug Mouth Preview"),[this](){PreviewSpeech();});
        Section(3,TEXT("Stylized Lighting Controller"),TEXT("key directional sun fill rim studio daylight sunset night real-time cast shadow depth bias"));
        FDetailsViewArgs LightArgs;
        LightArgs.bAllowSearch=false;
        LightArgs.bShowOptions=false;
        LightArgs.bHideSelectionTip=true;
        LightArgs.NameAreaSettings=FDetailsViewArgs::HideNameArea;
        LightArgs.bUpdatesFromSelection=false;
        LightingDetails=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(LightArgs);
        LightingDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P){
            return P.Property.GetOwnerClass()==UVRLLightingController::StaticClass();
        }));
        BindLighting();
        Help(TEXT("The key is a scene Directional Light. Atmosphere Sun Light Index 0 takes priority, then the brightest visible directional light. Fill and rim affect all VRL Toon surfaces."));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).Text_Lambda([this](){
            return T(FString(TEXT("Key Light: "))+(LightingKey.IsValid()?LightingKey->GetActorLabel():TEXT("None")));
        })];
        Button(TEXT("Find Scene Main Light"),[this](){
            BindLighting();
            if(LightingKey.IsValid()){
                GEditor->SelectNone(false,true,false);
                GEditor->SelectActor(LightingKey.Get(),true,true);
            }
        });
        auto LightParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return LightingKey.IsValid()?EVisibility::Collapsed:EVisibility::Visible;});
        LightParent->AddSlot().AutoHeight()[Box];
        Button(TEXT("Create Directional Key Light"),[this](){LightingAction(-3);});
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return LightingKey.IsValid() && !LightingRig.IsValid()?EVisibility::Visible:EVisibility::Collapsed;});
        LightParent->AddSlot().AutoHeight()[Box];
        Help(TEXT("Adding the controller stores the current key without changing it. All Toon materials will follow the scene key. Use a Movable light for runtime adjustments."));
        Button(TEXT("Add Lighting Controller"),[this](){LightingAction(-2);});
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return LightingRig.IsValid()?EVisibility::Visible:EVisibility::Collapsed;});
        LightParent->AddSlot().AutoHeight()[Box];
        Help(TEXT("Presets change the scene key and both Toon lights. Use Ctrl+Z to undo. Preset intensities use Unity values in Unreal lux. Check scene exposure after switching presets."));
        auto RigRow=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[RigRow];
        const TCHAR* RigNames[]={TEXT("Studio"),TEXT("Daylight"),TEXT("Sunset"),TEXT("Night")};
        for(int32 I=0;I<4;++I)
            RigRow->AddSlot().FillWidth(1).Padding(1)[SNew(SButton).Text(T(RigNames[I])).HAlign(HAlign_Center)
                .OnClicked_Lambda([this,I](){LightingAction(I);return FReply::Handled();})];
        Button(TEXT("Focus Cast Shadow on Target"),[this](){
            auto* Rig=LightingRig.Get();
            if(!Rig || !Target.IsValid() || GEditor->PlayWorld){Status=TEXT("Choose a character root and add a Lighting Controller first.");return;}
            FScopedTransaction Tx(T(TEXT("Focus real-time cast shadow")));
            Rig->Modify();Rig->ShadowFocus=Target.Get();Rig->bRealTimeCastShadow=true;
            Rig->Refresh();GEditor->RedrawLevelEditingViewports();
            Status=TEXT("Shadow focus: ")+Target->GetActorLabel()+TEXT(". Save the level to keep this binding.");
        });
        Help(TEXT("Real-time Cast Shadow uses one directional depth capture. Enable Cast Shadows on the key and caster. Set Shadow Strength under Key Light. Keep Capture Width around the character and raise Depth Bias if the surface shadows itself. Clean Face and Match Face protect their regions."));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Additional Lights — Up to four visible Point, Spot or other Directional Lights contribute automatically. Adjust their color, intensity and range in the level. Only the key casts real-time shadows on Toon materials.")))];
        Box->AddSlot().AutoHeight()[LightingDetails.ToSharedRef()];
        Button(TEXT("Restore Original Key"),[this](){LightingAction(-1);});
        Help(TEXT("Yaw offsets follow the key. Elevation is measured from the horizon. Width follows surface normals. For pixel width use Rendering > Screen Space Rim Light. Restore Original Key keeps the current fill and rim."));
        Box=LightParent;
        Section(3,TEXT("Material Lighting"),TEXT("key xyz copy snapshot"));
        Help(TEXT("Light XYZ applies when no scene lighting controller is active. Copy takes a snapshot. Ambient Fill adds a flat Body Skin offset. Leave it at 0 for sky lighting alone."));
        Button(TEXT("Copy Selected Directional Light"),[this](){CopyLight();});
        Field(TEXT("Light X"),TEXT("LightWS"),-1,1,0);
        Field(TEXT("Light Y"),TEXT("LightWS"),-1,1,1);
        Field(TEXT("Light Z"),TEXT("LightWS"),-1,1,2);
        Field(TEXT("Key Strength"),TEXT("KeyStrength"),0,3,-1,true);
        Field(TEXT("Ambient Fill"),TEXT("Fill"),0,1,-1,true);
        FDetailsViewArgs EdgeArgs;
        EdgeArgs.bAllowSearch=false;
        EdgeArgs.bShowOptions=false;
        EdgeArgs.bHideSelectionTip=true;
        EdgeArgs.NameAreaSettings=FDetailsViewArgs::HideNameArea;
        EdgeArgs.bUpdatesFromSelection=false;
        EdgeDetails=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(EdgeArgs);
        EdgeDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P){
            return P.Property.GetOwnerClass()==AVRLInnerOutline::StaticClass() && P.Property.GetMetaData(TEXT("Category"))==TEXT("Inner Outline") && P.Property.GetFName()!=TEXT("bInnerOutline");
        }));
        RimDetails=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(EdgeArgs);
        RimDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P){
            return P.Property.GetOwnerClass()==AVRLInnerOutline::StaticClass() && P.Property.GetMetaData(TEXT("Category"))==TEXT("Screen Space Rim Light") && P.Property.GetFName()!=TEXT("bScreenRim");
        }));
        ContactDetails=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(EdgeArgs);
        ContactDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P){
            return P.Property.GetOwnerClass()==AVRLInnerOutline::StaticClass() && P.Property.GetMetaData(TEXT("Category"))==TEXT("Contact Shadow") && P.Property.GetFName()!=TEXT("bContactShadow");
        }));
        BloomDetails=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(EdgeArgs);
        BloomDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P){
            return P.Property.GetOwnerClass()==AVRLInnerOutline::StaticClass() && P.Property.GetMetaData(TEXT("Category"))==TEXT("Stylized Bloom") && P.Property.GetFName()!=TEXT("bStylizedBloom");
        }));
        GradeDetails=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(EdgeArgs);
        GradeDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P){
            return P.Property.GetOwnerClass()==AVRLInnerOutline::StaticClass() && P.Property.GetMetaData(TEXT("Category"))==TEXT("Stylized Color Grading") && P.Property.GetFName()!=TEXT("bColorGrading");
        }));
        BindEdges();
        Section(4,TEXT("Performance Scalability Settings"),TEXT("quality low medium high cinematic resolution GPU performance"));
        auto QualityRow=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[QualityRow];
        const TCHAR* QualityLabels[]={TEXT("Low"),TEXT("Medium"),TEXT("High"),TEXT("Cinematic")};
        for(int I=0;I<4;++I){
            QualityRow->AddSlot().FillWidth(1).Padding(1)[SNew(SButton)
                .HAlign(HAlign_Center).Text(T(QualityLabels[I]))
                .ButtonColorAndOpacity_Lambda([this,I]()->FSlateColor{
                    return FSlateColor((Inner.IsValid()?Inner->Quality:EVRLQuality::High)==EVRLQuality(I)?
                        FLinearColor(.14f,.45f,.8f):FLinearColor::White);
                })
                .OnClicked_Lambda([this,I](){
                    if(!GEditor || GEditor->PlayWorld)return FReply::Handled();
                    FScopedTransaction Tx(T(TEXT("Set VRL rendering quality")));
                    BindEdges();
                    if(!Inner.IsValid())ToggleScreenEffect(nullptr,ECheckBoxState::Checked);
                    if(Inner.IsValid()){
                        Inner->Modify();
                        Inner->SetVRLQuality(EVRLQuality(I));
                        GEditor->RedrawLevelEditingViewports();
                    }
                    return FReply::Handled();
                })];
        }
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            switch(Inner.IsValid()?Inner->Quality:EVRLQuality::High){
            case EVRLQuality::Low:return T(TEXT("128 px in game. Contact Shadow and Stylized Bloom paused."));
            case EVRLQuality::Medium:return T(TEXT("256 px in game. Contact Shadow paused."));
            case EVRLQuality::Cinematic:return T(TEXT("1024 px in game. Dynamic hair shadows refresh every frame."));
            default:return T(TEXT("512 px in game. All configured screen effects available."));
            }
        })];
        Help(TEXT("Save the level to keep this quality. Test hair resolution in Play. Paused effects keep their settings."));
        auto EffectToggle=[this,&Box](bool Rim){
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this,Rim](){return Inner.IsValid() && (Rim?Inner->bScreenRim:Inner->bInnerOutline) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this,Rim](ECheckBoxState V){
                ToggleScreenEffect(Rim?&AVRLInnerOutline::bScreenRim:&AVRLInnerOutline::bInnerOutline,V);
            })[SNew(STextBlock).Text(T(Rim?TEXT("Screen Space Rim Light"):TEXT("Inner Outline")))]];
        };
        Section(4,TEXT("Rendering Debug View"),TEXT("base color world normal shadow face sdf specular rim light UV checker emission hair mask overlap"));
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.35f)[SNew(STextBlock).Text(T(TEXT("View")))]
            +SHorizontalBox::Slot()[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::ViewMenu)
                .ButtonContent()[SNew(STextBlock).Text_Lambda([this](){return T(Views[ViewIndex].Name);})]]];
        Box->AddSlot().AutoHeight()[SNew(SHorizontalBox).Visibility_Lambda([this](){return ViewIndex==7?EVisibility::Visible:EVisibility::Collapsed;})
            +SHorizontalBox::Slot().FillWidth(.35f)[SNew(STextBlock).Text(T(TEXT("Tiles")))]
            +SHorizontalBox::Slot()[SNew(SSpinBox<int32>).MinValue(2).MaxValue(128).Value_Lambda([this](){return CheckerTiles;})
                .OnValueChanged_Lambda([this](int32 N){CheckerTiles=N;SyncView(0);if(GEditor)GEditor->RedrawLevelEditingViewports();})]];
        Box->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){return T(Views[ViewIndex].Hint);})];
        Section(4,TEXT("Hair Transparency Pass"),TEXT("bangs eyebrows feature reveal"));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return Inner.IsValid() && Inner->bHairTransparency ? ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){ToggleScreenEffect(&AVRLInnerOutline::bHairTransparency,V);})
            [SNew(STextBlock).Text(T(TEXT("Hair Transparency")))]];
        Help(TEXT("In Hair > Hair Transparency assign Bangs to the fringe and a feature type to each eye or brow slot. Set Inner Outline > Debug View to Final. Save the level to keep changes."));
        Section(4,TEXT("Contact Shadow"),TEXT("depth ray collar shadow"));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return Inner.IsValid() && Inner->bContactShadow ? ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){ToggleScreenEffect(&AVRLInnerOutline::bContactShadow,V);})
            [SNew(STextBlock).Text(T(TEXT("Contact Shadow")))]];
        Help(TEXT("Rotate the main Directional Light and look under a collar or between overlapping Toon surfaces. Use Final in Inner Outline. Ray Length and Depth Range are in meters. Adjust Contact Shadow Receive under Material > Shadows & Boundary."));
        Box->AddSlot().AutoHeight()[SNew(SBox).Visibility_Lambda([this](){return Inner.IsValid() && Inner->bContactShadow ? EVisibility::Visible:EVisibility::Collapsed;})[ContactDetails.ToSharedRef()]];
        Section(4,TEXT("Stylized Bloom"),TEXT("emission glow threshold halo"));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return Inner.IsValid() && Inner->bStylizedBloom ? ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){ToggleScreenEffect(&AVRLInnerOutline::bStylizedBloom,V);})
            [SNew(STextBlock).Text(T(TEXT("Stylized Bloom")))]];
        Help(TEXT("Emission Only uses visible Toon emission. Enable Material > Emission and try Threshold 0 for dim colors. Turn Emission Only off to include bright scene colors, sky and highlights. Set Inner Outline > Debug View to Final."));
        Box->AddSlot().AutoHeight()[SNew(SBox).Visibility_Lambda([this](){return Inner.IsValid() && Inner->bStylizedBloom ? EVisibility::Visible:EVisibility::Collapsed;})[BloomDetails.ToSharedRef()]];
        Section(4,TEXT("Stylized Color Grading"),TEXT("character only layers contrast exposure saturation presets"));
        Box->AddSlot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return Inner.IsValid() && Inner->bColorGrading ? ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){ToggleScreenEffect(&AVRLInnerOutline::bColorGrading,V);})
            [SNew(STextBlock).Text(T(TEXT("Stylized Color Grading")))]];
        auto GradeParent=Box;
        Box=SNew(SVerticalBox).Visibility_Lambda([this](){return Inner.IsValid() && Inner->bColorGrading?EVisibility::Visible:EVisibility::Collapsed;});
        GradeParent->AddSlot().AutoHeight()[Box];
        Help(TEXT("Try Night to check the mask. Character Only grades visible Toon surfaces. Leave Character Layers empty for all characters or enter Actor Layers or Actor Tags on a character root. Turn Character Only off to include the sky and bloom. Use Final in Inner Outline."));
        const TCHAR* Looks[]={TEXT("Neutral"),TEXT("Anime"),TEXT("Pastel"),TEXT("Sunset"),TEXT("Night"),TEXT("Cinematic")};
        for(int32 RowIndex=0;RowIndex<2;++RowIndex){
            auto PresetRow=SNew(SHorizontalBox);
            Box->AddSlot().AutoHeight()[PresetRow];
            for(int32 Col=0;Col<3;++Col){
                const int32 LookIndex=RowIndex*3+Col;
                PresetRow->AddSlot().FillWidth(1).Padding(2)[SNew(SButton).Text(T(Looks[LookIndex])).HAlign(HAlign_Center)
                    .OnClicked_Lambda([this,LookIndex](){
                        if(Inner.IsValid()){
                            FScopedTransaction Tx(T(TEXT("Apply Color Grading Preset")));
                            Inner->Modify();
                            Inner->ApplyGradePreset(LookIndex);
                            GradeDetails->ForceRefresh();
                            GEditor->RedrawLevelEditingViewports();
                        }
                        return FReply::Handled();
                    })];
            }
        }
        Box->AddSlot().AutoHeight()[GradeDetails.ToSharedRef()];
        Help(TEXT("Reduce Strength to blend with the original. Neutral resets the look and preserves the layer selection."));
        Box=GradeParent;
        Section(4,TEXT("Screen Space Rim Light"),TEXT("silhouette direction edge depth light"));
        EffectToggle(true);
        Help(TEXT("Lights visible Toon surfaces. Start at 3 px. Main Light follows the brightest visible Directional Light. Manual uses 0 degrees for right and 90 for top. Save the level to keep changes."));
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text(T(TEXT("Set Inner Outline > Debug View to Final to see the rim.")))
            .Visibility_Lambda([this](){return Inner.IsValid() && Inner->bScreenRim && Inner->bInnerOutline && Inner->DebugView!=EVRLEdgeView::Final ? EVisibility::Visible:EVisibility::Collapsed;})];
        Box->AddSlot().AutoHeight()[SNew(SBox).Visibility_Lambda([this](){return Inner.IsValid() && Inner->bScreenRim ? EVisibility::Visible:EVisibility::Collapsed;})[RimDetails.ToSharedRef()]];
        Section(4,TEXT("Inner Outline"),TEXT("smooth normal outline depth edges crease angle"));
        EffectToggle(false);
        Help(TEXT("Applies to Toon meshes in this level. Save the level to keep the settings. Compare Smooth Normal Outline in Debug View > Normal Edges, then return to Final. Depth Edges bypasses smoothing."));
        Box->AddSlot().AutoHeight()[SNew(SBox).Visibility_Lambda([this](){return Inner.IsValid() && Inner->bInnerOutline ? EVisibility::Visible : EVisibility::Collapsed;})[EdgeDetails.ToSharedRef()]];
        Section(4,TEXT("Body Skin Diagnostics"),TEXT("normal mask shadow ramp line boundary albedo"),false);
        Help(TEXT("Preview Body Skin slots on the selected mesh. Final restores normal shading. Uses custom primitive data index 31."));
        int32 D=0;
        for(const TCHAR* Name:{TEXT("Final"),TEXT("Albedo"),TEXT("Normals"),TEXT("Shadow Mask"),TEXT("Toon Ramp"),TEXT("Shadow Boundary"),TEXT("Skin Mask"),TEXT("Face Coverage"),TEXT("Face SDF"),TEXT("Socket Mask"),TEXT("Lid Shadow"),TEXT("Pupil Projection"),TEXT("Bangs Shadow")})
        {
            int32 I=D++;
            Button(Name,[this,I](){if(I && !IsBody()) Status=TEXT("Select a Body Skin slot first.");else {Preview(I);Status.Empty();}});
        }
        Section(4,TEXT("Environment"),TEXT("rendering exposure bloom studio"),false);
        Box->AddSlot().AutoHeight()[SNew(SEnvironment)];
        Section(5,TEXT("Shader Performance Analyzer"),TEXT("performance texture memory renderer triangles mesh materials usage estimate"));
        Help(TEXT("Choose a root. Analyze the visible model and click an asset to locate it in the Content Browser."));
        Button(TEXT("Analyze Current Model"),[this](){AnalyzeModel();});
        Box->AddSlot().AutoHeight()[SAssignNew(PerfResults,SVerticalBox).Visibility_Lambda([this](){return Target.IsValid() && ReportRoot==Target?EVisibility::Visible:EVisibility::Collapsed;})];
        Section(5,TEXT("Shader Feature Optimization"),TEXT("performance mobile standard high quality restore preview"));
        Help(TEXT("Standard disables hair flow. Mobile also disables hair rings, MatCap, cloth reflections, skin shading amount and stylized specular. Alpha clipping and culling stay unchanged. Shared materials affect all users."));
        Help(TEXT("High Quality restores only values reduced by this window and still unchanged. Save a character preset before editing. Use Ctrl+Z to undo a batch."));
        auto Tiers=SNew(SHorizontalBox);
        Box->AddSlot().AutoHeight()[Tiers];
        for(int I=0;I<3;I++){
            Tiers->AddSlot().Padding(1)[SNew(SButton).HAlign(HAlign_Center).Text(T(I==0?TEXT("Mobile"):I==1?TEXT("Standard"):TEXT("High Quality")))
                .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(QualityTier==I?FLinearColor(.12f,.36f,.65f):FLinearColor::White);})
                .OnClicked_Lambda([this,I](){QualityTier=I;ReviewQuality(false);return FReply::Handled();})];
        }
        Box->AddSlot().AutoHeight().Padding(2,4)[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return SharedQuality?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){SharedQuality=V==ECheckBoxState::Checked;ReviewQuality(false);})
            [SNew(STextBlock).Text(T(TEXT("Include shared rendering effects")))]];
        Help(TEXT("Shared effects affect the entire level. Standard also disables contact shadows and normal smoothing. Mobile disables additional screen effects. Include them again to restore."));
        Button(TEXT("Preview Changes"),[this](){ReviewQuality(false);});
        Box->AddSlot().AutoHeight()[SAssignNew(QualityResults,SVerticalBox).Visibility_Lambda([this](){return Target.IsValid() && Target==PlanRoot?EVisibility::Visible:EVisibility::Collapsed;})];
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SButton).HAlign(HAlign_Center).Text(T(TEXT("Apply Previewed Changes")))
            .IsEnabled_Lambda([this](){return Target.IsValid() && Target==PlanRoot && PendingChanges.Num()>0;})
            .OnClicked_Lambda([this](){ReviewQuality(true);return FReply::Handled();})];
        Section(6,TEXT("Character Preset Manager"),TEXT("save load role auto match character lighting rendering"));
        Help(TEXT("Choose a root with active Toon materials. Review target roles before saving. Match by asset, name or unique role. Skip keeps a target unchanged. Shared materials affect all users."));
        Help(TEXT("Character preset"));
        Box->AddSlot().AutoHeight()[SNew(SObjectPropertyEntryBox).AllowedClass(UVRLCharacterPreset::StaticClass())
            .ObjectPath_Lambda([this](){return CharacterStyle.IsValid()?CharacterStyle->GetPathName():FString();})
            .OnObjectChanged_Lambda([this](const FAssetData& A){CharacterStyle.Reset(Cast<UVRLCharacterPreset>(A.GetAsset()));Rematch();})];
        Button(TEXT("Auto Match Again"),[this](){SyncStyles();Rematch();});
        Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            if(StyleRows.IsEmpty())return T(TEXT("Apply Toon or exit Original comparison to list materials."));
            return T(FString::Printf(TEXT("Target role   /   Apply from     (%d of %d matched)"),MatchedCount(),StyleRows.Num()));
        })];
        Box->AddSlot().AutoHeight()[SAssignNew(MappingBox,SVerticalBox)];
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SCheckBox).IsChecked_Lambda([this](){return WithLighting?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){WithLighting=V==ECheckBoxState::Checked;})[SNew(STextBlock).Text(T(TEXT("Include scene lighting")))]];
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SCheckBox).IsChecked_Lambda([this](){return WithFX?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState V){WithFX=V==ECheckBoxState::Checked;})[SNew(STextBlock).Text(T(TEXT("Include shared rendering effects")))]];
        Help(TEXT("Optional settings affect the whole level. Character layers, debug views and the original key backup stay unchanged."));
        Button(TEXT("Save New Character Preset"),[this](){PresetAction(true,true);});
        Button(TEXT("Apply Character Preset"),[this](){PresetAction(false,true);});
        Section(6,TEXT("Material Presets"),TEXT("graphic toon style save load skin"));
        Help(TEXT("Preserve base texture, tint, masks, UVs, alpha, culling and face calibration. Ramp and MatCap textures are shared. Outline values apply to existing VRL outlines."));
        Button(TEXT("Apply Graphic Toon look to selected materials"),[this](){PresetAction(false,false,true,true);});
        Help(TEXT("Material preset / Content > VRL > Presets"));
        Box->AddSlot().AutoHeight()[SNew(SObjectPropertyEntryBox).AllowedClass(UVRLMaterialPreset::StaticClass())
            .ObjectPath_Lambda([this](){return MaterialStyleAsset.IsValid()?MaterialStyleAsset->GetPathName():FString();})
            .OnObjectChanged_Lambda([this](const FAssetData& A){MaterialStyleAsset.Reset(Cast<UVRLMaterialPreset>(A.GetAsset()));})];
        Button(TEXT("Save current material as new preset"),[this](){PresetAction(true,false);});
        Button(TEXT("Apply preset to current material"),[this](){PresetAction(false,false);});
        Button(TEXT("Apply preset to all selected stylized materials"),[this](){PresetAction(false,false,true);});
        Section(6,TEXT("Local Skin Preset"),TEXT("legacy body skin"),false);

        Help(TEXT("One local Body Skin preset. Saving replaces the previous preset. Textures and light direction stay unchanged."));
        Button(TEXT("Save Skin Preset"),[this](){Style(true);});
        Button(TEXT("Load Skin Preset"),[this](){Style(false);});

        Sections->InsertSlot(0).AutoHeight()[SAssignNew(Shortcuts,SVerticalBox)];
        FilterTools(FString());
        CaptureTestLayout();
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLNavigationTest"))){
            bool Good=true;
            const bool Old=Basic;
            for(bool Simple:{false,true}){
                Basic=Simple;
                for(int I=0;I<9;++I){Navigate(I);Good&=VisibleCount>0;}
            }
            Navigate(0);
            FilterTools(TEXT("hair transparency"));Good&=VisibleCount>=2;
            FilterTools(TEXT("Lip Motion Strength"));Good&=VisibleCount==1;
            FilterTools(TEXT("HairRingSoftness"));Good&=VisibleCount==1;
            FilterTools(TEXT("not-a-vrl-parameter"));Good&=VisibleCount==0;
            Basic=Old;Navigate(0);
            auto SavedPins=SavedControls;
            if(Controls.Num()){
                SavedControls.Reset();
                SavedControls.Add(Controls[0].Id);
                Favorites=true;
                FilterTools(FString());
                Good&=ShortcutCount==1;
                FilterTools(TEXT("not-a-vrl-parameter"));
                Good&=ShortcutCount==0;
                SavedControls=MoveTemp(SavedPins);
                Navigate(0);
            }else Good=false;
            for(auto& G:Groups)if(G.Name==TEXT("Normal Editing")){
                if(auto Area=G.Area.Pin()){
                    const bool Expanded=Area->IsExpanded();
                    Area->SetExpanded(false);
                    FilterTools(G.Name);
                    Good&=Area->IsExpanded();
                    FilterTools(FString());
                    Good&=!Area->IsExpanded();
                    Area->SetExpanded(Expanded);
                }else Good=false;
            }
            UE_LOG(LogTemp,Display,TEXT("VRL navigation and favorites %s, %d groups"),Good?TEXT("PASS"):TEXT("FAIL"),Groups.Num());
        }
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
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLSplitTest")))OpenSplit(GEditor->GetSelectedActors()->GetTop<AActor>());
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLDebugTest"))) SetGlobalDebug(11);
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLRampTest"))){
            UseSelected();Pinned=true;
            if(Current() && NewRamp(false)){
                auto* R=RampBar->Ramp();
                if(R && R->Stops.Num()==4){
                    RampBar->Add(.25f);
                    RampBar->MoveStop(.3f);
                    RampBar->Change([](FVRLRampStop& S){S.Edge=EVRLRampEdge::Hard;});
                    const bool Hard=RampTexture()->Filter==TF_Nearest && R->Sample(.29f)==R->Stops[0].RGB && R->Stops.Num()==5;
                    RampBar->Remove();
                    const bool Reset=RampTexture()->Filter==TF_Bilinear && R->Stops.Num()==4;
                    NewRamp(true);
                    RampBar->Cycle(1);
                    RampBar->MoveStop(.35f);
                    RampBar->Change([](FVRLRampStop& S){S.Width=.5f;});
                    auto* Copy=RampBar->Ramp();
                    if(Hard && Reset && R!=Copy && R->Stops[1].Position==.48f && Copy && Copy->Stops[1].Position==.35f &&
                       Copy->Sample(.1f)==Copy->Stops[0].RGB && Read(TEXT("RampStrength"),-1)==1)
                        UE_LOG(LogTemp,Display,TEXT("VRLRamp editing PASS"));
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
                        auto* Hair=It->FindComponentByClass<USkeletalMeshComponent>();
                        PendingFrame=FaceFrame();
                        PendingHair=Hair->GetMaterial(0);
                        FVRLHairPart Part;Part.Mesh=Hair;Part.Slots.Add(0);
                        if(FParse::Param(FCommandLine::Get(),TEXT("VRLSlotTest"))){
                            if(auto* Root=It->GetAttachParentActor())Target=Root;
                            auto Selected=HairMatches(BangsMaterial());
                            UE_LOG(LogTemp,Display,TEXT("VRLBangs %s"),*HairList());
                            BindDynamicHair(Selected);
                        }else if(FParse::Param(FCommandLine::Get(),TEXT("VRLLiveTest")))BindDynamicHair({Part});
                        else BakeBangs({Part});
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
#if WITH_DEV_AUTOMATION_TESTS
                SampleAtlasForTest();
#endif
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
                if(FParse::Param(FCommandLine::Get(),TEXT("VRLAnatomyTest"))){
                    auto TestCurve=SNew(SVRLFaceCurve);
                    const FString Message=FitProjection(FaceFrame(),&TestCurve.Get());
                    UE_LOG(LogTemp,Display,TEXT("VRL anatomy %s %s"),*Message,*TestCurve->Curve.Serialize());
                    if(TestCurve->Curve.Keys.Num()==9 && Current()->IsAsset() && FParse::Param(FCommandLine::Get(),TEXT("VRLBakeFaceFixture"))){
                        GenerateFaceSDF(TestCurve->Curve);
                    }else if(TestCurve->Curve.Keys.Num()==9){
                        auto* Temp=NewObject<UTexture2D>(GetTransientPackage(),NAME_None,RF_Transient);
                        TestCurve->Curve.Bake(Temp);
                        AssignFaceSDF(Temp);
                    }
                }
                Preview(7);
                break;
            }
        }
#if WITH_DEV_AUTOMATION_TESTS
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLLiveSkinTest"))){
            UseSelected();
            Pinned=true;
            Batch(EVRLBatch::Sync);
            for(auto Item:Choices()){
                Pick(Item);
                if(!IsBody() || Read(TEXT("FaceWeight"),-1)<=0)continue;
                auto ReadBody=[this](){
                    for(auto Other:Choices()){
                        auto* Mat=Other.Part->GetMaterial(Other.Index);
                        float Value=0;
                        if(Mat!=Current() && FVRLBatch::SkinBase(Mat) && Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("BodySoftness")),Value))return Value;
                    }
                    return -1.f;
                };
                float Initial=Read(TEXT("FaceSoftness"),-1);
                if(!FMath::IsNearlyEqual(Initial,ReadBody()))break;
                Drag=MakeUnique<FScopedTransaction>(T(TEXT("Test linked face shading")));
                Write(TEXT("FaceSoftness"),-1,.121f);
                bool First=FMath::IsNearlyEqual(ReadBody(),.121f);
                Write(TEXT("FaceSoftness"),-1,.153f);
                bool Second=FMath::IsNearlyEqual(ReadBody(),.153f);
                Drag.Reset();
                GEditor->UndoTransaction();
                bool Undo=FMath::IsNearlyEqual(Initial,ReadBody()) && FMath::IsNearlyEqual(Initial,Read(TEXT("FaceSoftness"),-1));
                UE_LOG(LogTemp,Display,TEXT("LiveSkin drag %d %d undo %d initial %f"),First,Second,Undo,Initial);
                break;
            }
        }
#endif
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLPanelTest")))
        {
            UseSelected();
            Pinned=true;
            for (auto Item:Choices())
            {
                Pick(Item);
                if(!IsBody()) continue;
                SlotsMenu();
                for(int32 I=0;I<9;I++) Navigate(I);
                Navigate(0);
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
        // Include soft-loaded rendering assets without modifying the host project settings on disk.
        if(IsRunningCookCommandlet()){
            auto& Paths=GetMutableDefault<UProjectPackagingSettings>()->DirectoriesToAlwaysCook;
            if(!Paths.ContainsByPredicate([](const FDirectoryPath& P){return P.Path==TEXT("/VRLStylized/Core");}))
                Paths.AddDefaulted_GetRef().Path=TEXT("/VRLStylized/Core");
        }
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
        if(auto Window=SplitWindow.Pin()) Window->RequestDestroyWindow();
        if (auto Tab=OpenTab.Pin()) Tab->RequestCloseTab();
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabId);
    }
};
}
IMPLEMENT_MODULE(VRL::FEditorModule, VRLStylizedEditor)











