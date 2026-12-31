// Editor snapshot. LOD0 submissions and all-mip estimates are not GPU timings.
struct FVRLPerformance
{
    int Meshes=0,Skinned=0,Slots=0,Toon=0,Cuts=0,Dynamic=0,Unknown=0,Flows=0,Layers=0;
    int64 Triangles=0,Bytes=0;
    TMap<UMaterialInterface*,int> Materials;
    TMap<UTexture*,int64> Textures;
    TMap<UMaterialInterface*,FString> Features;
    TArray<FString> Notes;
    TMap<FGuid,UTexture*> Images;
    TMap<FString,UMaterialInterface*> Signatures;
    TSet<UMaterialInterface*> Outlined;
    static float Read(UMaterialInterface* M,FName Key){
        float V=0;if(M)M->GetScalarParameterValue(FMaterialParameterInfo(Key),V);return V;
    }
    static UMaterialInstanceConstant* Editable(UMaterialInterface* M){
        if(auto* D=Cast<UMaterialInstanceDynamic>(M))M=D->Parent.Get();
        auto* MI=Cast<UMaterialInstanceConstant>(M);
        return FVRLStyles::Editable(MI)?MI:nullptr;
    }
    static TArray<UMeshComponent*> Parts(AActor* Root){
        TArray<UMeshComponent*> Result;
        if(!IsValid(Root))return Result;
        TArray<AActor*> Actors;
        Root->GetAttachedActors(Actors,true,true);Actors.Insert(Root,0);
        for(auto* A:Actors)if(IsValid(A) && !A->IsHidden() && !A->IsHiddenEd()){
            TInlineComponentArray<UMeshComponent*> All(A);
            for(auto* P:All){
                if(!IsValid(P) || !P->IsRegistered() || P->IsEditorOnly() || P->IsVisualizationComponent() || !P->IsVisible() || P->bHiddenInGame)continue;
                if(auto* S=Cast<USkinnedMeshComponent>(P);S && S->GetSkinnedAsset())Result.Add(P);
                else if(auto* Static=Cast<UStaticMeshComponent>(P);Static && Static->GetStaticMesh())Result.Add(P);
            }
        }
        return Result;
    }
    void Texture(UTexture* Tex){
        if(!IsValid(Tex) || Tex->IsA<UTextureRenderTarget>() || Textures.Contains(Tex))return;
        int64 Size=Tex->CalcTextureMemorySizeEnum(TMC_AllMips);
        Textures.Add(Tex,Size);Bytes+=Size;
        if(!Size)++Unknown;
        if(Size>=16LL*1024*1024)Notes.Add(Tex->GetName()+TEXT(" is at least 16 MiB. Review max size and compression."));
        if(Tex->Source.IsValid()){
            auto Id=Tex->Source.GetId();
            if(Id.IsValid()){
                if(auto** Old=Images.Find(Id))Notes.Add(Tex->GetName()+TEXT(" and ")+(*Old)->GetName()+TEXT(" share a source ID. Compare import settings."));
                else Images.Add(Id,Tex);
            }
        }
    }
    void Inspect(UMaterialInterface* M){
        auto* Base=M->GetMaterial();
        if(!Base)return;
        TArray<UTexture*> Used;
        M->GetUsedTextures(Used);
        for(auto* Tex:Used)Texture(Tex);
        FString Sig=FString::Printf(TEXT("%s|%d|%d|%.5f"),*Base->GetPathName(),int(M->GetBlendMode()),int(M->IsTwoSided()),M->GetOpacityMaskClipValue());
        TArray<FMaterialParameterInfo> Infos;TArray<FGuid> Ids;
        M->GetAllTextureParameterInfo(Infos,Ids);
        for(auto& K:Infos){
            UTexture* Tex=nullptr;
            if(M->GetTextureParameterValue(K,Tex)){
                Texture(Tex);Sig+=TEXT("|")+K.Name.ToString()+TEXT("=")+GetPathNameSafe(Tex);
            }
        }
        Infos.Reset();Ids.Reset();M->GetAllScalarParameterInfo(Infos,Ids);
        for(auto& K:Infos){
            float V;
            if(M->GetScalarParameterValue(K,V))Sig+=FString::Printf(TEXT("|%s=%.5f"),*K.Name.ToString(),V);
        }
        Infos.Reset();Ids.Reset();M->GetAllVectorParameterInfo(Infos,Ids);
        for(auto& K:Infos){
            FLinearColor V;
            if(M->GetVectorParameterValue(K,V))Sig+=FString::Printf(TEXT("|%s=%.5f/%.5f/%.5f/%.5f"),*K.Name.ToString(),V.R,V.G,V.B,V.A);
        }
        if(auto** Other=Signatures.Find(Sig))Notes.Add(M->GetName()+TEXT(" and ")+(*Other)->GetName()+TEXT(" have matching surface parameters. Check static switches before sharing."));
        else Signatures.Add(MoveTemp(Sig),M);
        if(!IsToonSurface(M)){Features.Add(M,Base->GetName());return;}
        Toon++;
        TArray<FString> Names;
        auto On=[M](FName K){return Read(M,K)>.5f;};
        if(M->GetBlendMode()==BLEND_Masked && Read(M,TEXT("VRLFrontCull"))!=1.f){Cuts++;Names.Add(TEXT("Alpha clip"));}
        if(Read(M,TEXT("VRLFrontCull"))>0 && M->GetBlendMode()!=BLEND_Masked)Notes.Add(M->GetName()+TEXT(" has inconsistent front culling. Review Base Shading."));
        if(On(TEXT("HairEnabled"))){
            Names.Add(TEXT("Hair"));
            if(Read(M,TEXT("HairFlowStrength"))>0){Flows++;Names.Add(TEXT("Hair flow"));}
            if(Read(M,TEXT("HairRing"))>0)Names.Add(TEXT("Hair ring"));
        }else{
            if(On(TEXT("ClothEnabled"))){Names.Add(TEXT("Cloth"));Layers++;}
            if(On(TEXT("StylizedSpecular"))){Names.Add(TEXT("Specular"));Layers++;}
        }
        if(Read(M,TEXT("SkinAmount"))>0){Names.Add(TEXT("Skin"));Layers++;}
        if(Read(M,TEXT("FaceWeight"))>0 && Base->GetName()==TEXT("M_VRLBodySkin"))Names.Add(TEXT("Face SDF"));
        if(On(TEXT("FringeEnabled")))Names.Add(TEXT("Bangs"));
        if(On(TEXT("MatCapEnabled"))){Names.Add(TEXT("MatCap"));Layers++;}
        if(On(TEXT("GlowEnabled")))Names.Add(TEXT("Emission"));
        if(On(TEXT("PaintEnabled")))Names.Add(TEXT("Shadow mask"));
        if(On(TEXT("EditNormals")))Names.Add(TEXT("Normal editing"));
        if(Outlined.Contains(M))Names.Add(TEXT("Outline"));
        if(Read(M,TEXT("RampStrength"))>0 && !On(TEXT("MaterialStyle")))Names.Add(TEXT("Ramp"));
        Features.Add(M,Names.IsEmpty()?FString(TEXT("Toon base")):FString::Join(Names,TEXT(", ")));
    }
    void Analyze(const TArray<UMeshComponent*>& Items){
        for(auto* P:Items){
            Meshes++;
            int Num=P->GetNumMaterials();
            if(Num>4)Notes.Add(FString::Printf(TEXT("%s uses %d slots. Review material splits."),*P->GetOwner()->GetActorLabel(),Num));
            if(auto* Sk=Cast<USkinnedMeshComponent>(P)){
                Skinned++;
                auto* Data=Sk->GetSkeletalMeshRenderData();
                if(Data && !Data->LODRenderData.IsEmpty())for(auto& S:Data->LODRenderData[0].RenderSections){
                    if(!S.bDisabled && P->GetMaterial(S.MaterialIndex))Triangles+=S.NumTriangles;
                }
                for(auto* Frame:TInlineComponentArray<UVRLFaceFrame*>(P->GetOwner())){
                    if(Frame->Target==Sk && Frame->DynamicHair && Frame->HasHairSource() && Frame->EditorMask &&
                        Frame->HairSlot>=0 && Frame->HairSlot<Num && Read(P->GetMaterial(Frame->HairSlot),TEXT("FringeEnabled"))>.5f)Dynamic++;
                }
            }else if(auto* SM=Cast<UStaticMeshComponent>(P)){
                auto* Data=SM->GetStaticMesh()->GetRenderData();
                auto* ISM=Cast<UInstancedStaticMeshComponent>(SM);
                if(Data && !Data->LODResources.IsEmpty())for(auto& S:Data->LODResources[0].Sections){
                    if(P->GetMaterial(S.MaterialIndex))Triangles+=int64(S.NumTriangles)*(ISM?ISM->GetInstanceCount():1);
                }
            }
            for(int I=0;I<Num;I++)if(auto* M=P->GetMaterial(I)){
                ++Slots;Materials.FindOrAdd(M,0)++;
                if(auto* O=P->GetOverlayMaterial(true,I);O && O->GetMaterial() && O->GetMaterial()->GetName()==TEXT("M_VRLOutline"))Outlined.Add(M);
            }
        }
        for(auto& Pair:Materials)Inspect(Pair.Key);
        Materials.ValueSort([](int A,int B){return A>B;});
        Textures.ValueSort([](int64 A,int64 B){return A>B;});
        if(Flows)Notes.Add(FString::Printf(TEXT("%d hair materials use flow sampling. Check highlight direction on Standard."),Flows));
        if(Layers)Notes.Add(FString::Printf(TEXT("%d optional surface features. Review Mobile before applying."),Layers));
        if(Dynamic)Notes.Add(TEXT("Dynamic hair requires mask captures. Consider a baked mask for static bangs."));
        if(Unknown)Notes.Add(FString::Printf(TEXT("%d textures have unknown sizes and are excluded from the total."),Unknown));
    }
};
struct FVRLQuality
{
    struct FChange{
        TWeakObjectPtr<UObject> Target;
        FName Key;
        FString Label;
        float Current=0,Original=0,Next=0;
        bool operator==(const FChange& B)const{return Target==B.Target && Key==B.Key && Current==B.Current && Original==B.Original && Next==B.Next;}
    };
    TArray<FChange> Saved;
    TArray<FChange> Plan(const TArray<UMaterialInstanceConstant*>& List,AVRLInnerOutline* FX,int Tier)const{
        TArray<FChange> Out;
        auto Add=[&](UObject* Obj,FName Key,const TCHAR* Label,int Keep){
            float Current=0;
            if(auto* M=Cast<UMaterialInstanceConstant>(Obj)){
                if(!M->GetScalarParameterValue(FMaterialParameterInfo(Key),Current))return;
            }else{
                auto* Prop=FindFProperty<FBoolProperty>(Obj->GetClass(),Key);
                if(!Prop)return;
                Current=Prop->GetPropertyValue_InContainer(Obj)?1.f:0.f;
            }
            auto* Old=Saved.FindByPredicate([&](auto& C){return C.Target.Get()==Obj && C.Key==Key;});
            float Original=Old && Current==Old->Next?Old->Original:Current;
            float Next=Tier<Keep?0.f:Original;
            if(Next!=Current)Out.Add(FChange{Obj,Key,Label,Current,Original,Next});
        };
        for(auto* M:List){
            Add(M,TEXT("HairFlowStrength"),TEXT("Hair flow sampling"),2);
            Add(M,TEXT("HairRing"),TEXT("Hair ring"),1);
            Add(M,TEXT("MatCapEnabled"),TEXT("MatCap"),1);
            Add(M,TEXT("ClothEnabled"),TEXT("Cloth reflection"),1);
            Add(M,TEXT("SkinAmount"),TEXT("Skin shading amount"),1);
            Add(M,TEXT("StylizedSpecular"),TEXT("Stylized specular"),1);
        }
        if(FX){
            Add(FX,TEXT("bContactShadow"),TEXT("Contact shadows"),2);
            Add(FX,TEXT("bSmoothNormalOutline"),TEXT("Normal smoothing"),2);
            Add(FX,TEXT("bStylizedBloom"),TEXT("Bloom"),1);
            Add(FX,TEXT("bScreenRim"),TEXT("Screen rim"),1);
            Add(FX,TEXT("bHairTransparency"),TEXT("Hair transparency"),1);
            Add(FX,TEXT("bColorGrading"),TEXT("Color grading"),1);
            Add(FX,TEXT("bInnerOutline"),TEXT("Inner outlines"),1);
        }
        return Out;
    }
    bool Apply(const TArray<FChange>& Changes,bool Test=false){
        for(auto& C:Changes){
            auto* Obj=C.Target.Get();
            if(!Obj)return false;
            if(auto* M=Cast<UMaterialInstanceConstant>(Obj)){
                if(FVRLPerformance::Read(M,C.Key)!=C.Current)return false;
            }else{
                auto* Prop=FindFProperty<FBoolProperty>(Obj->GetClass(),C.Key);
                if(!Prop || float(Prop->GetPropertyValue_InContainer(Obj))!=C.Current)return false;
            }
        }
        FScopedTransaction Tx(T(TEXT("Apply VRL shader quality")),!Test);
        TSet<UObject*> Edited;
        for(auto& C:Changes){
            auto* Obj=C.Target.Get();
            if(!Edited.Contains(Obj)){Edited.Add(Obj);Obj->Modify();}
            if(auto* M=Cast<UMaterialInstanceConstant>(Obj))M->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(C.Key),C.Next);
            else FindFProperty<FBoolProperty>(Obj->GetClass(),C.Key)->SetPropertyValue_InContainer(Obj,C.Next>.5f);
            Saved.RemoveAll([&](const auto& Previous){return !Previous.Target.IsValid() || (Previous.Target==C.Target && Previous.Key==C.Key);});
            if(C.Next!=C.Original)Saved.Add(C);
        }
        for(auto* Obj:Edited){
            if(auto* FX=Cast<AVRLInnerOutline>(Obj)){FX->MarkPackageDirty();FX->Refresh();}
            else Obj->PostEditChange();
        }
        if(!Test)GEditor->RedrawLevelEditingViewports();
        return true;
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLPerformanceTest,"VRL.Editor.ShaderPerformance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLPerformanceTest::RunTest(const FString&){
    auto* Template=LoadObject<UMaterialInstanceConstant>(nullptr,TEXT("/VRLStylized/Core/MI_VRLBodySkin.MI_VRLBodySkin"));
    if(!Template)return false;
    auto* M=DuplicateObject<UMaterialInstanceConstant>(Template,GetTransientPackage(),MakeUniqueObjectName(GetTransientPackage(),Template->GetClass(),TEXT("PerfTest")));
    M->ClearFlags(RF_Public|RF_Standalone);M->SetFlags(RF_Transient);
    auto Put=[&](FName K,float V){M->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(K),V);};
    Put(TEXT("HairFlowStrength"),.63f);Put(TEXT("MatCapEnabled"),1);Put(TEXT("SkinAmount"),.73f);
    Put(TEXT("VRLFrontCull"),2);
    FVRLQuality Q;
    auto Standard=Q.Plan({M},nullptr,1);
    TestEqual(TEXT("Standard only flow"),Standard.Num(),1);
    TestTrue(TEXT("Preview is read-only"),FVRLPerformance::Read(M,TEXT("HairFlowStrength"))==.63f);
    Put(TEXT("HairFlowStrength"),.72f);
    TestFalse(TEXT("Stale plan rejected"),Q.Apply(Standard,true));
    TestTrue(TEXT("Standard applied"),Q.Apply(Q.Plan({M},nullptr,1),true));
    TestTrue(TEXT("Standard keeps MatCap"),FVRLPerformance::Read(M,TEXT("MatCapEnabled"))==1);
    TestTrue(TEXT("Mobile applied"),Q.Apply(Q.Plan({M},nullptr,0),true));
    TestTrue(TEXT("Mobile trims layers"),FVRLPerformance::Read(M,TEXT("MatCapEnabled"))==0 && FVRLPerformance::Read(M,TEXT("SkinAmount"))==0);
    Put(TEXT("SkinAmount"),.32f);
    TestTrue(TEXT("Restore"),Q.Apply(Q.Plan({M},nullptr,2),true));
    TestTrue(TEXT("Manual edit preserved"),FVRLPerformance::Read(M,TEXT("SkinAmount"))==.32f);
    TestTrue(TEXT("Restore exact values"),FVRLPerformance::Read(M,TEXT("HairFlowStrength"))==.72f && FVRLPerformance::Read(M,TEXT("MatCapEnabled"))==1);
    TestTrue(TEXT("Culling preserved"),FVRLPerformance::Read(M,TEXT("VRLFrontCull"))==2);
    TArray<UMeshComponent*> Items;
    for(TActorIterator<ASkeletalMeshActor> It(GEditor->GetEditorWorldContext().World());It;++It)
        for(auto* P:FVRLPerformance::Parts(*It))Items.AddUnique(P);
    if(!Items.IsEmpty()){
        FVRLPerformance D;D.Analyze(Items);
        TestTrue(TEXT("LOD and material counts"),D.Triangles>0 && D.Slots>=D.Materials.Num() && D.Textures.Num()>0);
        int64 Before=D.Bytes;
        for(auto& Pair:D.Materials)D.Inspect(Pair.Key);
        TestEqual(TEXT("Unique texture accounting"),D.Bytes,Before);
        AddInfo(FString::Printf(TEXT("VRLPerf %d meshes, %lld triangles, %d slots, %d materials, %d textures, %.2f MiB, %d unknown"),D.Meshes,D.Triangles,D.Slots,D.Materials.Num(),D.Textures.Num(),D.Bytes/1048576.,D.Unknown));
    }
    return true;
}
#endif
