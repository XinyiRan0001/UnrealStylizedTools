// Validate the live assignments, never the previously displayed report.
struct FVRLCharacterValidation
{
    using Role=FVRLBatch::EPart;
    int32 Available=0,Fixed=0;
    static float Value(UMaterialInterface* M,FName Key){
        float V=0;
        return M && M->GetScalarParameterValue(FMaterialParameterInfo(Key),V)?V:0;
    }
    static bool CanRestore(UMeshComponent* P,int32 I,UVRLMaterialBackup* B){
        auto* S=B?B->Slots.Find(I):nullptr;
        return S && !P->GetMaterial(I) && !S->SlotName.IsNone() && S->SlotName==FVRLBatch::NameAt(P,I)
            && IsValid(S->Original) && S->Original->IsAsset() && S->Original->GetMaterial()
            && !S->Original->HasAnyFlags(RF_Transient);
    }
    void Run(const TArray<AActor*>& Actors,FVRLModelScan& Report,bool Apply){
        Available=Fixed=0;
        TUniquePtr<FScopedTransaction> Tx;
        auto Fix=[&](UMeshComponent* P,int I,FString Desc,auto Action){
            ++Available;
            Report.Add(FVRLModelScan::Warning,P,TEXT("Auto Fix / ")+Desc,I);
            if(!Apply)return;
            if(!Tx)Tx=MakeUnique<FScopedTransaction>(FText::FromString(TEXT("Repair VRL character bindings")));
            if(Action())++Fixed;
        };
        UMaterialInterface* Skin=nullptr;
        UMeshComponent* Bangs=nullptr;
        UMeshComponent* Feature=nullptr;
        for(auto* A:Actors)if(IsValid(A)){
            TInlineComponentArray<UMeshComponent*> Parts(A);
            for(auto* P:Parts){
                if(!IsValid(P) || P->IsVisualizationComponent() || P->IsEditorOnly() ||
                    (!P->IsA<UStaticMeshComponent>() && !P->IsA<USkinnedMeshComponent>()))continue;
                auto* B=FVRLBatch::Get(P);
                UVRLFaceFrame* Frame=nullptr;
                TInlineComponentArray<UVRLFaceFrame*> Frames(A);
                for(auto* F:Frames)if(F->Target.Get()==P){Frame=F;break;}
                UTexture2D* Map=nullptr;
                int Faces=0;
                for(int I=0;I<P->GetNumMaterials();++I){
                    auto* M=P->GetMaterial(I);
                    if(!IsValid(M)){
                        if(CanRestore(P,I,B))Fix(P,I,TEXT("Restore the missing material from the matching named slot backup."),[&](){
                            auto* Original=B->Slots.FindChecked(I).Original.Get();
                            P->Modify();P->SetMaterial(I,Original);
                            return P->GetMaterial(I)==Original;
                        });
                        continue;
                    }
                    auto Warn=[&](FString Msg){Report.Add(FVRLModelScan::Warning,P,M->GetName()+TEXT(" / ")+Msg,I);};
                    const bool Body=FVRLBatch::SkinBase(M);
                    if(!Body && !IsToonSurface(M))continue;
                    const int Code=FMath::RoundToInt(Value(M,TEXT("BrowRole")));
                    if(Code==1)Bangs=P;
                    if(Code>=2)Feature=P;
                    if(Body){
                        if(Skin && Skin!=M){
                            FLinearColor X,Y;
                            FMaterialParameterInfo Key(TEXT("ShadowTint"));
                            if(!FMath::IsNearlyEqual(Value(Skin,TEXT("Softness")),Value(M,TEXT("Softness")),.001f) ||
                               (Skin->GetVectorParameterValue(Key,X) && M->GetVectorParameterValue(Key,Y) && !X.Equals(Y,.001f)))
                                Warn(TEXT("Shadow tint or softness differs from ")+Skin->GetName()+TEXT(". Review before using Sync Skin Parameters."));
                        }else Skin=M;
                        if(Value(M,TEXT("FaceEnabled"))>.5f && Value(M,TEXT("FaceWeight"))>0){
                            ++Faces;
                            UTexture* Tex=nullptr;
                            M->GetTextureParameterValue(FMaterialParameterInfo(TEXT("ProjectedSDF")),Tex);
                            Map=Cast<UTexture2D>(Tex);
                            if(!Map || Map->GetPathName().StartsWith(TEXT("/Engine/")))Warn(TEXT("Check the Face SDF texture. Generate and assign a mask if using projected shadows."));
                            if(!Frame)Warn(TEXT("No tracked Face Frame on this mesh. Check calibration for moving characters."));
                        }
                        continue;
                    }
                    const auto R=FVRLBatch::DetectSlot(P,I,M);
                    const bool Hair=Value(M,TEXT("HairEnabled"))>.5f,Cloth=Value(M,TEXT("ClothEnabled"))>.5f;
                    if((Hair && Cloth) || ((R==Role::Hair || R==Role::Fringe) && !Hair) || (R==Role::Cloth && !Cloth) || R==Role::Skin)
                        Warn(FString::Printf(TEXT("Detected %s. Review shading in Preview Detected Slots."),FVRLBatch::PartName(R)));
                    int Expected=FVRLBatch::FeatureCode(R);
                    if(Expected && Code!=Expected)Warn(TEXT("Check Hair Transparency role against the detected slot. Use a mask on shared atlases."));
                    if(B)if(auto* S=B->Slots.Find(I);S && S->Applied==M && IsValid(S->Original)){
                        auto Mode=S->Original->GetBlendMode();
                        if((Mode==BLEND_Masked || Mode==BLEND_Translucent) && M->GetBlendMode()==BLEND_Opaque)
                            Warn(TEXT("An alpha material became opaque. Inspect texture alpha and blend mode."));
                    }
                }
                if(!Frame)continue;
                if(Frame->DynamicHair){
                    if(!Frame->HasHairSource() || Frame->HairSlot<0 || Frame->HairSlot>=P->GetNumMaterials())
                        Report.Add(FVRLModelScan::Warning,P,TEXT("Dynamic Hair Shadow has no loaded source or valid receiver. Check streaming and rebind."));
                    for(auto& H:Frame->HairParts)if(auto* Source=H.Mesh.Get()){
                        for(int I:H.Slots)if(I<0 || I>=Source->GetNumMaterials() || (Source==P && I==Frame->HairSlot)){
                            Report.Add(FVRLModelScan::Warning,P,TEXT("Invalid hair caster slot. Rebind Dynamic Hair Shadow."));break;
                        }
                    }else Report.Add(FVRLModelScan::Warning,P,TEXT("Hair caster unavailable. Load its actor before rebinding."));
                }
                auto* Sk=Frame->Target.Get();
                if(!Frame->bUseAnchors && Sk->GetSkinnedAsset() &&
                   (!Sk->DoesSocketExist(Frame->HeadBone) || !Sk->DoesSocketExist(Frame->LeftEye) || !Sk->DoesSocketExist(Frame->RightEye))){
                    auto Names=UVRLFaceFrame::AnchorNames(Sk);
                    auto Resolve=[&](FName N,FName K){return Sk->DoesSocketExist(N)?N:UVRLFaceFrame::FindAnchor(Names,K);};
                    auto Head=Resolve(Frame->HeadBone,TEXT("Head")),L=Resolve(Frame->LeftEye,TEXT("LeftEye")),R=Resolve(Frame->RightEye,TEXT("RightEye"));
                    if(!Head.IsNone() && !L.IsNone() && !R.IsNone() && L!=R && Head!=L && Head!=R &&
                       !Sk->GetSocketLocation(L).Equals(Sk->GetSocketLocation(R),.001))
                        Fix(P,-1,TEXT("Recover missing head or eye bindings from matching skeleton anchors."),[&](){Frame->Modify();return Frame->Detect();});
                }
                if(!Frame->DynamicFacialSDF)continue;
                if(!Frame->MouthCount())Report.Add(FVRLModelScan::Warning,P,TEXT("No recognized mouth morphs. Run Auto Detect Morph Targets or check the face mesh."));
                FVRLFaceBoundary Curve;
                if(Faces!=1 || !Map || !Curve.Load(Map) || !Curve.HasValidDetail){
                    Report.Add(FVRLModelScan::Warning,P,TEXT("Dynamic Facial SDF needs one active face with lip metadata for automatic calibration. Check the assigned SDF."));
                }else if(!FMath::IsNearlyEqual(Frame->LipCenter,Curve.Detail.Height,.0001f) || !FMath::IsNearlyEqual(Frame->LipSpan,Curve.Detail.Width,.0001f)){
                    Fix(P,-1,TEXT("Align the mouth driver with the baked lip height and width. Keep the curve."),[&](){
                        Frame->Modify();Frame->LipCenter=Curve.Detail.Height;Frame->LipSpan=Curve.Detail.Width;Frame->Refresh();return true;
                    });
                }
            }
        }
        if(bool(Bangs)!=bool(Feature))Report.Add(FVRLModelScan::Info,Bangs?Bangs:Feature,TEXT("Only one side of Hair Transparency is assigned. Check Bangs and feature roles if using reveal."));
        if(Tx && !Fixed)Tx->Cancel();
        Report.Notes.StableSort([](const auto& A,const auto& B){return A.Level<B.Level;});
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLValidationTest,"VRL.Editor.CharacterValidation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLValidationTest::RunTest(const FString&){
    FVRLModelScan Report;
    FVRLCharacterValidation V;
    V.Run({},Report,false);
    TestEqual(TEXT("Empty scan"),V.Available,0);
    auto* World=GEditor->GetEditorWorldContext().World();
    for(TActorIterator<AActor> It(World);It;++It){
        auto* F=It->FindComponentByClass<UVRLFaceFrame>();
        if(!F || !F->Target || !F->DynamicFacialSDF)continue;
        TArray<AActor*> Actors={*It};
        Report.Run(Actors,false);
        V.Run(Actors,Report,false);
        if(V.Available)continue;
        const float Original=F->LipCenter;
        F->LipCenter=-1;
        V.Run(Actors,Report,false);
        TestEqual(TEXT("Read only"),F->LipCenter,-1.f);
        if(V.Available==1 && FParse::Param(FCommandLine::Get(),TEXT("VRLRepairTest"))){
            V.Run(Actors,Report,true);
            TestEqual(TEXT("One repair"),V.Fixed,1);
            TestTrue(TEXT("Recovered lip calibration"),FMath::IsNearlyEqual(Original,F->LipCenter,.0001f));
            V.Run(Actors,Report,true);
            TestEqual(TEXT("Repeat repair"),V.Fixed,0);
            AddInfo(TEXT("VRLValidation verified live lip repair and repeat scan"));
        }
        F->LipCenter=Original;
    }
    return true;
}
#endif
