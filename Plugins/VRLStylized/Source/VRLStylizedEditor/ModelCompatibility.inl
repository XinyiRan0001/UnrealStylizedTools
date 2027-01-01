// Read-only snapshot of the active LOD0 render buffers and material assignments.
struct FVRLModelScan
{
    enum ELevel { Error, Warning, Info };
    struct FNote{
        ELevel Level;
        TWeakObjectPtr<UPrimitiveComponent> Part;
        int32 Slot;
        FString Message;
    };
    TArray<FNote> Notes;
    int32 Meshes=0,Slots=0,Materials=0;
    int32 Counts[3]={};
    void Add(ELevel Level,UPrimitiveComponent* Part,FString Msg,int32 Slot=INDEX_NONE){
        ++Counts[Level];
        Notes.Add({Level,Part,Slot,MoveTemp(Msg)});
    }
    static bool Overlap(const FRegionUV& Data,bool& Limited){
        constexpr int N=128;
        TBitArray<> Seen(false,N*N);
        int Budget=2000000;
        Limited=Data.Limited || Data.Faces.IsEmpty();
        for(auto& F:Data.Faces){
            auto A=F.P[0],B=F.P[1],C=F.P[2];
            auto Lo=A.ComponentMin(B).ComponentMin(C).ComponentMax(FVector2D::ZeroVector)*N;
            auto Hi=A.ComponentMax(B).ComponentMax(C).ComponentMin(FVector2D(1,1))*N;
            double Area=(B-A)^(C-A);
            for(int Y=int(Lo.Y);Y<Hi.Y;Y++)for(int X=int(Lo.X);X<Hi.X;X++){
                if(--Budget<0){Limited=true;return false;}
                auto P=FVector2D(X+.417,Y+.623)/N-A;
                double U=(P^(C-A))/Area,V=((B-A)^P)/Area;
                if(U<=0 || V<=0 || U+V>=1)continue;
                int I=Y*N+X;
                if(Seen[I])return true;
                Seen[I]=true;
            }
        }
        return false;
    }
    void CheckVertices(UPrimitiveComponent* Part,const FStaticMeshVertexBuffer& VB){
        if(!VB.GetNumVertices()){Add(Error,Part,TEXT("Empty LOD 0. Check the mesh import."));return;}
        if(!VB.GetNumTexCoords())Add(Warning,Part,TEXT("No UV0. Unwrap before using textures or masks."));
        if(!VB.GetTangentData()){Add(Info,Part,TEXT("Normal and tangent data unavailable for inspection."));return;}
        bool Normal=false,Tangent=false;
        for(uint32 I=0;I<VB.GetNumVertices() && !(Normal && Tangent);I++){
            FVector3f Z(VB.VertexTangentZ(I)),X(VB.VertexTangentX(I));
            Normal|=Z.ContainsNaN() || Z.SizeSquared()<.01f;
            Tangent|=X.ContainsNaN() || X.SizeSquared()<.01f;
        }
        if(Normal)Add(Error,Part,TEXT("Invalid vertex normals. Reimport or recompute normals."));
        if(Tangent)Add(Warning,Part,TEXT("Invalid tangents. Generate tangents for hair and cloth shading."));
    }
    void Run(const TArray<AActor*>& Actors,bool Deep){
        *this=FVRLModelScan();
        struct FUse{TArray<UPrimitiveComponent*> Parts;int32 First=0,Count=0;};
        TMap<UMaterialInterface*,FUse> Uses;
        USkinnedMeshComponent* FirstSkin=nullptr;
        bool Head=false;
        for(auto* Actor:Actors)if(IsValid(Actor)){
            TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
            for(auto* P:Parts){
                if(!IsValid(P) || P->IsVisualizationComponent() || P->IsEditorOnly())continue;
                auto* Sk=Cast<USkinnedMeshComponent>(P);
                auto* SM=Cast<UStaticMeshComponent>(P);
                if(!Sk && !SM)continue;
                ++Meshes;
                int Num=P->GetNumMaterials();
                Slots+=Num;
                TSet<int32> Used;
                bool Invalid=false,HasLOD=false;
                auto CheckSection=[&](int I){if(I<0 || I>=Num)Invalid=true;else Used.Add(I);};
                if(Sk){
                    if(!FirstSkin)FirstSkin=Sk;
                    auto* Data=Sk->GetSkinnedAsset()?Sk->GetSkeletalMeshRenderData():nullptr;
                    if(Data && !Data->LODRenderData.IsEmpty()){
                        auto& L=Data->LODRenderData[0];
                        HasLOD=!L.RenderSections.IsEmpty();
                        CheckVertices(P,L.StaticVertexBuffers.StaticMeshVertexBuffer);
                        bool Broken=false;
                        int Bones=Sk->GetNumBones();
                        for(auto& S:L.RenderSections){
                            CheckSection(S.MaterialIndex);
                            for(auto Id:S.BoneMap)if(Id>=Bones)Broken=true;
                        }
                        if(Broken || Bones==0)Add(Error,P,TEXT("Missing skeleton or invalid section bone map. Verify skeleton bindings."));
                        if(Bones && Sk->GetBoneName(0).IsNone())Add(Warning,P,TEXT("Root bone unavailable. Check animated bounds."));
                        if(auto* Frame=Actor->FindComponentByClass<UVRLFaceFrame>();Frame && Frame->Target==Sk){
                            if(Sk->DoesSocketExist(Frame->HeadBone))Head=true;
                            else Add(Warning,P,TEXT("Tracked head bone missing. Recalibrate Face shading."));
                            if(!Frame->bUseAnchors && (!Sk->DoesSocketExist(Frame->LeftEye) || !Sk->DoesSocketExist(Frame->RightEye)))
                                Add(Warning,P,TEXT("Tracked eye anchors missing. Verify the Face Frame settings."));
                        }
                        if(!Head){
                            auto Names=UVRLFaceFrame::AnchorNames(Sk);
                            auto H=UVRLFaceFrame::FindAnchor(Names,TEXT("Head"));
                            if(!H.IsNone()){
                                Head=true;
                                bool Eyes=!UVRLFaceFrame::FindAnchor(Names,TEXT("LeftEye")).IsNone() &&
                                          !UVRLFaceFrame::FindAnchor(Names,TEXT("RightEye")).IsNone();
                                Add(Info,P,TEXT("Head: ")+H.ToString()+(Eyes?TEXT(". Eye pair detected."):TEXT(". No unique eye pair. Use manual markers or socket UV regions.")));
                            }
                        }
                    }
                }else if(UStaticMesh* Asset=SM->GetStaticMesh()){
                    auto* Data=Asset->GetRenderData();
                    if(Data && !Data->LODResources.IsEmpty()){
                        auto& L=Data->LODResources[0];
                        HasLOD=!L.Sections.IsEmpty();
                        CheckVertices(P,L.VertexBuffers.StaticMeshVertexBuffer);
                        for(auto& S:L.Sections)CheckSection(S.MaterialIndex);
                    }
                }
                if(!HasLOD)Add(Error,P,TEXT("Missing mesh or empty LOD 0. Assign geometry or wait for import."));
                else if(Invalid || !Num)Add(Error,P,TEXT("LOD 0 references a missing material slot. Check section assignments."));
                for(int I=0;I<Num;I++){
                    auto* Mat=P->GetMaterial(I);
                    if(!IsValid(Mat)){Add(Error,P,TEXT("Empty material slot. Assign a material."),I);continue;}
                    if(HasLOD && !Used.Contains(I))Add(Info,P,TEXT("Slot unused by LOD 0. Check other LODs before removing."),I);
                    auto& Use=Uses.FindOrAdd(Mat);
                    if(!Use.Count++)Use.First=I;
                    Use.Parts.AddUnique(P);
                }
            }
        }
        if(!Meshes)Add(Error,nullptr,TEXT("No mesh components. Select the character root or a mesh actor."));
        if(FirstSkin && !Head)Add(Info,FirstSkin,TEXT("Head not identified. Check head and eye anchors before face calibration."));
        Materials=Uses.Num();
        for(auto& Pair:Uses){
            auto* M=Pair.Key;
            auto& Use=Pair.Value;
            auto Note=[&](ELevel Level,FString Text){Add(Level,Use.Parts[0],M->GetName()+TEXT(" / ")+Text,Use.First);};
            auto* Base=M->GetMaterial();
            if(!Base || (Cast<UMaterialInstance>(M) && !Cast<UMaterialInstance>(M)->Parent))
                Note(Error,TEXT("Missing parent material. Repair the material instance."));
            else if(Base->GetPathName()!=TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin") &&
                    Base->GetPathName()!=TEXT("/VRLStylized/Core/M_VRLToon.M_VRLToon") &&
                    Base->GetPathName()!=TEXT("/VRLStylized/Core/M_VRLToon_Auto.M_VRLToon_Auto"))
            {
                FVRLBaseInput Source;
                if(!FVRLBaseInput::SupportsBlend(M->GetBlendMode()))
                    Note(Info,TEXT("Unsupported blend mode. Original material retained."));
                else if(!Source.Read(M))Note(Warning,TEXT("No supported base color input. Expose a Base Texture or Base Color parameter."));
                else if(!Source.Compatible())Note(Warning,TEXT("Conversion requires a non-virtual sRGB Texture2D."));
                else if(M->GetBlendMode()==BLEND_Translucent)
                    Note(Info,TEXT("Translucent. Toon uses base texture alpha multiplied by tint alpha. Check custom opacity inputs manually."));
                else Note(Info,Source.Image?TEXT("Base texture detected. Ready for Toon conversion."):TEXT("Tint only. Check the base texture after conversion."));
            }
            else{
                if(!M->IsA<UMaterialInstanceConstant>() || M->GetName()==TEXT("MI_VRLBodySkin") || M->GetName()==TEXT("MI_VRLToon") || M->GetName()==TEXT("MI_VRLToon_Auto"))
                    Note(Info,TEXT("Use an editable Toon instance for this slot."));
                UTexture* Map=nullptr;
                if(M->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Albedo")),Map) && Map && !Map->SRGB)
                    Note(Warning,TEXT("Base texture is linear. Verify sRGB for color artwork."));
                if(M->GetTextureParameterValue(FMaterialParameterInfo(TEXT("ProjectedSDF")),Map) && Map && (Map->SRGB || MaterialExpressionUtils::GetSamplerTypeForTexture(Map)!=SAMPLERTYPE_LinearColor))
                    Note(Warning,TEXT("Face SDF requires a non-virtual linear color texture."));
            }
            if(Use.Count>1)Note(Info,FString::Printf(TEXT("Shared by %d slots. Edits affect all users."),Use.Count));
            if(Deep){
                FRegionUV Data;
                SVRLRegionPicker::Gather(Data,Use.Parts,M);
                bool Limited=false;
                if(Overlap(Data,Limited))Note(Warning,TEXT("Possible UV overlap. Check mirrored or tiled islands in UV Region Picker before painting."));
                if(Limited)Note(Info,TEXT("Incomplete UV scan. Check UV0, topology and tiling manually."));
            }
        }
        Notes.StableSort([](const FNote& A,const FNote& B){return A.Level<B.Level;});
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLCompatibilityTest,"VRL.Editor.ModelCompatibility",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLCompatibilityTest::RunTest(const FString&){
    FRegionUV Geo;
    Geo.Faces.Add(FRegionUV::FPiece{{{0,0},{1,0},{0,1}},0});
    Geo.Faces.Add(FRegionUV::FPiece{{{1,1},{1,0},{0,1}},0});
    bool Limited=false;
    TestFalse(TEXT("Shared UV edge"),FVRLModelScan::Overlap(Geo,Limited));
    TestFalse(TEXT("Complete"),Limited);
    Geo.Faces.Add(FRegionUV::FPiece{{{0,0},{1,0},{0,1}},1});
    TestTrue(TEXT("Overlapping UVs"),FVRLModelScan::Overlap(Geo,Limited));
    Geo.Faces.Empty();
    FVRLModelScan::Overlap(Geo,Limited);
    TestTrue(TEXT("Missing UVs"),Limited);
    FVRLModelScan Report;
    Report.Run({},false);
    TestEqual(TEXT("Empty selection"),Report.Counts[0],1);
    TArray<AActor*> Actors;
    auto* World=GEditor->GetEditorWorldContext().World();
    for(TActorIterator<AActor> It(World);It;++It)if(auto* Skin=It->FindComponentByClass<USkinnedMeshComponent>();Skin && !Skin->IsVisualizationComponent() && !Skin->IsEditorOnly() && Skin->GetSkinnedAsset())Actors.Add(*It);
    if(Actors.Num()){
        Report.Run(Actors,false);
        int Num=Report.Slots;
        TestTrue(TEXT("Character slots"),Num>0);
        Report.Run(Actors,true);
        TestEqual(TEXT("Stable slots"),Report.Slots,Num);
        TestTrue(TEXT("Materials scanned"),Report.Materials>0);
        AddInfo(FString::Printf(TEXT("VRLScan %d meshes, %d slots, %d materials, %d errors, %d warnings, %d notes"),Report.Meshes,Num,Report.Materials,Report.Counts[0],Report.Counts[1],Report.Counts[2]));
        for(auto& N:Report.Notes)AddInfo(TEXT("VRLScan ")+N.Message);
    }
    return true;
}
#endif
