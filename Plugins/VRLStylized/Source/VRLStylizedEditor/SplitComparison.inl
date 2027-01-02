// Both captures use the same camera, pose and render settings.
static constexpr const TCHAR* SourceKey=TEXT("VRL.OriginalMaterial");
static bool IsToonSurface(UMaterialInterface* M){
    if(!M || !M->GetMaterial())return false;
    const FString Path=M->GetMaterial()->GetPathName();
    return Path==TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin") ||
        Path==TEXT("/VRLStylized/Core/M_VRLToon.M_VRLToon") || Path==TEXT("/VRLStylized/Core/M_VRLToon_Auto.M_VRLToon_Auto");
}
static FString RecordedSource(UMaterialInterface* M){
    return M->GetPackage()->GetMetaData().GetValue(M,SourceKey);
}
static UMaterialInterface* SlotDefault(UMeshComponent* Mesh,int32 Index){
    if(auto* Static=Cast<UStaticMeshComponent>(Mesh))
        return Static->GetStaticMesh()?Static->GetStaticMesh()->GetMaterial(Index):nullptr;
    if(auto* Skin=Cast<USkinnedMeshComponent>(Mesh)){
        auto* Asset=Skin->GetSkinnedAsset();
        if(Asset && Asset->GetMaterials().IsValidIndex(Index))return Asset->GetMaterials()[Index].MaterialInterface;
    }
    return nullptr;
}

// Avoid SetMaterial (transactions, parameter cache edits, and physics updates).
// CaptureScene flushes the deferred proxy rebuild before submitting its view.
struct FSplitSlotState {
    UMeshComponent* Mesh;
    TArray<TObjectPtr<UMaterialInterface>> Saved,Before,Overlays;
    UMaterialInterface* Overlay;
    explicit FSplitSlotState(UMeshComponent* Part):Mesh(Part),Saved(Part->OverrideMaterials),Before(Saved),
        Overlays(Part->MaterialSlotsOverlayMaterial),Overlay(Part->OverlayMaterial){}
    void Apply(bool Original,bool Shadow){
        Mesh->OverrideMaterials=Original?Before:Saved;
        if(Original && !Shadow)Mesh->MaterialSlotsOverlayMaterial.Reset();
        else Mesh->MaterialSlotsOverlayMaterial=Overlays;
        Mesh->OverlayMaterial=Original && !Shadow?nullptr:Overlay;
        Mesh->MarkRenderStateDirty();
    }
};

// Hold component ticks without editing animation assets or serialized animation flags.
struct FSplitPose {
    struct FPart {
        TWeakObjectPtr<USkeletalMeshComponent> Mesh;
        bool Tick,Cloth;
    };
    TArray<FPart> Parts;
    void Release(){
        for(auto& P:Parts)if(auto* M=P.Mesh.Get()){
            if(P.Tick)M->SetComponentTickEnabled(true);
            if(P.Cloth)M->ResumeClothingSimulation();
        }
        Parts.Reset();
    }
    ~FSplitPose(){Release();}
    void Hold(AActor* Root){
        Release();
        if(!Root)return;
        TArray<AActor*> Actors;
        Root->GetAttachedActors(Actors,true,true);
        Actors.Add(Root);
        for(auto* Actor:Actors){
            if(!IsValid(Actor))continue;
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
            for(auto* M:Meshes){
                if(!M->IsRegistered() || !M->GetSkinnedAsset())continue;
                const bool Tick=M->IsComponentTickEnabled(),Cloth=!M->IsClothingSimulationSuspended();
                Parts.Add(FPart{M,Tick,Cloth});
                if(Tick)M->SetComponentTickEnabled(false);
                if(Cloth)M->SuspendClothingSimulation();
            }
        }
    }
};

// Publish the same key to UE lighting and Toon (including manual LightWS slots).
// Both are restored before the level viewport is drawn.
struct FSplitLightScope {
    UDirectionalLightComponent* Sun=nullptr;
    UMaterialParameterCollectionInstance* Rig=nullptr;
    FQuat Rotation=FQuat::Identity;
    FLinearColor OldDir,OldKey;
    explicit FSplitLightScope(ADirectionalLight* Key,float Yaw,float Elevation){
        if(!Key)return;
        Sun=Key->FindComponentByClass<UDirectionalLightComponent>();
        if(!Sun)return;
        Rotation=Sun->GetComponentQuat();
        const FVector Axis=FRotator(Elevation,Yaw,0).Vector();
        Sun->SetWorldRotation(FRotator(-Elevation,Yaw+180,Rotation.Rotator().Roll));
        if(auto* Collection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/VRLStylized/Core/MPC_VRLLighting.MPC_VRLLighting"))){
            auto* Instance=Key->GetWorld()->GetParameterCollectionInstance(Collection);
            if(Instance && Instance->GetVectorParameterValue(TEXT("RigDirection"),OldDir) && Instance->GetVectorParameterValue(TEXT("RigKey"),OldKey)){
                Rig=Instance;
                Rig->SetVectorParameterValue(TEXT("RigDirection"),FLinearColor(Axis.X,Axis.Y,Axis.Z,1));
                if(OldDir.A<.5f)Rig->SetVectorParameterValue(TEXT("RigKey"),FLinearColor::White);
                Rig->UpdateRenderState(false);
            }
        }
    }
    ~FSplitLightScope(){
        if(Sun)Sun->SetWorldRotation(Rotation);
        if(Rig){
            Rig->SetVectorParameterValue(TEXT("RigDirection"),OldDir);
            Rig->SetVectorParameterValue(TEXT("RigKey"),OldKey);
            Rig->UpdateRenderState(false);
        }
    }
};

