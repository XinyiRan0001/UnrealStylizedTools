// Transient components live in the editor world only for the two captures.
// No playback instance, transform or tick setting on the source actor is changed.
struct FClipPreview {
    // GLB scene imports commonly place all skinned parts beside each other.
    // Only expand a leaf inside a single co-located rig, never a mixed group.
    static AActor* CharacterRoot(AActor* Selected){
        if(!IsValid(Selected))return Selected;
        auto* Parent=Selected->GetAttachParentActor();
        auto* Part=Selected->FindComponentByClass<USkeletalMeshComponent>();
        if(!Parent || !Part || !Part->GetSkeletalMeshAsset())return Selected;
        auto* Skeleton=Part->GetSkeletalMeshAsset()->GetSkeleton();
        if(!Skeleton)return Selected;
        TArray<AActor*> Group;
        Parent->GetAttachedActors(Group,true,true);Group.Add(Parent);
        int32 Count=0;
        for(auto* Actor:Group)if(IsValid(Actor)){
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
            for(auto* M:Meshes)if(auto* Asset=M->GetSkeletalMeshAsset()){
                if(Asset->GetSkeleton()!=Skeleton || !M->GetComponentTransform().Equals(Part->GetComponentTransform(),.001))return Selected;
                ++Count;
            }
        }
        return Count>1?Parent:Selected;
    }
    static bool SharesPose(USkeletalMeshComponent* Body,USkeletalMeshComponent* Part){
        if(!Body->GetComponentTransform().Equals(Part->GetComponentTransform(),.001))return false;
        const auto& A=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
        const auto& B=Part->GetSkeletalMeshAsset()->GetRefSkeleton();
        if(B.GetNum()<2 || B.GetNum()>A.GetNum())return false;
        for(int32 i=0;i<B.GetNum();++i){
            const int32 j=A.FindBoneIndex(B.GetBoneName(i));
            if(j==INDEX_NONE || !A.GetRefBonePose()[j].Equals(B.GetRefBonePose()[i],.001))return false;
            const int32 Parent=B.GetParentIndex(i);
            if(A.GetParentIndex(j)!=(Parent==INDEX_NONE?INDEX_NONE:A.FindBoneIndex(B.GetBoneName(Parent))))return false;
        }
        return true;
    }
    int32 Followers=0;
    struct FCopy {
        bool Follow=false;
        TWeakObjectPtr<USkeletalMeshComponent> Source;
        TStrongObjectPtr<USkeletalMeshComponent> Mesh;
        TStrongObjectPtr<UVRLDeformationOutline> Strain;
    };
    struct FFrame {
        TWeakObjectPtr<UVRLFaceFrame> Source;
        TStrongObjectPtr<UVRLFaceFrame> Copy;
        TStrongObjectPtr<UMaterialInstanceDynamic> Hair;
    };
    TArray<FCopy> Copies;
    TArray<FFrame> Frames;
    TWeakObjectPtr<AActor> Root;
    TStrongObjectPtr<UAnimSequence> Clip;
    TStrongObjectPtr<UAnimSequence> Base;
    int32 BaseFrame=0;
    bool SyncBase=false;
    float Weight=1;
    FString BaseError;
    bool Additive()const{return Clip.IsValid() && Clip->IsValidAdditive();}
    int32 BaseEnd()const{return Base.IsValid()?FMath::Max(0,Base->GetNumberOfSampledKeys()-1):0;}
    float BaseAt(float At)const{
        if(!Base.IsValid())return 0;
        if(SyncBase && Length()>0)return Base->GetPlayLength()*FMath::Clamp(At/Length(),0.f,1.f);
        return FMath::Min(Base->GetPlayLength(),BaseFrame/FMath::Max(1.f,float(Base->GetSamplingFrameRate().AsDecimal())));
    }
    bool CanUseBase(UAnimSequence* Asset)const{
        if(!Asset)return true;
        if(!Asset->GetSkeleton() || Asset->AdditiveAnimType!=AAT_None)return false;
        for(auto& P:Copies)if(!P.Follow){
            auto* Mesh=P.Mesh->GetSkeletalMeshAsset();
            if(!Mesh || !Mesh->GetSkeleton() || !Mesh->GetSkeleton()->IsCompatibleForEditor(Asset->GetSkeleton()))return false;
        }
        return true;
    }
    void SetBase(UAnimSequence* Asset){
        if(!CanUseBase(Asset)){
            BaseError=TEXT("Choose a full-pose sequence compatible with the preview skeleton. The previous base is still active.");
            return;
        }
        BaseError.Reset();Base.Reset(Asset);BaseFrame=0;SyncBase=false;StartOffset.Reset();
    }
    bool EvaluateAt(USkeletalMeshComponent* M,float At){
        if(Additive()){
            auto* Instance=Cast<UVRLAdditivePreview>(M->GetAnimInstance());
            if(!Instance)return false;
            Instance->Sample(Clip.Get(),At,Base.Get(),BaseAt(At),Weight);
        }else M->SetPosition(At,false);
        M->TickAnimation(0,false);
        M->RefreshBoneTransforms();
        M->MarkRenderDynamicDataDirty();
        return true;
    }
    TArray<FAssetData> Clips;
    float Time=0,Rate=30,Speed=1;
    bool Playing=false,Loop=true,Locked=false,Resume=false;
    FString Error;
    TOptional<FVector> StartOffset;
    float Length()const{return Clip.IsValid()?Clip->GetPlayLength():0;}
    int32 End()const{return FMath::CeilToInt(Length()*Rate-.0001f);}
    int32 Frame()const{return Time>=Length()?End():FMath::RoundToInt(Time*Rate);}
    void Seek(float At){if(!Locked)Time=FMath::Clamp(At,0.f,Length());}
    void Step(int32 By){
        if(Locked)return;
        Playing=false;
        Seek(FMath::Clamp(Frame()+By,0,End())/Rate);
    }
    void Play(){
        if(Locked || !Clip.IsValid())return;
        if(!Playing && Time>=Length())Time=0;
        Playing=!Playing;
    }
    void Freeze(){
        Locked=!Locked;
        if(Locked){Resume=Playing;Playing=false;}
        else Playing=Resume;
    }
    void Advance(float Delta){
        if(!Playing || Locked)return;
        Time+=Delta*Speed;
        if(Time>=Length()){
            if(Loop && Length()>0)Time=FMath::Fmod(Time,Length());
            else {Playing=false;Time=Length();}
        }
    }
    void Detach(){
        for(auto& F:Frames)if(F.Copy->IsRegistered())F.Copy->UnregisterComponent();
        for(auto& P:Copies)if(P.Follow && P.Mesh->LeaderPoseComponent.IsValid())P.Mesh->SetLeaderPoseComponent(nullptr);
        for(auto& P:Copies)if(P.Mesh->IsRegistered())P.Mesh->UnregisterComponent();
    }
    void Stop(){
        Detach();
        for(auto& P:Copies)if(P.Strain.IsValid())P.Strain->Release();
        Base.Reset();BaseFrame=0;SyncBase=false;Weight=1;BaseError.Reset();
        Followers=0;Frames.Reset();Copies.Reset();Clip.Reset();
        Time=0;Locked=Playing=Resume=false;Error.Reset();StartOffset.Reset();
    }
    ~FClipPreview(){Stop();}
    void Actors(TArray<AActor*>& Out)const{
        if(!Root.IsValid())return;
        Root->GetAttachedActors(Out,true,true);Out.Add(Root.Get());
    }
    void Refresh(){
        Clips.Reset();
        TArray<AActor*> Parts; Actors(Parts);
        TSet<USkeleton*> Skeletons;
        for(auto* A:Parts)if(IsValid(A)){
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(A);
            for(auto* M:Meshes)if(auto* Asset=M->GetSkeletalMeshAsset())
                if(Asset->GetSkeleton())Skeletons.Add(Asset->GetSkeleton());
        }
        if(!Skeletons.Num())return;
        TArray<FAssetData> All;
        FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get().GetAssetsByClass(UAnimSequence::StaticClass()->GetClassPathName(),All,true);
        for(const auto& Item:All)for(auto* S:Skeletons)if(S->IsCompatibleForEditor(Item)){
            Clips.Add(Item);break;
        }
        Clips.Sort([](const FAssetData& A,const FAssetData& B){return A.AssetName.LexicalLess(B.AssetName);});
    }
    USkeletalMeshComponent* Find(UMeshComponent* M)const{
        if(M)for(auto& P:Copies)if(P.Source.Get()==M)return P.Mesh.Get();
        return nullptr;
    }
    void Select(UAnimSequence* Sequence){
        Stop();
        if(!Sequence)return;
        if(!Sequence->GetSkeleton() || (Sequence->AdditiveAnimType!=AAT_None && !Sequence->IsValidAdditive())){
            Error=TEXT("Check the clip skeleton and its authored additive reference settings.");return;
        }
        TArray<AActor*> Parts;Actors(Parts);
        USkeletalMeshComponent* Body=nullptr;
        for(auto* Actor:Parts)if(IsValid(Actor)){
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
            for(auto* M:Meshes)if(auto* Asset=M->GetSkeletalMeshAsset()){
                if(!M->IsRegistered() || !Asset->GetSkeleton() || !Asset->GetSkeleton()->IsCompatibleForEditor(Sequence->GetSkeleton()))continue;
                if(!Body || M->Bounds.SphereRadius>Body->Bounds.SphereRadius)Body=M;
            }
        }
        if(!Body){Error=TEXT("No compatible body. Choose a character root and a clip for its skeleton.");return;}
        TArray<FString> Skipped;
        for(auto* A:Parts)if(IsValid(A)){
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(A);
            for(auto* M:Meshes){
                auto* Asset=M->GetSkeletalMeshAsset();
                if(!Asset || !M->IsRegistered())continue;
                const bool Direct=Asset->GetSkeleton() && Asset->GetSkeleton()->IsCompatibleForEditor(Sequence->GetSkeleton());
                // Independent evaluation preserves morph curves and deformation samplers.
                const bool Follow=M!=Body && SharesPose(Body,M) && (!Direct ||
                    (Asset->GetMorphTargets().IsEmpty() && !A->FindComponentByClass<UVRLDeformationOutline>()));
                if(!Direct && !Follow){Skipped.Add(A->GetActorLabel());continue;}
                auto& P=Copies.AddDefaulted_GetRef();
                P.Source=M;
                P.Follow=Follow;
                if(Follow)++Followers;
                P.Mesh.Reset(NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient));
                P.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                P.Mesh->SetGenerateOverlapEvents(false);
                P.Mesh->SetCanEverAffectNavigation(false);
                P.Mesh->SetHiddenInGame(false);
                P.Mesh->SetSkeletalMesh(Asset);
                P.Mesh->SetForcedLOD(1);
                if(!Follow && Sequence->IsValidAdditive())P.Mesh->SetAnimInstanceClass(UVRLAdditivePreview::StaticClass());
                else P.Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                P.Mesh->SetComponentTickEnabled(false);
                P.Mesh->bDisableClothSimulation=true;
            }
        }
        if(!Copies.Num()){Error=TEXT("No compatible skeletal meshes. Check Animation Root and the clip skeleton.");return;}
        const int32 Driver=Copies.IndexOfByPredicate([Body](const FCopy& P){return P.Source.Get()==Body;});
        if(Driver==INDEX_NONE){Stop();Error=TEXT("Body unavailable. Refresh the animation root.");return;}
        Copies.Swap(0,Driver);
        if(Skipped.Num())Error=TEXT("Unmatched meshes in scene pose: ")+FString::Join(Skipped,TEXT(", "));
        Clip.Reset(Sequence);
        Rate=FMath::Max(1.f,float(Sequence->GetSamplingFrameRate().AsDecimal()));
        for(auto* A:Parts)if(IsValid(A)){
            TInlineComponentArray<UVRLFaceFrame*> Links(A);
            for(auto* Link:Links)if(auto* Target=Find(Link->Target)){
                auto& F=Frames.AddDefaulted_GetRef();
                F.Source=Link;
                F.Copy.Reset(NewObject<UVRLFaceFrame>(GetTransientPackage(),NAME_None,RF_Transient));
                F.Copy->Target=Target;
                if(Link->DynamicHair && Link->EditorMask){
                    auto* RT=NewObject<UTextureRenderTarget2D>(F.Copy.Get(),NAME_None,RF_Transient);
                    RT->ClearColor=FLinearColor::Black;RT->bAutoGenerateMips=true;
                    RT->InitCustomFormat(512,512,PF_B8G8R8A8,true);
                    RT->UpdateResourceImmediate(true);
                    F.Copy->EditorMask=RT;
                }
            }
        }
    }
    bool Sample(UWorld* World){
        if(!Clip.IsValid())return true;
        if(!Root.IsValid() || Root->GetWorld()!=World)return false;
        for(auto& P:Copies){
            auto* M=P.Source.Get();
            auto* Copy=P.Mesh.Get();
            if(!M || !M->IsRegistered() || M->GetWorld()!=World || M->GetSkeletalMeshAsset()!=Copy->GetSkeletalMeshAsset())return false;
            Copy->SetWorldTransform(M->GetComponentTransform());
            Copy->SetVisibility(M->IsVisible() && !M->GetOwner()->IsTemporarilyHiddenInEditor());
            Copy->OverrideMaterials=M->OverrideMaterials;
            Copy->OverlayMaterial=M->OverlayMaterial;
            Copy->MaterialSlotsOverlayMaterial=M->MaterialSlotsOverlayMaterial;
            if(P.Follow){
                auto* Leader=Copies[0].Mesh.Get();
                if(!Leader->IsRegistered() || !Copy->GetComponentTransform().Equals(Leader->GetComponentTransform(),.001))return false;
                Copy->SetLeaderPoseComponent(Leader,true);
            }
            Copy->RegisterComponentWithWorld(World);
            if(!P.Follow){
                if(!Additive())Copy->SetAnimation(Clip.Get());
                if(!EvaluateAt(Copy,StartOffset.IsSet()?Time:0.f))return false;
            }
            Copy->UpdateBounds();
            Copy->MarkRenderDynamicDataDirty();
            auto Values=M->GetCustomPrimitiveData().Data;
            if(Values.Num())Copy->SetCustomPrimitiveDataFloatArray(0,Values);
        }
        // Imported clips can start far from the scene bind pose. Resolve that
        // translation once for the entire character, preserving subsequent motion.
        const FTransform RootTransform=Root->GetActorTransform();
        const bool First=!StartOffset.IsSet();
        if(First){
            FVector Delta=FVector::ZeroVector;
            double Radius=0;
            bool Anchored=false;
            for(auto& P:Copies){
                auto* M=P.Source.Get();
                if(M->Bounds.SphereRadius<=Radius || M->GetNumBones()==0)continue;
                Radius=M->Bounds.SphereRadius;
                Delta=M->GetBoneTransform(0).GetLocation()-P.Mesh->GetBoneTransform(0).GetLocation();
            }
            for(auto& F:Frames)if(auto* Link=F.Source.Get()){
                auto* C=F.Copy->Target.Get();
                if(!Link->Target || !C->DoesSocketExist(Link->HeadBone) || (!Link->bUseAnchors && (!C->DoesSocketExist(Link->LeftEye) || !C->DoesSocketExist(Link->RightEye))))continue;
                auto Mid=[Link](USkeletalMeshComponent* M){
                    if(Link->bUseAnchors)return M->GetSocketTransform(Link->HeadBone).TransformPosition((Link->LocalA+Link->LocalB)*.5);
                    return (M->GetSocketLocation(Link->LeftEye)+M->GetSocketLocation(Link->RightEye))*.5;
                };
                Delta=Mid(Link->Target)-Mid(C);
                Anchored=true;
                Radius=Link->Target->Bounds.SphereRadius;
                break;
            }
            StartOffset=RootTransform.InverseTransformVector((Anchored || Delta.Size()>.5*Radius)?Delta:FVector::ZeroVector);
        }
        const FVector Shift=RootTransform.TransformVector(StartOffset.GetValue());
        for(auto& P:Copies){
            auto* M=P.Mesh.Get();
            if(!Shift.IsNearlyZero())M->AddWorldOffset(Shift,false,nullptr,ETeleportType::TeleportPhysics);
            if(!P.Follow && First && Time>0){
                if(!EvaluateAt(M,Time))return false;
            }
            M->UpdateBounds();
            // Transient meshes do not get a world tick before the two captures.
            // Build the proxy from the sampled pose and corrected world transform.
            M->MarkRenderStateDirty();
            bool Sampled=false;
            TInlineComponentArray<UVRLDeformationOutline*> Samplers(P.Source->GetOwner());
            for(auto* Sampler:Samplers)if(Sampler->Target==P.Source.Get() && Sampler->bEnabled){
                if(!P.Strain.IsValid())P.Strain.Reset(NewObject<UVRLDeformationOutline>(GetTransientPackage(),NAME_None,RF_Transient));
                P.Strain->CopySettings(Sampler);
                P.Strain->Smoothing=0;
                Sampled=P.Strain->Sample(M,.2f);break;
            }
            if(!Sampled && P.Strain.IsValid())P.Strain->Release();
        }
        for(auto& F:Frames){
            auto* Link=F.Source.Get();
            if(!Link)continue;
            auto* C=F.Copy.Get();
            C->bUseAnchors=Link->bUseAnchors;C->LocalA=Link->LocalA;C->LocalB=Link->LocalB;C->LocalUp=Link->LocalUp;
            C->CopyMouthSettings(*Link);
            C->HeadBone=Link->HeadBone;C->LeftEye=Link->LeftEye;C->RightEye=Link->RightEye;
            C->NeckBone=Link->NeckBone;C->FlipForward=Link->FlipForward;C->FollowLight=Link->FollowLight;
            C->NormalReceivers.Reset();
            for(auto& Receiver:Link->NormalReceivers)if(auto* M=Find(Receiver.Get())){
                TArray<float> Empty;Empty.Init(0,12);
                M->SetCustomPrimitiveDataFloatArray(0,Empty);
                C->NormalReceivers.Add(M);
            }
            C->HairSlot=Link->HairSlot;
            auto* Hair=Find(Link->HairSource.Get());
            C->HairSource=Hair?static_cast<UMeshComponent*>(Hair):Link->HairSource.Get();
            C->CasterMaterial=Link->CasterMaterial;
            C->HairParts=Link->HairParts;
            for(auto& Part:C->HairParts)if(auto* PreviewHair=Find(Part.Mesh.Get()))Part.Mesh=PreviewHair;
            C->DynamicHair=Link->DynamicHair && C->EditorMask && C->HairSlot>=0 && C->HairSlot<C->Target->GetNumMaterials();
            if(C->DynamicHair){
                auto* Parent=C->Target->GetMaterial(C->HairSlot);
                if(Parent && !Cast<UMaterialInstanceDynamic>(Parent)){
                    if(!F.Hair.IsValid() || F.Hair->Parent!=Parent)F.Hair.Reset(UMaterialInstanceDynamic::Create(Parent,GetTransientPackage()));
                    F.Hair->SetTextureParameterValue(TEXT("FringeLive"),C->EditorMask);
                    C->Target->SetMaterial(C->HairSlot,F.Hair.Get());
                }
            }
            C->RegisterComponentWithWorld(World);
            C->Refresh();
        }
        return true;
    }
};
