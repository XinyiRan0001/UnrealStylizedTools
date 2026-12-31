    struct FStyleRow{
        TWeakObjectPtr<UMaterialInstanceConstant> M;
        TArray<TWeakObjectPtr<UMaterialInstanceConstant>> Lines;
        FString Owner;
        int Users=0,From=-1;
        FName Role;
    };
    TArray<FStyleRow> StyleRows;
    TStrongObjectPtr<UVRLCharacterPreset> CharacterStyle;
    TStrongObjectPtr<UVRLMaterialPreset> MaterialStyleAsset;
    TSharedPtr<SVerticalBox> MappingBox;
    TWeakObjectPtr<AActor> StyleRoot;
    bool WithLighting=false,WithFX=false;
    double NextStyles=0;
    int MatchedCount()const{
        int N=0;
        if(CharacterStyle.IsValid())for(auto& R:StyleRows)if(CharacterStyle->Entries.IsValidIndex(R.From))N++;
        return N;
    }
    void Rematch(){
        for(auto& R:StyleRows)R.From=FVRLStyles::Match(CharacterStyle.Get(),R.M.Get(),R.Role);
    }
    FString EntryName(int I)const{
        if(!CharacterStyle.IsValid() || !CharacterStyle->Entries.IsValidIndex(I))return TEXT("Skip");
        auto& E=CharacterStyle->Entries[I];
        return FString::Printf(TEXT("%d. %s (%s)"),I+1,*E.Label,*E.Role.ToString());
    }
    TSharedRef<SWidget> StyleMenu(int I,bool Role){
        FMenuBuilder Menu(true,nullptr);
        if(!StyleRows.IsValidIndex(I))return Menu.MakeWidget();
        auto Weak=StyleRows[I].M;
        if(Role){
            for(FName K:{FName("Other"),FName("Skin"),FName("Face"),FName("Hair"),FName("Cloth"),FName("Eye"),FName("Accessory")})
                Menu.AddMenuEntry(T(K.ToString()),FText(),FSlateIcon(),FUIAction(FExecuteAction::CreateSPLambda(this,[this,I,K,Weak](){
                    if(StyleRows.IsValidIndex(I) && StyleRows[I].M==Weak){
                        StyleRows[I].Role=K;StyleRows[I].From=FVRLStyles::Match(CharacterStyle.Get(),Weak.Get(),K);
                    }
                })));
        }else if(CharacterStyle.IsValid()){
            for(int J=-1;J<CharacterStyle->Entries.Num();J++)
                Menu.AddMenuEntry(T(EntryName(J)),FText(),FSlateIcon(),FUIAction(FExecuteAction::CreateSPLambda(this,[this,I,J,Weak](){
                    if(StyleRows.IsValidIndex(I) && StyleRows[I].M==Weak)StyleRows[I].From=J;
                })));
        }
        return Menu.MakeWidget();
    }
    bool SyncStyles(){
        TArray<FStyleRow> Rows;
        for(auto Choice:Choices()){
            auto* P=Cast<UMeshComponent>(Choice.Part.Get());
            if(!P || P->IsVisualizationComponent() || P->IsEditorOnly())continue;
            auto* M=Cast<UMaterialInstanceConstant>(P->GetMaterial(Choice.Index));
            if(!FVRLStyles::Editable(M))continue;
            int I=Rows.IndexOfByPredicate([M](const FStyleRow& R){return R.M.Get()==M;});
            if(I<0){I=Rows.AddDefaulted();Rows[I].M=M;Rows[I].Owner=P->GetOwner()->GetActorLabel();}
            Rows[I].Users++;
            auto* Line=Cast<UMaterialInstanceConstant>(P->GetOverlayMaterial(true,Choice.Index));
            if(Line && Line->GetMaterial() && Line->GetMaterial()->GetPathName()==TEXT("/VRLStylized/Core/M_VRLOutline.M_VRLOutline"))Rows[I].Lines.AddUnique(Line);
        }
        bool Changed=StyleRoot!=Target || Rows.Num()!=StyleRows.Num();
        for(int I=0;I<Rows.Num() && !Changed;I++)Changed=Rows[I].M!=StyleRows[I].M || Rows[I].Users!=StyleRows[I].Users || Rows[I].Lines!=StyleRows[I].Lines;
        if(!Changed)return false;
        StyleRoot=Target;StyleRows=MoveTemp(Rows);MappingBox->ClearChildren();
        for(int I=0;I<StyleRows.Num();I++){
            auto& R=StyleRows[I];R.Role=FVRLStyles::Guess(R.M.Get(),R.Users==1?R.Owner:FString());
            MappingBox->AddSlot().AutoHeight().Padding(2,5)[SNew(STextBlock).AutoWrapText(true)
                .Text(T(FString::Printf(TEXT("%d. %s / %s (%d slots)"),I+1,*R.M->GetName(),*R.Owner,R.Users)))];
            MappingBox->AddSlot().AutoHeight()[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(.36f).Padding(1)[SNew(SComboButton).OnGetMenuContent(this,&SPanelTools::StyleMenu,I,true)
                    .ButtonContent()[SNew(STextBlock).Text_Lambda([this,I](){return T(StyleRows.IsValidIndex(I)?StyleRows[I].Role.ToString():FString());})]]
                +SHorizontalBox::Slot().FillWidth(.64f).Padding(1)[SNew(SComboButton).IsEnabled_Lambda([this](){return CharacterStyle.IsValid();})
                    .OnGetMenuContent(this,&SPanelTools::StyleMenu,I,false).ButtonContent()[SNew(STextBlock).AutoWrapText(true)
                    .Text_Lambda([this,I](){return T(EntryName(StyleRows.IsValidIndex(I)?StyleRows[I].From:-1));})]]];
        }
        Rematch();return true;
    }
    template<class AssetType>
    AssetType* CreateStyle(const FString& Prefix){
        FString Path,Name;
        FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(TEXT("/Game/VRL/Presets/")+Prefix,TEXT(""),Path,Name);
        return NewObject<AssetType>(CreatePackage(*Path),*Name,RF_Public|RF_Standalone|RF_Transactional);
    }
    void SaveStyleAsset(UObject* Asset){
        FAssetRegistryModule::AssetCreated(Asset);Asset->MarkPackageDirty();
        TArray<UPackage*> Packages={Asset->GetOutermost()};
        Status=(UEditorLoadingAndSavingUtils::SavePackages(Packages,false)?FString(TEXT("Saved ")):FString(TEXT("Preset unsaved. Check Output Log. ")) )+Asset->GetPathName();
    }
    bool SceneReady(bool Save){
        BindLighting();BindEdges();
        if(WithLighting && !LightingKey.IsValid()){Status=TEXT("Choose a directional key in Lighting or uncheck scene lighting.");return false;}
        if(WithFX && !Inner.IsValid()){Status=TEXT("Set up a Rendering effect first or uncheck shared rendering.");return false;}
        if(!Save && WithLighting && (!CharacterStyle->HasLight || (!CharacterStyle->Rig.IsEmpty() && !LightingRig.IsValid()))){
            Status=TEXT("Check preset lighting and add the Lighting Controller, or uncheck scene lighting.");return false;
        }
        if(!Save && WithFX && CharacterStyle->Effects.IsEmpty()){Status=TEXT("No shared rendering in this preset. Uncheck shared rendering.");return false;}
        return true;
    }
    void PresetAction(bool Save,bool Character,bool All=false,bool Graphic=false){
        if(!GEditor || GEditor->PlayWorld){Status=TEXT("Stop Play mode first.");return;}
        if(SyncStyles() && Character){Status=TEXT("Target changed. Review the new role mapping first.");return;}
        if(StyleRows.IsEmpty()){Status=TEXT("Select a root with active Toon instances. Exit Original comparison first.");return;}
        if(!Character && !All && !FVRLStyles::Editable(Current())){Status=TEXT("Select an editable Toon material.");return;}
        if(!Save && !Graphic && (Character?!CharacterStyle.IsValid():!MaterialStyleAsset.IsValid())){
            Status=TEXT("Choose a preset first.");return;
        }
        if(Character && !Save && MatchedCount()==0){Status=TEXT("Choose a source for at least one material.");return;}
        if(Character && !SceneReady(Save))return;
        if(Save){
            if(Character)CharacterStyle.Reset(CreateStyle<UVRLCharacterPreset>(TEXT("CP_")+Target->GetName()));
            else MaterialStyleAsset.Reset(CreateStyle<UVRLMaterialPreset>(TEXT("MP_")+Current()->GetName()));
        }
        FScopedTransaction Tx(T(TEXT("Apply VRL preset")),!Save);
        auto BuiltIn=FVRLStyles::Graphic();
        int Count=0;
        for(auto& R:StyleRows){
            if(!R.M.IsValid() || (!Character && !All && R.M.Get()!=Current()))continue;
            if(Character && !Save && !CharacterStyle->Entries.IsValidIndex(R.From))continue;
            auto& E=Character?(Save?CharacterStyle->Entries.AddDefaulted_GetRef():CharacterStyle->Entries[R.From]):(Graphic?BuiltIn:MaterialStyleAsset->Style);
            if(Save)E.Role=R.Role;
            FVRLStyles::Transfer(E,R.M.Get(),Save,Character,R.Lines.IsEmpty()?nullptr:R.Lines[0].Get());
            if(!Save && E.Scalars.Contains(TEXT("OutlineWidth")))for(int I=1;I<R.Lines.Num();I++)if(auto* L=R.Lines[I].Get()){
                L->Modify();
                for(FName K:{FName("OutlineWidth"),FName("OutlineOpacity"),FName("DeformationInfluence"),FName("OutlineMinWidth"),FName("OutlineMaxWidth")})if(auto* V=E.Scalars.Find(K))L->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(K),*V);
                if(auto* C=E.Colors.Find(TEXT("OutlineColor")))L->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("OutlineColor")),*C);
                L->PostEditChange();
            }
            ++Count;
        }
        if(Character)FVRLStyles::Scene(CharacterStyle.Get(),WithLighting?LightingKey.Get():nullptr,WithFX?Inner.Get():nullptr,Save);
        if(Save){
            if(Character){Rematch();SaveStyleAsset(CharacterStyle.Get());}
            else SaveStyleAsset(MaterialStyleAsset.Get());
        }else{
            GEditor->RedrawLevelEditingViewports();
            Status=FString::Printf(TEXT("Applied to %d materials. Ctrl+Z to undo. Save All to keep edits."),Count);
        }
    }
