// Transient components live in the editor world only for the two captures.
// No playback instance, transform or tick setting on the source actor is changed.
struct FClipPreview {
    struct FCopy {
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
        for(auto& P:Copies)if(P.Mesh->IsRegistered())P.Mesh->UnregisterComponent();
    }
    void Stop(){
        Detach();
        for(auto& P:Copies)if(P.Strain.IsValid())P.Strain->Release();
        Frames.Reset();Copies.Reset();Clip.Reset();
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
        if(!Sequence->GetSkeleton() || Sequence->IsValidAdditive()){
            Error=TEXT("Choose a non-additive animation sequence with a skeleton.");return;
        }
        TArray<AActor*> Parts;Actors(Parts);
        int32 Skipped=0;
        for(auto* A:Parts)if(IsValid(A)){
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(A);
            for(auto* M:Meshes){
                auto* Asset=M->GetSkeletalMeshAsset();
                if(!Asset || !M->IsRegistered())continue;
                if(!Asset->GetSkeleton() || !Asset->GetSkeleton()->IsCompatibleForEditor(Sequence->GetSkeleton())){++Skipped;continue;}
                auto& P=Copies.AddDefaulted_GetRef();
                P.Source=M;
                P.Mesh.Reset(NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient));
                P.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                P.Mesh->SetGenerateOverlapEvents(false);
                P.Mesh->SetCanEverAffectNavigation(false);
                P.Mesh->SetHiddenInGame(false);
                P.Mesh->SetSkeletalMesh(Asset);
                P.Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                P.Mesh->SetComponentTickEnabled(false);
                P.Mesh->bDisableClothSimulation=true;
            }
        }
        if(!Copies.Num()){Error=TEXT("No compatible skeletal meshes. Check Animation Root and the clip skeleton.");return;}
        if(Skipped)Error=FString::Printf(TEXT("%d incompatible meshes stay in their scene pose."),Skipped);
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
            Copy->RegisterComponentWithWorld(World);
            Copy->SetAnimation(Clip.Get());
            Copy->SetPosition(StartOffset.IsSet()?Time:0.f,false);
            Copy->TickAnimation(0,false);
            Copy->RefreshBoneTransforms();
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
                Radius=Link->Target->Bounds.SphereRadius;
                break;
            }
            StartOffset=RootTransform.InverseTransformVector(Delta.Size()>.5*Radius?Delta:FVector::ZeroVector);
        }
        const FVector Shift=RootTransform.TransformVector(StartOffset.GetValue());
        for(auto& P:Copies){
            auto* M=P.Mesh.Get();
            if(!Shift.IsNearlyZero())M->AddWorldOffset(Shift,false,nullptr,ETeleportType::TeleportPhysics);
            if(First && Time>0){
                M->SetPosition(Time,false);M->TickAnimation(0,false);
                M->RefreshBoneTransforms();M->MarkRenderDynamicDataDirty();
            }
            M->UpdateBounds();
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
