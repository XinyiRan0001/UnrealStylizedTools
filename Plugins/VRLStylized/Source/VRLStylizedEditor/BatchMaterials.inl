enum class EVRLBatch { Apply, Original, Toon, Cool, Restore, Adopt, Sync, Inspect, Setup };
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
        if(Before && Overlay && Overlay->GetMaterial() && Overlay->GetMaterial()->GetPathName()==TEXT("/VRLStylized/Core/M_VRLOutline.M_VRLOutline")){
            S.Outline=Overlay;P->SetOverlayMaterial(nullptr,true,I);
        }else if(!Before && S.Outline){
            if(!Overlay)P->SetOverlayMaterial(S.Outline,true,I);
            S.Outline=nullptr;
        }
    }
    static UMaterialInstanceConstant* Convert(UMaterialInterface* Original,bool Test,bool Body,FString& Status){
        if(!Original || !FVRLBaseInput::SupportsBlend(Original->GetBlendMode())){
            Status=TEXT("Use Opaque, Masked or Translucent blend mode. Original kept.");return nullptr;
        }
        FVRLBaseInput Base;
        if(!Base.Read(Original)){
            Status=TEXT("No supported base texture or tint. Original material kept.");return nullptr;
        }
        if(!Base.Compatible()){
            Status=TEXT("Albedo requires a non-virtual sRGB Texture2D. Original material kept.");return nullptr;
        }
        auto* Image=Base.Image;
        auto Tint=Base.Tint;
        bool HasTint=Base.HasTint;
        auto* Source=LoadObject<UMaterialInstanceConstant>(nullptr,Body ? TEXT("/VRLStylized/Core/MI_VRLBodySkin.MI_VRLBodySkin") : TEXT("/VRLStylized/Core/MI_VRLToon_Auto.MI_VRLToon_Auto"));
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
        if(Body){
            // A template can contain another character's atlas and live projection.
            for(auto Key:{TEXT("SocketFill"),TEXT("SocketAW"),TEXT("SocketAH"),TEXT("SocketBW"),TEXT("SocketBH"),
                          TEXT("FaceWeight"),TEXT("FringeEnabled")})
                Copy->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(Key),0.f);
        }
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
    // 0 = unknown/non-skin, 1 = body, 2 = face. Do not infer from the actor
    // name alone: a single head component often includes eyes and hair.
    static int SkinRole(FString Label){
        Label=Label.ToLower();
        for(auto Word:{TEXT("hair"),TEXT("brow"),TEXT("lash"),TEXT("eye"),TEXT("iris"),TEXT("liner"),TEXT("mouth"),TEXT("lip"),TEXT("teeth"),TEXT("tooth"),TEXT("tongue"),TEXT("cloth"),TEXT("dress"),TEXT("shirt"),TEXT("suit"),TEXT("sock"),TEXT("glove"),TEXT("mask"),TEXT("tattoo"),TEXT("makeup"),TEXT("beard"),TEXT("metal"),TEXT("armor"),TEXT("decal"),TEXT("shadow"),TEXT("outline"),TEXT("髪"),TEXT("眉"),TEXT("睫"),TEXT("眼"),TEXT("口腔")})
            if(Label.Contains(Word))return 0;
        for(TCHAR& C:Label)if(!FChar::IsAlpha(C))C=' ';
        TArray<FString> Tokens;
        Label.ParseIntoArrayWS(Tokens);
        for(auto Word:{TEXT("face"),TEXT("head"),TEXT("faceskin"),TEXT("skinface"),TEXT("headskin"),TEXT("skinhead"),TEXT("顔"),TEXT("脸"),TEXT("面部")})
            if(Tokens.Contains(Word))return 2;
        for(auto Word:{TEXT("skin"),TEXT("body"),TEXT("bodyskin"),TEXT("skinbody"),TEXT("arms"),TEXT("arm"),TEXT("legs"),TEXT("leg"),TEXT("hands"),TEXT("hand"),TEXT("neck"),TEXT("肌"),TEXT("皮肤"),TEXT("身体"),TEXT("体")})
            if(Tokens.Contains(Word))return 1;
        return 0;
    }
    static bool SkinBase(UMaterialInterface* M){
        return M && M->GetMaterial() && M->GetMaterial()->GetPathName()==TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin");
    }
    static const TArray<FName>& ScalarNames(){
        static const TArray<FName> Keys={TEXT("Threshold"),TEXT("Softness"),TEXT("SkinMode"),TEXT("ShadowSteps"),TEXT("RampStrength"),TEXT("RampAssigned"),TEXT("RampStart"),TEXT("RampPivot"),TEXT("KeyStrength"),TEXT("Fill"),TEXT("SkinAmount"),TEXT("Scatter"),TEXT("SkinWidth"),TEXT("Transmission"),TEXT("ShadowOverride"),TEXT("LineWidth"),TEXT("LineOpacity"),TEXT("LineFeather"),TEXT("MaterialStyle"),TEXT("CelStrength"),TEXT("AmbientStrength")};
        return Keys;
    }
    static const TArray<FName>& ColorNames(){
        static const TArray<FName> Keys={TEXT("ShadowTint"),TEXT("Warmth"),TEXT("ArtLight"),TEXT("ArtShadow"),TEXT("LineColor"),TEXT("LightWS"),TEXT("WarmColor"),TEXT("CoolColor"),TEXT("DarkGrade"),TEXT("LightGrade")};
        return Keys;
    }
    static bool LinkedColor(FName Key){return Key==TEXT("FaceTint") || ColorNames().Contains(Key);}
    static bool SharedScalar(FName Key){
        return ScalarNames().Contains(Key) || Key==TEXT("FaceMatchShadow") || Key==TEXT("FaceClean") || Key==TEXT("FaceSoftness") || Key==TEXT("FaceRampPoint");
    }
    static bool SyncSkin(UMaterialInterface* From,UMaterialInstanceConstant* To,bool Face){
        if(!From || !To || From==To || !SkinBase(To) || To->GetPathName().StartsWith(TEXT("/VRLStylized/Core/")))return false;
        bool Dirty=false;
        auto Begin=[&](){if(!Dirty)To->Modify();Dirty=true;};
        auto Read=[&](FName Name,float Default){
            float Value=0;
            return From->GetScalarParameterValue(FMaterialParameterInfo(Name),Value)?Value:Default;
        };
        auto Set=[&](FName Name,float Value){
            FMaterialParameterInfo K(Name);
            float B;
            if(To->GetScalarParameterValue(K,B) && Value!=B){
                Begin();To->SetScalarParameterValueEditorOnly(K,Value);
            }
        };
        const bool Custom=Face && Read(TEXT("FaceMatchShadow"),1)<.5f;
        const bool Cool=Read(TEXT("MaterialStyle"),0)>.5f;
        // Face and body have different geometry inputs but use the same palette.
        // Resolve each destination once, even for a custom face tint.
        if(Face){
            Set(TEXT("BodyShading"),Read(TEXT("FaceClean"),1)>.5f?1.f:2.f);
            Set(TEXT("BodySoftness"),Read(TEXT("FaceSoftness"),.09f));
        }
        for(auto Name:ScalarNames()){
            float A;
            if(!From->GetScalarParameterValue(FMaterialParameterInfo(Name),A))continue;
            if(Face && FName(Name)==TEXT("RampStart"))A=Read(TEXT("FaceRampPoint"),A);
            if(Custom){
                if(FName(Name)==TEXT("RampStrength") || FName(Name)==TEXT("ShadowOverride"))A=0;
                if(FName(Name)==TEXT("CelStrength"))A=1;
            }
            Set(Name,A);
        }
        for(auto Name:ColorNames()){
            FMaterialParameterInfo K(Name);
            FLinearColor A,B;
            const bool UseTint=Custom && K.Name==(Cool?FName(TEXT("CoolColor")):FName(TEXT("ShadowTint")));
            if(From->GetVectorParameterValue(UseTint?FMaterialParameterInfo(TEXT("FaceTint")):K,A) && To->GetVectorParameterValue(K,B) && A!=B){
                Begin();To->SetVectorParameterValueEditorOnly(K,A);
            }
        }
        FMaterialParameterInfo Ramp(TEXT("RampMap"));
        UTexture *Src=nullptr,*Dst=nullptr;
        if(From->GetTextureParameterValue(Ramp,Src) && Src && To->GetTextureParameterValue(Ramp,Dst) && Src!=Dst){
            Begin();To->SetTextureParameterValueEditorOnly(Ramp,Src);
        }
        if(Dirty){To->PostEditChange();if(To->IsAsset())To->MarkPackageDirty();}
        return Dirty;
    }
    enum class EPart { Unknown, Skin, Hair, Cloth, Eye, Fringe, Brow, Lash, Liner, Iris, Highlight, Sclera };
    static const TCHAR* PartName(EPart Role){
        static const TCHAR* Names[]={TEXT("Unclassified"),TEXT("Skin"),TEXT("Hair"),TEXT("Cloth"),TEXT("Eye"),TEXT("Bangs"),TEXT("Eyebrow"),TEXT("Eyelash"),TEXT("Eyeliner"),TEXT("Iris"),TEXT("Highlight"),TEXT("Sclera")};
        return Names[int(Role)];
    }
    static EPart Detect(FString Label){
        Label=Label.ToLower();
        auto Has=[&](std::initializer_list<const TCHAR*> Words){
            for(auto Word:Words)if(Label.Contains(Word))return true;
            return false;
        };
        if(Has({TEXT("mouth"),TEXT("tongue"),TEXT("teeth"),TEXT("lipstick"),TEXT("outline"),TEXT("decal"),TEXT("tattoo"),TEXT("eyeshadow"),TEXT("makeup"),TEXT("glasses"),TEXT("hairpin"),TEXT("hairband"),TEXT("ribbon"),TEXT("accessory"),TEXT("eyewear"),TEXT("口腔"),TEXT("眼鏡"),TEXT("眼镜")}))return EPart::Unknown;
        if(Has({TEXT("brow"),TEXT("眉")}))return EPart::Brow;
        if(Has({TEXT("lash"),TEXT("睫"),TEXT("まつげ")}))return EPart::Lash;
        if(Has({TEXT("eyeline"),TEXT("eye_line"),TEXT("eyeliner"),TEXT("眼线"),TEXT("アイライン")}))return EPart::Liner;
        if(Has({TEXT("bangs"),TEXT("fringe"),TEXT("fronthair"),TEXT("front_hair"),TEXT("hair_front"),TEXT("前髪"),TEXT("刘海")}))return EPart::Fringe;
        if(Has({TEXT("hair"),TEXT("braid"),TEXT("ponytail"),TEXT("髪"),TEXT("头发")}))return EPart::Hair;
        if(Has({TEXT("iris"),TEXT("pupil"),TEXT("虹彩"),TEXT("瞳")}))return EPart::Iris;
        if(Has({TEXT("sclera"),TEXT("eyewhite"),TEXT("eye_white"),TEXT("白目"),TEXT("眼白")}))return EPart::Sclera;
        if(Has({TEXT("eye"),TEXT("眼睛"),TEXT("眼球")}))return Has({TEXT("highlight"),TEXT("shine"),TEXT("光斑")})?EPart::Highlight:EPart::Eye;
        if(Has({TEXT("cloth"),TEXT("fabric"),TEXT("dress"),TEXT("shirt"),TEXT("jacket"),TEXT("sleeve"),TEXT("skirt"),TEXT("trouser"),TEXT("pants"),TEXT("sock"),TEXT("vest"),TEXT("hoodie"),TEXT("onepiece"),TEXT("uniform"),TEXT("glove"),TEXT("sweater"),TEXT("outfit"),TEXT("衣"),TEXT("裙"),TEXT("裤"),TEXT("服")}))return EPart::Cloth;
        return SkinRole(Label)>0?EPart::Skin:EPart::Unknown;
    }
    static EPart DetectSlot(UMeshComponent* P,int I,UMaterialInterface* M){
        if(!M)return EPart::Unknown;
        if(SkinBase(M))return EPart::Skin;
        auto Role=Detect(M->GetName()+TEXT(" ")+NameAt(P,I).ToString());
        if(Role==EPart::Unknown && IsToonSurface(M)){
            auto* Backup=Get(P);
            auto* Saved=Backup?Backup->Slots.Find(I):nullptr;
            if(Saved && Saved->Applied==M && Saved->Original && Saved->Original!=M)Role=Detect(Saved->Original->GetName());
        }
        if(Role==EPart::Unknown && P->GetNumMaterials()==1 && P->GetOwner()){
            FString Owner=P->GetOwner()->GetActorLabel();
            auto Fallback=Detect(Owner);
            // Never infer skin from a whole actor alone.
            if(Fallback!=EPart::Skin && Detect(M->GetName())==EPart::Unknown &&
               (M->GetName().Contains(TEXT("Material")) || M->GetName().Contains(TEXT("Default"))))Role=Fallback;
        }
        return Role;
    }
    static int FeatureCode(EPart R){
        if(R==EPart::Fringe)return 1;
        if(R>=EPart::Brow)return 3+int(R)-int(EPart::Brow);
        return 0;
    }
    static bool Configure(UMaterialInstanceConstant* MI,EPart Role,bool Write){
        bool Changed=false;
        auto Set=[&](FName Key,float V){
            FMaterialParameterInfo Info(Key);
            float Old=0;
            if(!MI->GetScalarParameterValue(Info,Old) || FMath::IsNearlyEqual(Old,V))return;
            Changed=true;
            if(Write)MI->SetScalarParameterValueEditorOnly(Info,V);
        };
        const bool Hair=Role==EPart::Hair || Role==EPart::Fringe;
        Set(TEXT("HairEnabled"),Hair?1.f:0.f);
        Set(TEXT("ClothEnabled"),Role==EPart::Cloth?1.f:0.f);
        int Code=FeatureCode(Role);
        float Existing=0;
        MI->GetScalarParameterValue(FMaterialParameterInfo(TEXT("BrowRole")),Existing);
        if(Code && Existing<.5f){
            Set(TEXT("BrowRole"),Code);
            if(Code>=3){
                static const float Reveal[]={.30f,.65f,.55f,.35f,.50f,.10f};
                Set(TEXT("BrowSource"),2);
                Set(TEXT("BrowOpacity"),Reveal[Code-3]);
                Set(TEXT("BrowDistance"),.12f);
            }else Set(TEXT("BrowOpacity"),1);
        }
        if(!Hair && Role!=EPart::Cloth){
            // Preserve painted eye detail and transparent layers.
            Set(TEXT("SpecularStrength"),0);
            Set(TEXT("StylizedSpecular"),0);
            Set(TEXT("ContactReceive"),0);
            Set(TEXT("LineOpacity"),0);
        }
        return Changed;
    }
    int HairSlots=0,ClothSlots=0,EyeSlots=0,UnknownSlots=0,DetectedSkin=0;
    FString Report;
    void Record(UMeshComponent* P,int I,UMaterialInterface* M,EPart R){
        if(R==EPart::Unknown)++UnknownSlots;
        else if(R==EPart::Skin)++DetectedSkin;
        else if(R==EPart::Hair || R==EPart::Fringe)++HairSlots;
        else if(R==EPart::Cloth)++ClothSlots;
        else ++EyeSlots;
        Report+=FString::Printf(TEXT("%s [%d] %s  -  %s\n"),P->GetOwner()?*P->GetOwner()->GetActorLabel():*P->GetName(),I,PartName(R),*GetNameSafe(M));
    }
    int SkinSlots=0,Synced=0;
    TMap<AActor*,AActor*> Groups;
    void SyncParts(const TArray<UMeshComponent*>& Parts,bool Test,UMaterialInterface* EditedFace=nullptr){
        TMap<AActor*,TArray<UMaterialInstanceConstant*>> Sets;
        TMap<AActor*,UMaterialInstanceConstant*> Sources;
        TMap<AActor*,int> Scores;
        TMap<UMaterialInstanceConstant*,AActor*> Owners;
        TSet<UMaterialInstanceConstant*> Shared;
        for(auto* P:Parts){
            if(!IsValid(P) || P->IsVisualizationComponent() || P->IsEditorOnly())continue;
            auto* Root=Groups.FindRef(P->GetOwner());
            if(!Root)Root=P->GetOwner();
            for(int I=0;I<P->GetNumMaterials();++I){
                auto* MI=Cast<UMaterialInstanceConstant>(P->GetMaterial(I));
                if(!SkinBase(MI) || (!Test && !MI->IsAsset()) || MI->GetPathName().StartsWith(TEXT("/VRLStylized/Core/")))continue;
                ++SkinSlots;
                if(Owners.Contains(MI) && Owners[MI]!=Root)Shared.Add(MI);
                Owners.Add(MI,Root);
                Sets.FindOrAdd(Root).AddUnique(MI);
                float Weight=0;
                MI->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FaceWeight")),Weight);
                int Score=Weight>0?3:SkinRole(MI->GetName()+TEXT(" ")+NameAt(P,I).ToString());
                auto*& Best=Sources.FindOrAdd(Root);
                int& Rank=Scores.FindOrAdd(Root);
                if(!Best || Score>Rank || (Score==Rank && MI->GetPathName()<Best->GetPathName())){Best=MI;Rank=Score;}
            }
        }
        for(auto& Pair:Sets)for(auto* Dest:Pair.Value){
            if(Shared.Contains(Dest)){Detail=TEXT("Shared skin instances skipped. Use unique instances per character.");continue;}
            auto* Source=Sources[Pair.Key];
            const bool Face=Scores[Pair.Key]>=2;
            if(EditedFace && (!Face || Source!=EditedFace))continue;
            if(SyncSkin(Source,Dest,Face))++Synced;
        }
    }
    int Changed=0,UnsupportedBlend=0,Skipped=0,Existing=0,Created=0;
    FString Detail;
    void Run(const TArray<UMeshComponent*>& Parts,EVRLBatch Op,bool Test=false){
        const bool Restore=Op==EVRLBatch::Restore,Before=Restore || Op==EVRLBatch::Original;
        const bool Style=Op==EVRLBatch::Toon || Op==EVRLBatch::Cool;
        FScopedTransaction Tx(T(Restore?TEXT("Restore original materials"):Before?TEXT("Compare original materials"):TEXT("Apply VRL Toon to models")),!Test);
        if(Op==EVRLBatch::Sync){SyncParts(Parts,Test);GEditor->RedrawLevelEditingViewports();return;}
        TMap<UMaterialInterface*,UMaterialInstanceConstant*> Converted;
        TMap<AActor*,TMap<UMaterialInterface*,UMaterialInstanceConstant*>> Skins;
        const bool Setup=Op==EVRLBatch::Setup;
        TMap<TPair<UMaterialInterface*,int32>,UMaterialInstanceConstant*> Looks;
        TSet<UMaterialInstanceConstant*> Styled;
        auto SetStyle=[&](UMaterialInterface* Mat){
            auto* MI=Cast<UMaterialInstanceConstant>(Mat);
            if(!MI || (!Test && (!MI->IsAsset() || MI->GetPathName()==TEXT("/VRLStylized/Core/MI_VRLBodySkin.MI_VRLBodySkin") ||
                MI->GetPathName()==TEXT("/VRLStylized/Core/MI_VRLToon.MI_VRLToon") || MI->GetPathName()==TEXT("/VRLStylized/Core/MI_VRLToon_Auto.MI_VRLToon_Auto"))))return false;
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
                EPart Role=EPart::Unknown;
                if(Setup || Op==EVRLBatch::Inspect){
                    Role=DetectSlot(P,I,M);
                    Record(P,I,M,Role);
                    if(Op==EVRLBatch::Inspect || Role==EPart::Unknown)continue;
                }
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
                auto* Candidate=S?S->Applied.Get():M;
                if(Setup && Role!=EPart::Skin){
                    if(!Candidate || (!Test && !Candidate->IsAsset()) || !FVRLBaseInput::SupportsBlend(Candidate->GetBlendMode())){
                        ++Skipped;continue;
                    }
                    auto* ExistingMI=Cast<UMaterialInstanceConstant>(Candidate);
                    const bool Toon=IsToonSurface(Candidate);
                    if(Toon && (!ExistingMI || SkinBase(Candidate))){++Skipped;continue;}
                    if(Toon && !Configure(ExistingMI,Role,false)){
                        if(S && M!=Candidate){Get(P)->Modify();Show(P,I,*S,false);++Changed;}
                        else ++Existing;
                        continue;
                    }
                    // Never edit the original asset or let one shared input mix hair and cloth.
                    auto*& Copy=Looks.FindOrAdd(TPair<UMaterialInterface*,int32>(Candidate,int32(Role)));
                    if(!Copy){
                        if(!Toon)Copy=Convert(Candidate,Test,false,Detail);
                        else if(Test){
                            Copy=DuplicateObject<UMaterialInstanceConstant>(ExistingMI,GetTransientPackage(),MakeUniqueObjectName(GetTransientPackage(),ExistingMI->GetClass(),TEXT("SetupTest")));
                            Copy->ClearFlags(RF_Public|RF_Standalone);
                            Copy->SetFlags(RF_Transient);
                        }else{
                            auto& Tools=FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
                            FString Package,Name;
                            Tools.CreateUniqueAssetName(TEXT("/Game/VRL/Instances/")+Candidate->GetName(),TEXT("_Styled"),Package,Name);
                            Copy=Cast<UMaterialInstanceConstant>(Tools.DuplicateAsset(Name,TEXT("/Game/VRL/Instances"),ExistingMI));
                            const FString Path=RecordedSource(Candidate);
                            if(Copy && !Path.IsEmpty())Copy->GetPackage()->GetMetaData().SetValue(Copy,SourceKey,*Path);
                        }
                        if(!Copy){++Skipped;continue;}
                        Copy->Modify();
                        Configure(Copy,Role,true);
                        Copy->PostEditChange();
                        if(!Test)Copy->MarkPackageDirty();
                        ++Created;
                    }
                    auto* Old=S?S->Original.Get():(Toon?Legacy(Candidate):Candidate);
                    auto& Saved=Remember(P,I,Old?Old:Candidate,Copy,Toon);
                    Show(P,I,Saved,false);
                    ++Changed;
                    continue;
                }
                const bool Skin=!Before && Candidate && !SkinBase(Candidate) && (Test || Candidate->IsAsset()) &&
                    (Setup || SkinRole(Candidate->GetName()+TEXT(" ")+NameAt(P,I).ToString())>0);
                auto* Group=Groups.FindRef(P->GetOwner());
                if(!Group)Group=P->GetOwner();
                if(Skin && IsToonSurface(Candidate)){
                    auto*& Upgrade=Skins.FindOrAdd(Group).FindOrAdd(Candidate);
                    if(!Upgrade){
                        FString Reason;
                        Upgrade=Convert(Candidate,Test,true,Reason);
                        if(!Upgrade){++Skipped;Detail=Reason;continue;}
                        ++Created;
                    }
                    auto* Original=S?S->Original.Get():Legacy(Candidate);
                    if(!Original)Original=Candidate;
                    S=&Remember(P,I,Original,Upgrade,true);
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
                    if(!FVRLBaseInput::SupportsBlend(M->GetBlendMode())){++UnsupportedBlend;continue;}
                    auto*& Copy=(Skin?Skins.FindOrAdd(Group):Converted).FindOrAdd(M);
                    if(!Copy){
                        FString Reason;
                        Copy=Convert(M,Test,Skin,Reason);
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
        if(!Before && Op!=EVRLBatch::Adopt && Op!=EVRLBatch::Inspect)SyncParts(Parts,Test);
        if(!Test)GEditor->RedrawLevelEditingViewports();
    }
    FString Summary(EVRLBatch Op)const{
        if(Op==EVRLBatch::Inspect || Op==EVRLBatch::Setup)
            return FString::Printf(TEXT("Detected: %d skin, %d hair, %d eye features, %d cloth, %d unknown. %d changed, %d skipped."),DetectedSkin,HairSlots,EyeSlots,ClothSlots,UnknownSlots,Changed,Skipped);
        if(Op==EVRLBatch::Adopt)return FString::Printf(TEXT("Recorded mesh defaults for %d older slots. %d unavailable. No assignments changed. Save All to keep backups."),Changed,Skipped);
        if(Op==EVRLBatch::Sync || SkinSlots)
            return FString::Printf(TEXT("%d skin slots | %d skin instances synced | %d new instances | %d skipped. %s"),SkinSlots,Synced,Created,Skipped+UnsupportedBlend,*Detail);
        const TCHAR* Verb=Op==EVRLBatch::Restore?TEXT("Restored"):Op==EVRLBatch::Original?TEXT("Showing originals for"):TEXT("Applied style to");
        return FString::Printf(TEXT("%s %d slots | %d new instances | %d already Toon | %d unsupported blend | %d skipped. %s %s"),
            Verb,Changed,Created,Existing,UnsupportedBlend,Skipped,*Detail,Changed?TEXT("Save All to keep changes."):TEXT(""));
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLBatchTest,"VRL.Editor.BatchMaterials",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLBatchTest::RunTest(const FString&){
    TestEqual(TEXT("VRoid face"),FVRLBatch::SkinRole(TEXT("N00_Face_00_SKIN")),2);
    TestEqual(TEXT("Body skin"),FVRLBatch::SkinRole(TEXT("MI_Toon_N00_000_00_Body_00_SKIN__Instance_")),1);
    TestEqual(TEXT("Exclude brow"),FVRLBatch::SkinRole(TEXT("FaceBrow_00_FACE")),0);
    TestEqual(TEXT("Exclude clothes"),FVRLBatch::SkinRole(TEXT("Body_Suit")),0);
    using ERole=FVRLBatch::EPart;
    TestTrue(TEXT("Eye before face"),FVRLBatch::Detect(TEXT("FaceEyelash_00_FACE"))==ERole::Lash);
    TestTrue(TEXT("Bangs"),FVRLBatch::Detect(TEXT("FrontHair"))==ERole::Fringe);
    TestTrue(TEXT("Outfit"),FVRLBatch::Detect(TEXT("Body_Onepiece_CLOTH"))==ERole::Cloth);
    TestTrue(TEXT("Excluded"),FVRLBatch::Detect(TEXT("FaceMouth_00_FACE"))==ERole::Unknown);
    TestTrue(TEXT("VRoid eye"),FVRLBatch::Detect(TEXT("EyeWhite_00_EYE"))==ERole::Sclera);
    TArray<UMeshComponent*> Avatar;
    for(auto Name:{TEXT("Body"),TEXT("Face"),TEXT("Hair")}){
        const FString Path=FString::Printf(TEXT("/Game/VRoidTest/test/SkeletalMeshes/%s.%s"),Name,Name);
        if(auto* Asset=LoadObject<USkeletalMesh>(nullptr,*Path,nullptr,LOAD_NoWarn)){
            auto* Part=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
            Part->SetSkeletalMesh(Asset);
            Avatar.Add(Part);
        }
    }
    if(Avatar.Num()==3){
        FVRLBatch Inspect,Setup,Again;
        Inspect.Run(Avatar,EVRLBatch::Inspect,true);
        AddInfo(Inspect.Report);
        TestEqual(TEXT("Preview is read-only"),Inspect.Created,0);
        TestEqual(TEXT("Skin count"),Inspect.DetectedSkin,2);
        TestEqual(TEXT("Hair count"),Inspect.HairSlots,2);
        TestEqual(TEXT("Eye count"),Inspect.EyeSlots,6);
        TestEqual(TEXT("Cloth count"),Inspect.ClothSlots,6);
        TestEqual(TEXT("Mouth left unchanged"),Inspect.UnknownSlots,1);
        auto* Mouth=Avatar[1]->GetMaterial(0);
        Setup.Run(Avatar,EVRLBatch::Setup,true);
        AddInfo(Setup.Summary(EVRLBatch::Setup));
        TestEqual(TEXT("All recognized slots assigned"),Setup.Changed,16);
        TestTrue(TEXT("No mouth replacement"),Mouth==Avatar[1]->GetMaterial(0));
        for(auto* P:Avatar)for(int I=0;I<P->GetNumMaterials();++I){
            auto* Mat=P->GetMaterial(I);
            ERole R=FVRLBatch::DetectSlot(P,I,Mat);
            if(R==ERole::Unknown)continue;
            if(R==ERole::Skin){TestTrue(TEXT("Skin shader"),FVRLBatch::SkinBase(Mat));continue;}
            float V=0;
            if(R==ERole::Cloth || R==ERole::Hair){
                FMaterialParameterInfo Key(R==ERole::Cloth?TEXT("ClothEnabled"):TEXT("HairEnabled"));
                TestTrue(TEXT("Shading enabled"),Mat->GetScalarParameterValue(Key,V) && V==1);
            }else if(int Code=FVRLBatch::FeatureCode(R)){
                TestTrue(TEXT("Eye role"),Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("BrowRole")),V) && V==Code);
            }
        }
        Again.Run(Avatar,EVRLBatch::Setup,true);
        TestEqual(TEXT("Repeated setup creates no assets"),Again.Created,0);
        FVRLBatch Restore;
        Restore.Run(Avatar,EVRLBatch::Restore,true);
        TestEqual(TEXT("Restore converted slots"),Restore.Changed,16);
    }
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
    auto* FaceAsset=LoadObject<UMaterialInstanceConstant>(nullptr,TEXT("/Game/VRoidTest/Styled/MI_Face.MI_Face"),nullptr,LOAD_NoWarn);
    auto* BodyAsset=LoadObject<UMaterialInstanceConstant>(nullptr,TEXT("/Game/VRL/Instances/MI_Toon_N00_000_00_Body_00_SKIN__Instance_.MI_Toon_N00_000_00_Body_00_SKIN__Instance_"),nullptr,LOAD_NoWarn);
    if(FaceAsset && BodyAsset && Shape){
        auto* Head=NewObject<UStaticMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        auto* Body=NewObject<UStaticMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        Head->SetStaticMesh(Shape);
        Body->SetStaticMesh(Shape);
        auto* Face=DuplicateObject<UMaterialInstanceConstant>(FaceAsset,GetTransientPackage(),MakeUniqueObjectName(GetTransientPackage(),FaceAsset->GetClass(),TEXT("Face")));
        Face->ClearFlags(RF_Public|RF_Standalone);
        Face->SetFlags(RF_Transient);
        FMaterialParameterInfo Soft(TEXT("Softness")),Weight(TEXT("FaceWeight")),Albedo(TEXT("Albedo")),Tint(TEXT("ShadowTint"));
        Face->SetScalarParameterValueEditorOnly(Soft,.179f);
        Face->SetScalarParameterValueEditorOnly(Weight,1.f);
        Face->SetVectorParameterValueEditorOnly(Tint,FLinearColor(.16f,.22f,.32f));
        Face->PostEditChange();
        Head->SetMaterial(0,Face);
        Body->SetMaterial(0,BodyAsset);
        TArray<UMeshComponent*> Model{Head,Body};
        FVRLBatch Job;
        Job.Run(Model,EVRLBatch::Apply,true);
        auto* Upgraded=Body->GetMaterial(0);
        TestTrue(TEXT("VRoid body upgraded"),FVRLBatch::SkinBase(Upgraded) && Upgraded!=BodyAsset);
        float V=0;
        FLinearColor C;
        UTexture *A=nullptr,*B=nullptr;
        TestTrue(TEXT("Body keeps its texture"),BodyAsset->GetTextureParameterValue(Albedo,A) && Upgraded->GetTextureParameterValue(Albedo,B) && A==B);
        TestTrue(TEXT("Body excludes face projection"),Upgraded->GetScalarParameterValue(Weight,V) && V==0.f);
        TestTrue(TEXT("Softness follows face"),Upgraded->GetScalarParameterValue(Soft,V) && V==.179f);
        TestTrue(TEXT("Shadow follows face"),Upgraded->GetVectorParameterValue(Tint,C) && C.Equals(FLinearColor(.16f,.22f,.32f)));
        FVRLBatch Repeat;
        Repeat.Run(Model,EVRLBatch::Sync,true);
        TestEqual(TEXT("Repeat sync leaves identical values untouched"),Repeat.Synced,0);
        FMaterialParameterInfo FS(TEXT("FaceSoftness")),BS(TEXT("BodySoftness")),Mode(TEXT("BodyShading")),Point(TEXT("FaceRampPoint")),Start(TEXT("RampStart"));
        Face->SetScalarParameterValueEditorOnly(FS,.137f);
        Face->SetScalarParameterValueEditorOnly(Point,.292f);
        Face->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FaceClean")),1.f);
        Face->PostEditChange();
        FVRLBatch Live;
        Live.SyncParts(Model,true,Face);
        TestTrue(TEXT("Face softness drives body"),Upgraded->GetScalarParameterValue(BS,V) && V==.137f);
        TestTrue(TEXT("Face ramp drives body"),Upgraded->GetScalarParameterValue(Start,V) && V==.292f);
        TestTrue(TEXT("Clean lighting"),Upgraded->GetScalarParameterValue(Mode,V) && V==1.f);
        FVRLBatch Wrong;
        Wrong.SyncParts(Model,true,Upgraded);
        TestEqual(TEXT("No reverse sync"),Wrong.Synced,0);
        TestTrue(TEXT("SDF excluded"),Upgraded->GetScalarParameterValue(Weight,V) && V==0.f);
        AddInfo(Job.Summary(EVRLBatch::Apply));
    }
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
    if(!TestEqual(TEXT("Convert three slots"),First.Changed,3))return false;
    TestEqual(TEXT("One instance per source"),First.Created,2);
    TestTrue(TEXT("Translucent converted"),IsToonSurface(Parts[2]->GetMaterial(0)) && Parts[2]->GetMaterial(0)->GetBlendMode()==BLEND_Translucent);
    auto* Toon=Parts[0]->GetMaterial(0);
    TestTrue(TEXT("Skin detected"),FVRLBatch::SkinBase(Toon));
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
    auto* Template=LoadObject<UMaterialInstanceConstant>(nullptr,TEXT("/VRLStylized/Core/MI_VRLToon_Auto.MI_VRLToon_Auto"));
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
