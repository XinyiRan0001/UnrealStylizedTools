enum class EVRLBatch { Apply, Original, Toon, Cool, Restore, Adopt };
struct FVRLBatch
{
    static UVRLMaterialBackup* Get(UMeshComponent* Part){
        return Cast<UVRLMaterialBackup>(Part->GetAssetUserDataOfClass(UVRLMaterialBackup::StaticClass()));
    }
    static FName NameAt(UMeshComponent* Part,int I){
        auto Names=Part->GetMaterialSlotNames();
        return Names.IsValidIndex(I)?Names[I]:NAME_None;
    }
    static UMaterialInterface* Legacy(UMaterialInterface* Mat){
        if(!IsToonSurface(Mat) || !Mat->IsAsset())return nullptr;
        FString Path=RecordedSource(Mat);
        if(Path.IsEmpty() || !FSoftObjectPath(Path).IsAsset())return nullptr;
        auto* M=LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn);
        return M && M->IsAsset() && !IsToonSurface(M)?M:nullptr;
    }
    static FVRLSavedSlot& Remember(UMeshComponent* P,int I,UMaterialInterface* Original,UMaterialInterface* Applied,bool LegacySlot=false){
        P->Modify();
        auto* B=Get(P);
        if(!B){
            B=NewObject<UVRLMaterialBackup>(P,NAME_None,RF_Transactional);
            P->AddAssetUserData(B);
        }
        B->Modify();
        auto& S=B->Slots.FindOrAdd(I);
        if(!S.Original){
            S.Original=Original;
            S.Inherited=!LegacySlot && (!P->OverrideMaterials.IsValidIndex(I) || !P->OverrideMaterials[I]);
            S.SlotName=NameAt(P,I);
        }
        S.Applied=Applied;
        return S;
    }
    static void Show(UMeshComponent* P,int I,FVRLSavedSlot& S,bool Before){
        P->Modify();
        P->SetMaterial(I,Before?(S.Inherited && SlotDefault(P,I)==S.Original?nullptr:S.Original.Get()):S.Applied.Get());
        auto* Overlay=P->GetOverlayMaterial(true,I);
        if(Before && Overlay && Overlay->GetMaterial() && Overlay->GetMaterial()->GetPathName()==TEXT("/Game/VRL/M_VRLOutline.M_VRLOutline")){
            S.Outline=Overlay;P->SetOverlayMaterial(nullptr,true,I);
        }else if(!Before && S.Outline){
            if(!Overlay)P->SetOverlayMaterial(S.Outline,true,I);
            S.Outline=nullptr;
        }
    }
    static UMaterialInstanceConstant* Convert(UMaterialInterface* Original,bool Test,bool Body,FString& Status){
        UTexture* Image=nullptr;
        FLinearColor Tint=FLinearColor::White;
        for (const TCHAR* Key : {TEXT("BaseColorTexture"),TEXT("Base Color Texture"),TEXT("Albedo"),TEXT("BaseColor"),TEXT("Base Color"),TEXT("DiffuseTexture"),TEXT("Diffuse"),TEXT("MainTex"),TEXT("_MainTex"),TEXT("_BaseMap")})
        {
            UTexture* Value=nullptr;
            if (Original->GetTextureParameterValue(FMaterialParameterInfo(Key),Value) && Value)
            { Image=Value; break; }
        }
        bool HasTint=false;
        for (const TCHAR* Key : {TEXT("BaseColorFactor"),TEXT("BaseTint"),TEXT("BaseColor"),TEXT("Base Color"),TEXT("Base Color Tint"),TEXT("DiffuseColor"),TEXT("Tint"),TEXT("Color"),TEXT("_Color"),TEXT("_BaseColor")})
        {
            FLinearColor Value;
            if (Original->GetVectorParameterValue(FMaterialParameterInfo(Key),Value))
            { Tint=Value; HasTint=true; break; }
        }
        if (!Image && !HasTint)
        { Status=TEXT("No supported base texture or tint parameter. Original material kept."); return nullptr; }
        if (Image && (!Image->IsA<UTexture2D>() || !Image->SRGB || Image->VirtualTextureStreaming))
        { Status=TEXT("Albedo requires a non-virtual sRGB Texture2D. Original material kept."); return nullptr; }
        auto* Source=LoadObject<UMaterialInstanceConstant>(nullptr,Body ? TEXT("/Game/VRL/MI_VRLBodySkin.MI_VRLBodySkin") : TEXT("/Game/VRL/MI_VRLToon_Auto.MI_VRLToon_Auto"));
        if (!Source) { Status=TEXT("Missing Toon template. Run build_toon.py."); return nullptr; }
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
        if (!Copy) { Status=TEXT("Could not create the material instance."); return nullptr; }
        if (Image) Copy->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Albedo")),Image);
        Copy->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseTint")),Tint);
        if (Body && IsToonSurface(Original))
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
        if (!Test){
            const FString Path=IsToonSurface(Original)?RecordedSource(Original):Original->GetPathName();
            if(!Path.IsEmpty() && !Original->HasAnyFlags(RF_Transient))
                Copy->GetPackage()->GetMetaData().SetValue(Copy,SourceKey,*Path);
            Copy->MarkPackageDirty();
        }
        Status=FString::Printf(TEXT("Converted %s | Albedo: %s | Tint: %s. Save All to keep changes."),
            *Original->GetName(),Image?*Image->GetName():TEXT("white"),HasTint?TEXT("copied"):TEXT("white"));
        return Copy;
    }
    int Changed=0,Transparent=0,Skipped=0,Existing=0,Created=0;
    FString Detail;
    void Run(const TArray<UMeshComponent*>& Parts,EVRLBatch Op,bool Test=false){
        const bool Restore=Op==EVRLBatch::Restore,Before=Restore || Op==EVRLBatch::Original;
        const bool Style=Op==EVRLBatch::Toon || Op==EVRLBatch::Cool;
        FScopedTransaction Tx(T(Restore?TEXT("Restore original materials"):Before?TEXT("Compare original materials"):TEXT("Apply VRL Toon to models")),!Test);
        TMap<UMaterialInterface*,UMaterialInstanceConstant*> Converted;
        TSet<UMaterialInstanceConstant*> Styled;
        auto SetStyle=[&](UMaterialInterface* Mat){
            auto* MI=Cast<UMaterialInstanceConstant>(Mat);
            if(!MI || (!Test && (!MI->IsAsset() || MI->GetPathName()==TEXT("/Game/VRL/MI_VRLBodySkin.MI_VRLBodySkin") ||
                MI->GetPathName()==TEXT("/Game/VRL/MI_VRLToon.MI_VRLToon") || MI->GetPathName()==TEXT("/Game/VRL/MI_VRLToon_Auto.MI_VRLToon_Auto"))))return false;
            if(!Styled.Contains(MI)){
                MI->Modify();
                MI->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MaterialStyle")),Op==EVRLBatch::Cool?1.f:0.f);
                MI->PostEditChange();
                Styled.Add(MI);
            }
            return true;
        };
        for(auto* P:Parts){
            if(!IsValid(P) || P->IsVisualizationComponent() || P->IsEditorOnly())continue;
            const int Count=P->GetNumMaterials();
            for(int I=0;I<Count;I++){
                auto* M=P->GetMaterial(I);
                auto* B=Get(P);
                auto* S=B?B->Slots.Find(I):nullptr;
                if(Op==EVRLBatch::Adopt){
                    if(S || !IsToonSurface(M) || !M->IsAsset() || !RecordedSource(M).IsEmpty())continue;
                    auto* Default=SlotDefault(P,I);
                    if(!Default || !Default->IsAsset() || IsToonSurface(Default)){++Skipped;continue;}
                    Remember(P,I,Default,M).Inherited=true;
                    ++Changed;continue;
                }
                if(S && (!S->Original || !S->Applied || S->SlotName!=NameAt(P,I) || (M!=S->Original && M!=S->Applied))){
                    ++Skipped;Detail=TEXT("Changed or missing slot. Kept current assignment.");continue;
                }
                if(!S && IsToonSurface(M)){
                    if(!Before && !Style){++Existing;continue;}
                    if(Style){
                        if(SetStyle(M))++Changed;else ++Skipped;
                        continue;
                    }
                    auto* Old=Legacy(M);
                    if(!Old){++Skipped;Detail=TEXT("No verified original for an older Toon slot.");continue;}
                    S=&Remember(P,I,Old,M,true);
                }
                if(!S && Before)continue;
                if(!S){
                    if(!M || (!Test && !M->IsAsset())){++Skipped;Detail=TEXT("Empty or temporary material.");continue;}
                    if(M->GetBlendMode()!=BLEND_Opaque && M->GetBlendMode()!=BLEND_Masked){++Transparent;continue;}
                    auto*& Copy=Converted.FindOrAdd(M);
                    if(!Copy){
                        FString Reason;
                        Copy=Convert(M,Test,false,Reason);
                        if(!Copy){++Skipped;Detail=Reason;continue;}
                        ++Created;
                    }
                    S=&Remember(P,I,M,Copy);
                }else if(Op==EVRLBatch::Apply && M==S->Applied){++Existing;continue;}
                B=Get(P);B->Modify();
                if(Style && !SetStyle(S->Applied.Get())){++Skipped;continue;}
                Show(P,I,*S,Before);
                if(Restore){
                    B->Slots.Remove(I);
                    if(B->Slots.IsEmpty())P->RemoveUserDataOfClass(UVRLMaterialBackup::StaticClass());
                }
                ++Changed;
            }
        }
        if(!Test)GEditor->RedrawLevelEditingViewports();
    }
    FString Summary(EVRLBatch Op)const{
        if(Op==EVRLBatch::Adopt)return FString::Printf(TEXT("Recorded mesh defaults for %d older slots. %d unavailable. No assignments changed. Save All to keep backups."),Changed,Skipped);
        const TCHAR* Verb=Op==EVRLBatch::Restore?TEXT("Restored"):Op==EVRLBatch::Original?TEXT("Showing originals for"):TEXT("Applied style to");
        return FString::Printf(TEXT("%s %d slots | %d new instances | %d already Toon | %d transparent | %d skipped. %s %s"),
            Verb,Changed,Created,Existing,Transparent,Skipped,*Detail,Changed?TEXT("Save All to keep changes."):TEXT(""));
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLBatchTest,"VRL.Editor.BatchMaterials",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLBatchTest::RunTest(const FString&){
    int Recorded=0,Defaults=0,Unknown=0;
    for(TActorIterator<ASkeletalMeshActor> It(GEditor->GetEditorWorldContext().World());It;++It){
        auto* Part=It->GetSkeletalMeshComponent();
        for(int I=0;I<Part->GetNumMaterials();I++){
            auto* Mat=Part->GetMaterial(I);
            if(!IsToonSurface(Mat))continue;
            auto* Default=SlotDefault(Part,I);
            if(FVRLBatch::Legacy(Mat))++Recorded;
            else if(Default && !IsToonSurface(Default) && RecordedSource(Mat).IsEmpty())++Defaults;
            else ++Unknown;
        }
    }
    AddInfo(FString::Printf(TEXT("VRLBaseline recorded %d, mesh defaults available %d, unknown %d"),Recorded,Defaults,Unknown));
    auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Original=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Character/final-repaired/Materials/Body.Body"),nullptr,LOAD_NoWarn);
    if(!Original){AddWarning(TEXT("No sample Body material. Skipping imported model fixture."));return true;}
    TArray<UMeshComponent*> Parts;
    for(int I=0;I<3;I++){
        auto* P=NewObject<UStaticMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        P->SetStaticMesh(Shape);
        P->SetMaterial(0,Original);
        Parts.Add(P);
    }
    auto* Glass=NewObject<UMaterialInstanceConstant>(GetTransientPackage(),NAME_None,RF_Transient);
    Glass->SetParentEditorOnly(Original);
    Glass->BasePropertyOverrides.bOverride_BlendMode=true;
    Glass->BasePropertyOverrides.BlendMode=BLEND_Translucent;
    Glass->PostEditChange();
    Parts[2]->SetMaterial(0,Glass);
    auto Run=[&](EVRLBatch Op){FVRLBatch Job;Job.Run(Parts,Op,true);AddInfo(Job.Summary(Op));return Job;};
    auto First=Run(EVRLBatch::Apply);
    if(!TestEqual(TEXT("Convert two slots"),First.Changed,2))return false;
    TestEqual(TEXT("One shared instance"),First.Created,1);
    TestEqual(TEXT("Transparent skipped"),First.Transparent,1);
    auto* Toon=Parts[0]->GetMaterial(0);
    TestTrue(TEXT("Shared"),IsToonSurface(Toon) && Toon==Parts[1]->GetMaterial(0));
    TestEqual(TEXT("Idempotent"),Run(EVRLBatch::Apply).Created,0);
    Run(EVRLBatch::Original);
    TestTrue(TEXT("Preview original"),Parts[0]->GetMaterial(0)==Original && FVRLBatch::Get(Parts[0]));
    Run(EVRLBatch::Cool);
    float Style=0;
    TestTrue(TEXT("Resume cool"),Parts[0]->GetMaterial(0)==Toon && Toon->GetScalarParameterValue(FMaterialParameterInfo(TEXT("MaterialStyle")),Style) && Style==1);
    Run(EVRLBatch::Toon);
    TestTrue(TEXT("Resume Toon"),Toon->GetScalarParameterValue(FMaterialParameterInfo(TEXT("MaterialStyle")),Style) && Style==0);
    Parts[1]->SetMaterial(0,Glass);
    Run(EVRLBatch::Restore);
    TestTrue(TEXT("Original restored"),Parts[0]->GetMaterial(0)==Original && !FVRLBatch::Get(Parts[0]));
    auto* Template=LoadObject<UMaterialInstanceConstant>(nullptr,TEXT("/Game/VRL/MI_VRLToon_Auto.MI_VRLToon_Auto"));
    if(!Template)return false;
    Parts[0]->SetMaterial(0,Template);
    Run(EVRLBatch::Adopt);
    TestTrue(TEXT("Adoption keeps current material"),Parts[0]->GetMaterial(0)==Template && FVRLBatch::Get(Parts[0]));
    Run(EVRLBatch::Restore);
    TestTrue(TEXT("Restored inherited default"),Parts[0]->GetMaterial(0)==Shape->GetMaterial(0) && Parts[0]->OverrideMaterials[0]==nullptr);
    TestTrue(TEXT("Replacement protected"),Parts[1]->GetMaterial(0)==Glass && Parts[2]->GetMaterial(0)==Glass);
    return true;
}
#endif