#include "AnimationPreview.inl"
class SVRLSplitImage final: public SLeafWidget {
    TStrongObjectPtr<UTextureRenderTarget2D> Images[2];
    FSlateBrush Brushes[2];
    TStrongObjectPtr<USceneCaptureComponent2D> PreviewCapture;
    int32 TestFrames=0;
    TArray<FTransform> TestBones;
    TMap<USkeletalMeshComponent*,TArray<FVector3f>> TestPoints;
    float TestTime=0;
    TWeakObjectPtr<AActor> Target;
    TWeakObjectPtr<UCameraComponent> Camera;
    TMap<FString,TWeakObjectPtr<UMaterialInterface>> Sources;
    double Next=0,Aspect=1;
    bool Ready=false;
    FVector2D Extent(const FGeometry& G)const{
        const FVector2D S=G.GetLocalSize();
        return FVector2D(Aspect,1)*FMath::Min(S.X/Aspect,S.Y);
    }
    void DragLine(const FGeometry& G,const FPointerEvent& E){
        FVector2D Size=Extent(G);
        FVector2D P=G.AbsoluteToLocal(E.GetScreenSpacePosition())-(FVector2D(G.GetLocalSize())-Size)*.5;
        Split=FMath::Clamp(float(Horizontal?P.Y/FMath::Max(1.,Size.Y):P.X/FMath::Max(1.,Size.X)),0.f,1.f);
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    void Fail(const TCHAR* Why){Ready=false;Notice=Why;}
    void Render(){
        if(!GEditor || GEditor->PlayWorld){Fail(TEXT("Return to the editor to compare materials."));return;}
        AActor* Root=Target.Get();
        UWorld* World=GEditor->GetEditorWorldContext().World();
        if(!Root || !World || Root->GetWorld()!=World){Fail(TEXT("Choose a model in Setup and reopen Before / After."));return;}
        FMinimalViewInfo ViewInfo;
        bool Post=true;
        if(UseCamera){
            auto* Cam=Camera.Get();
            if(!Cam || Cam->GetWorld()!=World){Fail(TEXT("Choose a source camera."));return;}
            Cam->GetCameraView(0,ViewInfo);
        }else{
            auto* Client=GCurrentLevelEditingViewportClient;
            if(!Client || !Client->Viewport || !Client->IsPerspective()){Fail(TEXT("Open a perspective level viewport or choose Camera."));return;}
            FIntPoint Size=Client->Viewport->GetSizeXY();
            if(Size.GetMin()<1){Fail(TEXT("Show the level viewport or choose Camera."));return;}
            ViewInfo.Location=Client->GetViewLocation();
            ViewInfo.Rotation=Client->GetViewRotation();
            ViewInfo.FOV=Client->ViewFOV;
            ViewInfo.AspectRatio=float(Size.X)/Size.Y;
            Post=Client->EngineShowFlags.PostProcessing;
        }
        TArray<AActor*> Parts;
        Root->GetAttachedActors(Parts,true,true);
        Parts.Add(Root);
        ON_SCOPE_EXIT { Anim.Detach(); };
        if(!Anim.Sample(World)){
            Anim.Stop();Anim.Error=TEXT("The preview hierarchy changed. Refresh and select the clip again.");
            Fail(TEXT("Animation preview stopped."));return;
        }
        TArray<FSplitSlotState> Changes;
        int32 Recorded=0,Defaults=0,Missing=0;
        FString Warning;
        if(Shadow){
            if(auto* Debug=FindObject<UMaterialParameterCollection>(nullptr,TEXT("/VRLStylized/Core/MPC_VRLDebug.MPC_VRLDebug"))){
                FLinearColor Settings;
                if(World->GetParameterCollectionInstance(Debug)->GetVectorParameterValue(TEXT("VRLDebugSettings"),Settings) && Settings.R>.5f)
                    Warning=TEXT("Return Rendering Debug View to Final first.");
            }
        }
        for(auto* Actor:Parts){
            if(!IsValid(Actor))continue;
            TInlineComponentArray<UMeshComponent*> Components(Actor);
            for(auto* Part:Components){
                if(!Part->IsRegistered() || (!Part->IsA<USkinnedMeshComponent>() && !Part->IsA<UStaticMeshComponent>()))continue;
                auto* ScenePart=Part;
                if(auto* Copy=Anim.Find(Part))Part=Copy;
                FSplitSlotState State(Part);
                bool Changed=false;
                for(int32 I=0;I<Part->GetNumMaterials();++I){
                    auto* Styled=Part->GetMaterial(I);
                    if(!IsToonSurface(Styled))continue;
                    if(Shadow){
                        if(Styled->GetMaterial()->GetName()!=TEXT("M_VRLBodySkin"))continue;
                        float Weight=0,Strength=0,Enabled=0,Preview=0;
                        Styled->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FaceWeight")),Weight);
                        Styled->GetScalarParameterValue(FMaterialParameterInfo(TEXT("ArtPreview")),Preview);
                        Styled->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeEnabled")),Enabled);
                        Styled->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeStrength")),Strength);
                        const auto& Data=Part->GetCustomPrimitiveData().Data;
                        if(Data.Num()<24 || FVector(Data[16],Data[17],Data[18]).IsNearlyZero())continue;
                        if(Warning.IsEmpty()){
                            if(Preview>.5f)Warning=TEXT("Set Material Preview to Final.");
                            else if(Weight<=0)Warning=TEXT("Enable Face SDF and raise Shadow Strength in Face & Eyes > Face shading.");
                            else if(Enabled<.5f || Strength<=0)Warning=TEXT("Enable Bangs Shadow and raise its strength. Bind Dynamic Hair or assign a baked mask.");
                        }
                        auto& Cached=FaceCopies.FindOrAdd(Styled);
                        auto* ParentMID=Cast<UMaterialInstanceDynamic>(Styled);
                        if(!Cached.IsValid())Cached.Reset(UMaterialInstanceDynamic::Create(ParentMID?ParentMID->Parent.Get():Styled,GetTransientPackage()));
                        if(ParentMID)Cached->CopyParameterOverrides(ParentMID);
                        Cached->SetScalarParameterValue(TEXT("FringeEnabled"),0);
                        if(State.Before.Num()<=I)State.Before.SetNum(I+1);
                        State.Before[I]=Cached.Get();
                        Changed=true;
                        continue;
                    }
                    FString Path=RecordedSource(ScenePart->GetMaterial(I));
                    UMaterialInterface* Source=nullptr;
                    if(auto* Backup=Cast<UVRLMaterialBackup>(ScenePart->GetAssetUserDataOfClass(UVRLMaterialBackup::StaticClass()))){
                        if(auto* Entry=Backup->Slots.Find(I);Entry && Entry->Applied==ScenePart->GetMaterial(I))Source=Entry->Original;
                    }
                    if(!Source && !Path.IsEmpty()){
                        auto& Weak=Sources.FindOrAdd(Path);
                        if(!Weak.IsValid())Weak=LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn);
                        Source=Weak.Get();
                    }
                    if(!Source || IsToonSurface(Source)){
                        Source=SlotDefault(Part,I);
                        if(!Source || IsToonSurface(Source)){++Missing;continue;}
                        ++Defaults;
                    }else ++Recorded;
                    if(State.Before.Num()<=I)State.Before.SetNum(I+1);
                    State.Before[I]=Source;
                    Changed=true;
                }
                if(Changed)Changes.Add(MoveTemp(State));
            }
        }
        if(!Changes.Num()){Fail(Shadow?TEXT("Choose the character root and calibrate Face shading on a Body Skin slot."):TEXT("No matching originals. Choose the character root and apply Toon to a slot."));return;}
        Aspect=FMath::Clamp(double(ViewInfo.AspectRatio),.1,10.);
        int32 Width=FMath::RoundToInt(960*FMath::Min(Aspect,1.));
        int32 Height=FMath::RoundToInt(Width/Aspect);
        for(int32 I=0;I<2;++I){
            if(!Images[I].IsValid() || Images[I]->SizeX!=Width || Images[I]->SizeY!=Height){
                Images[I].Reset(NewObject<UTextureRenderTarget2D>(GetTransientPackage(),NAME_None,RF_Transient));
                Images[I]->InitCustomFormat(Width,Height,PF_B8G8R8A8,false);
                Images[I]->UpdateResourceImmediate(true);
                Brushes[I].SetResourceObject(Images[I].Get());
                Brushes[I].DrawAs=ESlateBrushDrawType::Image;
            }
        }
        if(!PreviewCapture.IsValid())
            PreviewCapture.Reset(NewObject<USceneCaptureComponent2D>(GetTransientPackage(),NAME_None,RF_Transient));
        auto* Capture=PreviewCapture.Get();
        Capture->bCaptureEveryFrame=false;
        Capture->bCaptureOnMovement=false;
        Capture->CaptureSource=SCS_FinalColorLDR;
        Capture->SetCameraView(ViewInfo);
        Capture->PostProcessSettings=ViewInfo.PostProcessSettings;
        Capture->PostProcessBlendWeight=ViewInfo.PostProcessBlendWeight;
        Capture->ShowFlags.SetPostProcessing(PostMode==0?Post:PostMode==1);
        FSplitLightScope PreviewLight(OverrideKey?Key.Get():nullptr,Yaw,Elevation);
        Capture->HiddenComponents.Reset();
        // Capture-only eye proxies belong exclusively to the feature mask pass.
        for(TActorIterator<AVRLInnerOutline> FX(World);FX;++FX)
            FX->HideFeatureCopies(Capture);
        for(auto& P:Anim.Copies)Capture->HideComponent(P.Source.Get());
        Capture->RegisterComponentWithWorld(World);
        ON_SCOPE_EXIT { Capture->UnregisterComponent(); Capture->HiddenComponents.Reset(); Capture->TextureTarget=nullptr; };
        {
            ON_SCOPE_EXIT { for(auto& State:Changes)State.Apply(false,Shadow); };
            for(auto& State:Changes)State.Apply(true,Shadow);
            Capture->TextureTarget=Images[0].Get();
            Capture->CaptureScene();
        }
        Capture->TextureTarget=Images[1].Get();
        Capture->CaptureScene();
        Ready=true;
        Notice=FString::Printf(TEXT("%s  |  Saved originals: %d   Mesh defaults: %d   Skipped: %d"),*Root->GetActorLabel(),Recorded,Defaults,Missing);
        if(Shadow)Notice=Warning.IsEmpty()?TEXT("Face SDF isolates face lighting. SDF + Bangs adds the current fringe shadow."):Warning;
        if(Anim.Clip.IsValid() && !Anim.Error.IsEmpty())Notice=Anim.Error+TEXT("  |  ")+Notice;
        if(Pose.Parts.Num())Notice=FString::Printf(TEXT("Pose frozen (%d)  |  "),Pose.Parts.Num())+Notice;
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLSplitTest")) && Anim.Clip.IsValid()){
            TArray<FTransform> Bones;
            int32 Synced=0;
            for(auto& P:Anim.Copies){
                if(P.Follow){
                    if(P.Mesh->LeaderPoseComponent.Get()==Anim.Copies[0].Mesh.Get())++Synced;
                    continue;
                }
                Bones.Append(P.Mesh->GetComponentSpaceTransforms());
                auto* Layer=Cast<UVRLAdditivePreview>(P.Mesh->GetAnimInstance());
                if(FMath::IsNearlyEqual(Layer?Layer->SampleTime:P.Mesh->GetPosition(),Anim.Time,.001f))++Synced;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("VRLPartTest"))){
                for(auto& P:Anim.Copies){
                    auto* Part=P.Mesh.Get();
                    auto* Data=Part->GetSkeletalMeshRenderData();
                    if(!Data || !Data->LODRenderData.Num())continue;
                    auto& Lod=Data->LODRenderData[0];
                    auto* Skin=Part->GetSkinWeightBuffer(0);
                    if(!Skin || !Skin->GetDataVertexBuffer()->GetWeightData() || !Lod.StaticVertexBuffers.PositionVertexBuffer.GetVertexData())continue;
                    TArray<FMatrix44f> Matrices;
                    Part->GetCurrentRefToLocalMatrices(Matrices,0);
                    if(!Matrices.Num())continue;
                    TArray<FVector3f> Points;
                    USkinnedMeshComponent::ComputeSkinnedPositions(Part,Points,Matrices,Lod,*Skin);
                    auto& Prev=TestPoints.FindOrAdd(Part);
                    float Delta=0;
                    if(Prev.Num()==Points.Num())for(int32 i=0;i<Points.Num();++i)Delta=FMath::Max(Delta,(Points[i]-Prev[i]).Size());
                    Prev=MoveTemp(Points);
                    UE_LOG(LogTemp,Display,TEXT("VRLPart step=%d mesh=%s linked=%d vertices=%d delta=%.5f"),TestFrames,*P.Source->GetOwner()->GetActorLabel(),P.Follow,Prev.Num(),Delta);
                }
                for(auto& F:Anim.Frames){
                    auto* Link=F.Copy.Get();
                    UE_LOG(LogTemp,Display,TEXT("VRLPart camera=%s eye=%s source=%s offset=%s"),*ViewInfo.Location.ToString(),*Link->Target->GetSocketLocation(Link->LeftEye).ToString(),*F.Source->Target->GetSocketLocation(Link->LeftEye).ToString(),*Anim.StartOffset.GetValue().ToString());
                }
            }
            int32 Moved=0;
            if(Bones.Num()==TestBones.Num())for(int32 I=0;I<Bones.Num();++I)if(!Bones[I].Equals(TestBones[I],.0001f))++Moved;
            TestBones=MoveTemp(Bones);
            UE_LOG(LogTemp,Display,TEXT("VRLClip frame=%d seconds=%.4f synced=%d/%d moved=%d locked=%d yaw=%.2f"),Anim.Frame(),Anim.Time,Synced,Anim.Copies.Num(),Moved,Anim.Locked,Yaw);
            if(TestFrames==0){
                Anim.Step(1);ensureAlways(Anim.Frame()==1);Anim.Step(-1);ensureAlways(Anim.Frame()==0);
                Anim.Loop=false;Anim.Play();Anim.Advance(Anim.Length()+1);ensureAlways(!Anim.Playing && Anim.Frame()==Anim.End());
                Anim.Loop=true;Anim.Play();Anim.Advance(Anim.Length()+.01f);ensureAlways(Anim.Time<.02f);
                Anim.Seek(Anim.Length()*.4f);
            }else if(TestFrames==1){
                TogglePose();TestTime=Anim.Time;Anim.Step(-1);
            }else ensureAlways(TestTime==Anim.Time && !Moved && Anim.Locked);
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLSplitTest")) && ++TestFrames==4){
            UE_LOG(LogTemp,Display,TEXT("VRLSplit %s %s %s"),*Notice,*Images[0]->GetPathName(),*Images[1]->GetPathName());
            if(Shadow && !Anim.Clip.IsValid()){
                for(const auto& P:Pose.Parts)if(P.Mesh.IsValid())ensureAlways(!P.Mesh->IsComponentTickEnabled());
                UE_LOG(LogTemp,Display,TEXT("VRLShadow frozen=%d yaw=%.2f elevation=%.2f"),Pose.Parts.Num(),Yaw,Elevation);
                Pose.Release();ResetLight();
            }
            Paused=true;
        }
    }
public:
    bool Horizontal=false,Swapped=false,Labels=true,Paused=false,UseCamera=false;
    float Split=.5f;
    int32 PostMode=0;
    FString Notice;
    SLATE_BEGIN_ARGS(SVRLSplitImage){} SLATE_END_ARGS()
    void Construct(const FArguments&){}
    FSplitPose Pose;
    FClipPreview Anim;
    void ChangeRoot(AActor* Actor){
        if(!Target.IsValid()){Anim.Stop();return;}
        if(!Actor)Actor=Target.Get();
        if(Actor && Actor!=Target.Get() && !Actor->IsAttachedTo(Target.Get())){
            Anim.Error=TEXT("Choose the comparison target or one of its children.");return;
        }
        SelectClip(nullptr);Anim.Root=Actor;Anim.Refresh();
    }
    void SelectClip(UAnimSequence* Asset){
        Pose.Release();FaceCopies.Reset();Anim.Select(Asset);Live();
    }
    TSharedRef<SWidget> ClipMenu(){
        FMenuBuilder Menu(true,nullptr);
        for(auto& Data:Anim.Clips){
            Menu.AddMenuEntry(T(Data.AssetName.ToString()),T(Data.GetObjectPathString()),FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this,&SVRLSplitImage::ChooseAsset,Data)));
        }
        if(!Anim.Clips.Num())Menu.AddWidget(SNew(STextBlock).Text(T(TEXT("No compatible sequences. Check the root and refresh."))),FText());
        return Menu.MakeWidget();
    }
    void ChooseAsset(FAssetData Item){SelectClip(Cast<UAnimSequence>(Item.GetAsset()));}
    bool Frozen()const{return Anim.Locked || Pose.Parts.Num()>0;}
    TWeakObjectPtr<ADirectionalLight> Key;
    TMap<TWeakObjectPtr<UMaterialInterface>,TStrongObjectPtr<UMaterialInstanceDynamic>> FaceCopies;
    bool Shadow=false,OverrideKey=false,Spin=false;
    float Yaw=0,Elevation=0,Speed=22;
    void ReadLight(){
        if(Key.IsValid()){
            auto* C=Key->FindComponentByClass<UDirectionalLightComponent>();
            if(!C)return;
            auto Angles=C->GetComponentRotation();
            Yaw=FRotator::NormalizeAxis(Angles.Yaw-180.);
            Elevation=-Angles.Pitch;
        }
    }
    void ResetLight(){
        OverrideKey=Spin=false;
        Key=Target.IsValid()?UVRLLightingController::FindKey(Target->GetWorld()):nullptr;
        ReadLight();Live();
    }
    void TogglePose(){
        if(Anim.Clip.IsValid()){Anim.Freeze();Live();return;}
        if(Pose.Parts.Num())Pose.Release();
        else if(GEditor && !GEditor->PlayWorld){
            Pose.Hold(Target.Get());
            if(Pose.Parts.IsEmpty()){Notice=TEXT("Freeze Pose needs a skeletal mesh on the target or its children.");Paused=true;return;}
        }
        Live();
    }
    AActor* ModelRoot()const{return Target.Get();}
    void SetRoot(AActor* Actor){
        Actor=FClipPreview::CharacterRoot(Actor);
        Pose.Release();FaceCopies.Reset();Target=Actor;Ready=false;ResetLight();ChangeRoot(Actor);
        if(FParse::Param(FCommandLine::Get(),TEXT("VRLShadowTest"))){
            Shadow=true;OverrideKey=Spin=true;Yaw=-63;Elevation=32;
            FString TestClip;
            if(FParse::Value(FCommandLine::Get(),TEXT("VRLClip="),TestClip)){
                for(auto& Item:Anim.Clips)if(Item.AssetName.ToString()==TestClip){ChooseAsset(Item);break;}
                if(Anim.Additive()){
                    FString BasePath;
                    if(FParse::Value(FCommandLine::Get(),TEXT("VRLBase="),BasePath)){
                        Anim.SetBase(LoadObject<UAnimSequence>(nullptr,*BasePath));
                        ensureAlways(Anim.Base.IsValid());
                        Anim.BaseFrame=Anim.BaseEnd()/3;
                        Anim.SyncBase=FParse::Param(FCommandLine::Get(),TEXT("VRLSyncBase"));
                    }
                    UE_LOG(LogTemp,Display,TEXT("VRLAdditive base=%s frame=%d sync=%d"),*GetNameSafe(Anim.Base.Get()),Anim.BaseFrame,Anim.SyncBase);
                }
                UE_LOG(LogTemp,Display,TEXT("VRLClip choices=%d selected=%s %s"),Anim.Clips.Num(),*GetNameSafe(Anim.Clip.Get()),*Anim.Error);
            }else TogglePose();
        }
    }
    void Live(){Paused=false;Next=0;Invalidate(EInvalidateWidgetReason::Paint);}
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D(480,320);}
    virtual void Tick(const FGeometry& G,double Now,float Delta) override{
        SLeafWidget::Tick(G,Now,Delta);
        if(!Target.IsValid() || !GEditor || GEditor->PlayWorld){
            Pose.Release();Anim.Stop();
            Fail(TEXT("Choose an editor character and reopen Before / After."));
            return;
        }
        if(Paused)return;
        Anim.Advance(Delta);
        if(Spin && Key.IsValid())Yaw=FRotator::NormalizeAxis(Yaw+Speed*FMath::Min(Delta,.1f));
        if(Now<Next)return;
        if(Target.IsValid() && Key.Get()!=UVRLLightingController::FindKey(Target->GetWorld()))ResetLight();
        if(!OverrideKey)ReadLight();
        Next=Now+.083;
        Render();
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    TSharedRef<SWidget> CameraMenu(){
        FMenuBuilder Menu(true,nullptr);
        if(GEditor)for(TActorIterator<AActor> It(GEditor->GetEditorWorldContext().World());It;++It){
            TInlineComponentArray<UCameraComponent*> Cameras(*It);
            for(auto* Cam:Cameras){
                TWeakObjectPtr<UCameraComponent> Weak=Cam;
                Menu.AddMenuEntry(T(It->GetActorLabel()+TEXT(" / ")+Cam->GetName()),FText(),FSlateIcon(),
                    FUIAction(FExecuteAction::CreateLambda([this,Weak](){Camera=Weak;UseCamera=true;Live();})));
            }
        }
        return Menu.MakeWidget();
    }
    FText CameraName()const{return T(UseCamera && Camera.IsValid() && Camera->GetOwner()?Camera->GetOwner()->GetActorLabel():FString(TEXT("Camera")));}
    virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override{
        if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        DragLine(G,E);return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override{
        if(!HasMouseCapture())return FReply::Unhandled();
        DragLine(G,E);return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override{return FReply::Handled().ReleaseMouseCapture();}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 L,const FWidgetStyle&,bool)const override{
        if(!Ready)return L;
        FVector2D S=Extent(G),O=(FVector2D(G.GetLocalSize())-S)*.5;
        auto Geo=[&](FVector2D P,FVector2D D){return G.ToPaintGeometry(FVector2f(D),FSlateLayoutTransform(FVector2f(P)));};
        FVector2D Cut=Horizontal?FVector2D(S.X,S.Y*Split):FVector2D(S.X*Split,S.Y);
        FSlateDrawElement::MakeBox(Out,L,Geo(O,S),&Brushes[Swapped?0:1],ESlateDrawEffect::IgnoreTextureAlpha);
        if(Split>0){
            Out.PushClip(FSlateClippingZone(G.MakeChild(FVector2f(Cut),FSlateLayoutTransform(FVector2f(O)))));
            FSlateDrawElement::MakeBox(Out,L+1,Geo(O,S),&Brushes[Swapped?1:0],ESlateDrawEffect::IgnoreTextureAlpha);
            Out.PopClip();
        }
        auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
        FVector2D Line=Horizontal?FVector2D(S.X,2):FVector2D(2,S.Y);
        FSlateDrawElement::MakeBox(Out,L+2,Geo(O+Cut-Line,Line),White);
        if(Labels)for(int32 I=0;I<2;++I){
            double Room=(Horizontal?S.Y:S.X)*(I?1-Split:Split);
            const int32 Width=Shadow?128:74;
            if(Room<(Horizontal?40:Width+16))continue;
            FVector2D P=O+FVector2D(8,8);
            if(I)P+=Horizontal?FVector2D(0,S.Y-40):FVector2D(S.X-Width-16,0);
            FSlateDrawElement::MakeBox(Out,L+3,Geo(P,FVector2D(Width,24)),White,ESlateDrawEffect::None,FLinearColor(0,0,0,.65f));
            FSlateDrawElement::MakeText(Out,L+4,Geo(P+FVector2D(9,3),FVector2D(Width-8,22)),T((I==0)!=Swapped?(Shadow?TEXT("Face SDF"):TEXT("Before")):(Shadow?TEXT("SDF + Bangs"):TEXT("After"))),FCoreStyle::GetDefaultFontStyle("Bold",10));
        }
        return L+4;
    }
};

static TWeakPtr<SWindow> SplitWindow;
static TWeakPtr<SVRLSplitImage> SplitImage;
static void OpenSplit(AActor* Root){
    if(auto Existing=SplitWindow.Pin()){
        if(auto Content=SplitImage.Pin())Content->SetRoot(Root);
        Existing->BringToFront();return;
    }
    auto Window=SNew(SWindow).Title(T(TEXT("Before / After"))).ClientSize(FVector2D(780,740)).MinWidth(560).MinHeight(500);
    auto Image=SNew(SVRLSplitImage);
    Image->SetRoot(Root);
    auto Bar=SNew(SHorizontalBox);
    auto Add=[Bar](TAttribute<FText> Name,TFunction<void()> Action){
        Bar->AddSlot().AutoWidth().Padding(2)[SNew(SButton).Text(Name).OnClicked_Lambda([Action](){Action();return FReply::Handled();})];
    };
    Add(T(TEXT("Scene")),[Image](){Image->UseCamera=false;Image->Live();});
    Bar->AddSlot().AutoWidth().Padding(2)[SNew(SComboButton).OnGetMenuContent(Image,&SVRLSplitImage::CameraMenu)
        .ButtonContent()[SNew(STextBlock).Text(Image,&SVRLSplitImage::CameraName)]];
    Add(T(TEXT("Swap")),[Image](){Image->Swapped=!Image->Swapped;Image->Invalidate(EInvalidateWidgetReason::Paint);});
    Add(TAttribute<FText>::CreateLambda([Image](){return T(Image->Horizontal?TEXT("Horizontal"):TEXT("Vertical"));}),
        [Image](){Image->Horizontal=!Image->Horizontal;Image->Invalidate(EInvalidateWidgetReason::Paint);});
    Add(TAttribute<FText>::CreateLambda([Image](){return T(Image->Labels?TEXT("Labels On"):TEXT("Labels Off"));}),
        [Image](){Image->Labels=!Image->Labels;Image->Invalidate(EInvalidateWidgetReason::Paint);});
    Add(TAttribute<FText>::CreateLambda([Image](){return T(Image->Paused?TEXT("Resume"):TEXT("Pause View"));}),
        [Image](){if(Image->Paused)Image->Live();else Image->Paused=true;});
    auto Modes=SNew(SHorizontalBox);
    auto ModeButton=[Modes,Image](bool Shadow,const TCHAR* Name){
        Modes->AddSlot().Padding(2)[SNew(SButton).HAlign(HAlign_Center).Text(T(Name))
            .ButtonColorAndOpacity_Lambda([Image,Shadow](){return Image->Shadow==Shadow?FLinearColor(.18f,.41f,.68f):FLinearColor::White;})
            .OnClicked_Lambda([Image,Shadow](){Image->Shadow=Shadow;Image->Live();return FReply::Handled();})];
    };
    ModeButton(false,TEXT("Before / After"));
    ModeButton(true,TEXT("Shadow Comparison"));
    Modes->AddSlot().AutoWidth().Padding(2)[SNew(SButton).Text_Lambda([Image](){return T(Image->Frozen()?TEXT("Unfreeze Pose"):TEXT("Freeze Pose"));})
        .ToolTipText(T(TEXT("Hold skeletal animation and cloth for this character while the camera and key light stay live.")))
        .OnClicked_Lambda([Image](){Image->TogglePose();return FReply::Handled();})];
    auto Lighting=SNew(SVerticalBox);
    Lighting->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text_Lambda([Image](){return T(Image->Key.IsValid()?FString(TEXT("Main Light - "))+Image->Key->GetActorLabel():FString(TEXT("No active directional light")));})]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Reset Light"))).OnClicked_Lambda([Image](){Image->ResetLight();return FReply::Handled();})]];
    auto Angle=[Lighting,Image](const TCHAR* Title,float* Value,float Range){
        Lighting->AddSlot().AutoHeight().Padding(0,2)[SNew(SHorizontalBox).IsEnabled_Lambda([Image](){return Image->Key.IsValid();})
            +SHorizontalBox::Slot().FillWidth(.25f)[SNew(STextBlock).Text(T(Title))]
            +SHorizontalBox::Slot()[SNew(SSlider).MinValue(-Range).MaxValue(Range).Value_Lambda([Value](){return *Value;})
                .OnValueChanged_Lambda([Image,Value](float V){*Value=V;Image->OverrideKey=true;Image->Live();})]
            +SHorizontalBox::Slot().FillWidth(.18f)[SNew(SSpinBox<float>).MinValue(-Range).MaxValue(Range).Value_Lambda([Value](){return *Value;})
                .OnValueChanged_Lambda([Image,Value](float V){*Value=V;Image->OverrideKey=true;Image->Live();})]];
    };
    Angle(TEXT("Light Yaw"),&Image->Yaw,180);
    Angle(TEXT("Light Elevation"),&Image->Elevation,90);
    Lighting->AddSlot().AutoHeight()[SNew(SHorizontalBox).IsEnabled_Lambda([Image](){return Image->Key.IsValid();})
        +SHorizontalBox::Slot()[SNew(SCheckBox).IsChecked_Lambda([Image](){return Image->Spin?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([Image](ECheckBoxState State){Image->Spin=State==ECheckBoxState::Checked;Image->OverrideKey=true;Image->Live();})
            [SNew(STextBlock).Text(T(TEXT("Auto Light Rotation")))]]
        +SHorizontalBox::Slot().AutoWidth().Padding(5,0)[SNew(STextBlock).Text(T(TEXT("Speed (degrees/s)")))]
        +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(-90).MaxValue(90).Value_Lambda([Image](){return Image->Speed;})
            .OnValueChanged_Lambda([Image](float V){Image->Speed=V;})]];
    auto Animation=SNew(SVerticalBox);
    Animation->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(.28f)[SNew(STextBlock).Text(T(TEXT("Animation Root")))]
        +SHorizontalBox::Slot()[SNew(SObjectPropertyEntryBox).AllowedClass(AActor::StaticClass())
            .ObjectPath_Lambda([Image](){return GetPathNameSafe(Image->Anim.Root.Get());})
            .OnObjectChanged_Lambda([Image](const FAssetData& A){Image->ChangeRoot(Cast<AActor>(A.GetAsset()));})]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Refresh"))).OnClicked_Lambda([Image](){Image->Anim.Refresh();return FReply::Handled();})]];
    Animation->AddSlot().AutoHeight().Padding(0,3)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(.28f)[SNew(STextBlock).Text(T(TEXT("Animation Clip")))]
        +SHorizontalBox::Slot()[SNew(SObjectPropertyEntryBox).AllowedClass(UAnimSequence::StaticClass())
            .ObjectPath_Lambda([Image](){return Image->Anim.Clip.IsValid()?Image->Anim.Clip->GetPathName():FString();})
            .OnObjectChanged_Lambda([Image](const FAssetData& A){Image->SelectClip(Cast<UAnimSequence>(A.GetAsset()));})]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SComboButton).OnGetMenuContent(Image,&SVRLSplitImage::ClipMenu)
            .ButtonContent()[SNew(STextBlock).Text_Lambda([Image](){return T(FString::Printf(TEXT("Clips (%d)"),Image->Anim.Clips.Num()));})]]];
    Animation->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([Image](){
        const auto& A=Image->Anim;
        if(!A.Error.IsEmpty() && !A.Clip.IsValid())return T(A.Error);
        if(!A.Clip.IsValid())return T(TEXT("Choose an Animation Sequence in Clips. Additive clips show Base Pose controls. If the list is empty, select a character root with a compatible skeleton or retarget the animation first."));
        return T(FString::Printf(TEXT("%d meshes   |   %d linked   |   Frame %d / %d   |   %.2f fps   |   %.2f / %.2f s%s"),A.Copies.Num(),A.Followers,A.Frame(),A.End(),A.Rate,A.Time,A.Length(),A.Locked?TEXT("   |   Frozen"):TEXT("")));
    })];
    Animation->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([Image](){
        const auto& A=Image->Anim;
        if(!A.Clip.IsValid() || !A.Copies.Num())return T(TEXT("Choose the common parent to preview clothing and hair together."));
        auto* M=A.Copies[0].Source.Get();
        return M && M->GetOwner()?T(FString::Printf(TEXT("Pose source: %s  |  %d sampled directly, %d linked to source"),*M->GetOwner()->GetActorLabel(),A.Copies.Num()-A.Followers,A.Followers)):FText::GetEmpty();
    })];
    auto LayerControls=SNew(SVerticalBox)
        .Visibility_Lambda([Image](){return Image->Anim.Additive()?EVisibility::Visible:EVisibility::Collapsed;})
        .IsEnabled_Lambda([Image](){return !Image->Anim.Locked;});
    Animation->AddSlot().AutoHeight()[LayerControls];
    LayerControls->AddSlot().AutoHeight().Padding(0,2)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(.28f)[SNew(STextBlock).Text(T(TEXT("Base Pose")))]
        +SHorizontalBox::Slot()[SNew(SObjectPropertyEntryBox).AllowedClass(UAnimSequence::StaticClass()).AllowClear(true)
            .ObjectPath_Lambda([Image](){return Image->Anim.Base.IsValid()?Image->Anim.Base->GetPathName():FString();})
            .OnObjectChanged_Lambda([Image](const FAssetData& A){Image->Anim.SetBase(Cast<UAnimSequence>(A.GetAsset()));Image->Live();})]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Reference Pose")))
            .OnClicked_Lambda([Image](){Image->Anim.SetBase(nullptr);Image->Live();return FReply::Handled();})]];
    LayerControls->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        .Visibility_Lambda([Image](){return Image->Anim.Base.IsValid()?EVisibility::Visible:EVisibility::Collapsed;})
        +SHorizontalBox::Slot().FillWidth(.28f)[SNew(STextBlock).Text(T(TEXT("Base Frame")))]
        +SHorizontalBox::Slot()[SNew(SSpinBox<int32>).MinValue(0)
            .MaxValue_Lambda([Image]()->TOptional<int32>{return Image->Anim.BaseEnd();})
            .IsEnabled_Lambda([Image](){return !Image->Anim.SyncBase;})
            .Value_Lambda([Image](){auto& A=Image->Anim;return A.SyncBase && A.Length()>0?FMath::RoundToInt(A.BaseEnd()*A.Time/A.Length()):A.BaseFrame;})
            .OnValueChanged_Lambda([Image](int32 N){auto& A=Image->Anim;A.BaseFrame=FMath::Clamp(N,0,A.BaseEnd());A.StartOffset.Reset();Image->Live();})]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SCheckBox)
            .IsChecked_Lambda([Image](){return Image->Anim.SyncBase?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([Image](ECheckBoxState State){Image->Anim.SyncBase=State==ECheckBoxState::Checked;Image->Anim.StartOffset.Reset();Image->Live();})
            [SNew(STextBlock).Text(T(TEXT("Sync Playback")))]]];
    LayerControls->AddSlot().AutoHeight().Padding(0,2)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(.28f)[SNew(STextBlock).Text(T(TEXT("Additive Weight")))]
        +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(0.f).MaxValue(1.f).Delta(.01f)
            .Value_Lambda([Image](){return Image->Anim.Weight;})
            .OnValueChanged_Lambda([Image](float V){Image->Anim.Weight=V;Image->Anim.StartOffset.Reset();Image->Live();})]];
    LayerControls->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Text_Lambda([Image](){
        const auto& A=Image->Anim;
        if(!A.BaseError.IsEmpty())return T(A.BaseError);
        return T(A.Base.IsValid()?TEXT("Pick a fixed frame or sync both clips by playback percentage. Weight 0 shows the base alone."):
            TEXT("Using the skeleton reference pose. Select a full-pose Animation Sequence to change the base."));
    })];
    auto Playback=SNew(SVerticalBox).IsEnabled_Lambda([Image](){return !Image->Anim.Locked;});
    Playback->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[SNew(SButton).HAlign(HAlign_Center).Text(T(TEXT("Prev Frame"))).OnClicked_Lambda([Image](){Image->Anim.Step(-1);Image->Live();return FReply::Handled();})]
        +SHorizontalBox::Slot()[SNew(SButton).HAlign(HAlign_Center).Text_Lambda([Image](){return T(Image->Anim.Playing?TEXT("Pause Clip"):TEXT("Play Clip"));})
            .OnClicked_Lambda([Image](){Image->Anim.Play();Image->Live();return FReply::Handled();})]
        +SHorizontalBox::Slot()[SNew(SButton).HAlign(HAlign_Center).Text(T(TEXT("Next Frame"))).OnClicked_Lambda([Image](){Image->Anim.Step(1);Image->Live();return FReply::Handled();})]
        +SHorizontalBox::Slot().AutoWidth().Padding(6,0)[SNew(SCheckBox).IsChecked_Lambda([Image](){return Image->Anim.Loop?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([Image](ECheckBoxState V){Image->Anim.Loop=V==ECheckBoxState::Checked;})[SNew(STextBlock).Text(T(TEXT("Loop")))]]];
    Playback->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[SNew(SSlider).Value_Lambda([Image](){return Image->Anim.Time/FMath::Max(.0001f,Image->Anim.Length());})
            .OnValueChanged_Lambda([Image](float V){Image->Anim.Playing=false;Image->Anim.Seek(V*Image->Anim.Length());Image->Live();})]
        +SHorizontalBox::Slot().AutoWidth().Padding(5,0)[SNew(STextBlock).Text(T(TEXT("Speed")))]
        +SHorizontalBox::Slot().FillWidth(.23f)[SNew(SSpinBox<float>).MinValue(.1f).MaxValue(2.f).Delta(.05f)
            .Value_Lambda([Image](){return Image->Anim.Speed;}).OnValueChanged_Lambda([Image](float V){Image->Anim.Speed=V;})]];
    Animation->AddSlot().AutoHeight()[SNew(SVerticalBox).Visibility_Lambda([Image](){return Image->Anim.Clip.IsValid()?EVisibility::Visible:EVisibility::Collapsed;})
        +SVerticalBox::Slot().AutoHeight()[Playback]
        +SVerticalBox::Slot().AutoHeight()[SNew(SButton).HAlign(HAlign_Center).Text(T(TEXT("Stop & Return to Scene Pose")))
            .OnClicked_Lambda([Image](){Image->SelectClip(nullptr);return FReply::Handled();})]];
    Window->SetOnWindowClosed(FOnWindowClosed::CreateLambda([Image](const TSharedRef<SWindow>&){Image->Pose.Release();Image->Anim.Stop();}));
    Window->SetContent(SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Bar]
        +SVerticalBox::Slot().AutoHeight().Padding(5,2)[SNew(SExpandableArea).InitiallyCollapsed(!Image->Anim.Clip.IsValid())
            .HeaderContent()[SNew(STextBlock).Text_Lambda([Image](){
                return T(Image->Anim.Clip.IsValid()?FString(TEXT("Animation Preview Controller  -  "))+Image->Anim.Clip->GetName():FString(TEXT("Animation Preview Controller")));})]
            .BodyContent()[Animation]]
        +SVerticalBox::Slot().AutoHeight()[Modes]
        +SVerticalBox::Slot().AutoHeight().Padding(6,2)[Lighting]
        +SVerticalBox::Slot().AutoHeight().Padding(4)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text_Lambda([Image](){
                return T(Image->PostMode==0?TEXT("Post Processing: Match Source"):Image->PostMode==1?TEXT("Post Processing: On"):TEXT("Post Processing: Off"));
            }).OnClicked_Lambda([Image](){Image->PostMode=(Image->PostMode+1)%3;Image->Live();return FReply::Handled();})]
            +SHorizontalBox::Slot().VAlign(VAlign_Center).Padding(8,0)[SNew(SSlider).Value_Lambda([Image](){return Image->Split;})
                .OnValueChanged_Lambda([Image](float V){Image->Split=V;Image->Invalidate(EInvalidateWidgetReason::Paint);})]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0)[SNew(STextBlock).Text_Lambda([Image](){return T(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100*Image->Split)));})]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(T(TEXT("Center"))).OnClicked_Lambda([Image](){Image->Split=.5f;Image->Invalidate(EInvalidateWidgetReason::Paint);return FReply::Handled();})]]
        +SVerticalBox::Slot().FillHeight(1)[Image]
        +SVerticalBox::Slot().AutoHeight().Padding(6)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([Image](){return T(Image->Notice);})]);
    SplitWindow=Window;SplitImage=Image;
    FSlateApplication::Get().AddWindow(Window);
    if(FParse::Param(FCommandLine::Get(),TEXT("VRLSplitTest"))){
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak=SplitImage,Step=0](float) mutable {
            auto Widget=Weak.Pin();
            if(!Widget)return false;
            if(!Widget->Paused)return true;
            TArray<FColor> Pixels;
            FIntVector Size;
            auto TestWindow=SplitWindow.Pin();
            TSharedRef<SWidget> Shot=Widget->Anim.Clip.IsValid() && TestWindow.IsValid()?TestWindow->GetContent():StaticCastSharedRef<SWidget>(Widget.ToSharedRef());
            if(FSlateApplication::Get().TakeScreenshot(Shot,Pixels,Size) && Pixels.Num()==Size.X*Size.Y){
                for(auto& Pixel:Pixels)Pixel.A=255;
                TArray64<uint8> Data;
                FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Data);
                FFileHelper::SaveArrayToFile(Data,*(FPaths::ProjectSavedDir()/(Widget->Anim.Clip.IsValid()?TEXT("ClipPreview.png"):Widget->Shadow?(Step?TEXT("ShadowHorizontal.png"):TEXT("ShadowVertical.png")):(Step?TEXT("SplitHorizontal.png"):TEXT("SplitVertical.png")))));
            }
            if(Widget->Anim.Clip.IsValid()){
                Widget->TogglePose();ensureAlways(Widget->Anim.Playing);
                Widget->SelectClip(nullptr);Widget->Paused=true;
                UE_LOG(LogTemp,Display,TEXT("VRLClip stopped copies=%d"),Widget->Anim.Copies.Num());
                return false;
            }
            Widget->Horizontal=true;Widget->Swapped=true;Widget->Split=.35f;
            Widget->Invalidate(EInvalidateWidgetReason::Paint);
            return ++Step<2;
        }),.12f);
    }
}
