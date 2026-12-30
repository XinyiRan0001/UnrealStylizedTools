    FVRLQuality QualityPlan;
    int QualityTier=1;
    bool SharedQuality=false;
    TWeakObjectPtr<AActor> ReportRoot,PlanRoot;
    TArray<FVRLQuality::FChange> PendingChanges;
    TSharedPtr<SVerticalBox> PerfResults,QualityResults;
    static void PerfText(TSharedRef<SVerticalBox> Out,const FString& Text){
        Out->AddSlot().AutoHeight().Padding(2,3)[SNew(STextBlock).AutoWrapText(true).Text(T(Text))];
    }
    static void PerfAsset(TSharedRef<SVerticalBox> Out,UObject* Asset,const FString& Text){
        TWeakObjectPtr<UObject> Ref=Asset;
        Out->AddSlot().AutoHeight().Padding(1)[SNew(SButton).IsEnabled(Asset && Asset->IsAsset())
            .ToolTipText(T(GetPathNameSafe(Asset))).OnClicked_Lambda([Ref](){
                if(GEditor && Ref.IsValid())GEditor->SyncBrowserToObject(Ref.Get());
                return FReply::Handled();
            })[SNew(STextBlock).Text(T(Text)).AutoWrapText(true)]];
    }
    void AnalyzeModel(){
        PerfResults->ClearChildren();ReportRoot=Target;
        auto Parts=FVRLPerformance::Parts(Target.Get());
        if(Parts.IsEmpty()){Status=TEXT("Select a character root with visible meshes.");return;}
        FVRLPerformance Data;Data.Analyze(Parts);
        auto Out=PerfResults.ToSharedRef();
        PerfText(Out,FString::Printf(TEXT("Model snapshot / %s\nRenderers / skinned     %d / %d\nLOD 0 triangles     %s\nMaterial slots / unique     %d / %d\nToon / alpha clipped     %d / %d\nDynamic hair masks     %d\nTextures / estimated GPU     %d / %.2f MiB"),
            *Target->GetActorLabel(),Data.Meshes,Data.Skinned,*FText::AsNumber(Data.Triangles).ToString(),Data.Slots,Data.Materials.Num(),Data.Toon,Data.Cuts,Data.Dynamic,Data.Textures.Num(),Data.Bytes/1048576.));
        PerfText(Out,TEXT("Visible mesh components before camera culling, batching and extra passes. Texture estimates count assigned mip chains once, excluding render targets. Verify GPU time and residency on device."));
        auto List=[&](const TCHAR* Title){
            auto Content=SNew(SVerticalBox);
            Out->AddSlot().AutoHeight().Padding(0,3)[SNew(SExpandableArea).InitiallyCollapsed(true)
                .HeaderContent()[SNew(STextBlock).Text(T(Title))].BodyContent()[Content]];
            return Content;
        };
        auto Mats=List(TEXT("Materials and enabled features"));
        for(auto& Pair:Data.Materials){
            auto* Asset=FVRLPerformance::Editable(Pair.Key);
            PerfAsset(Mats,Asset?Asset:Pair.Key,FString::Printf(TEXT("%s / %d slots"),*Pair.Key->GetName(),Pair.Value));
            PerfText(Mats,Data.Features.FindRef(Pair.Key));
        }
        auto Maps=List(TEXT("Textures by estimated size"));
        for(auto& Pair:Data.Textures){
            auto* Tex=Pair.Key;
            auto Size=Pair.Value?FString::Printf(TEXT("%.2f MiB"),Pair.Value/1048576.):FString(TEXT("Unknown"));
            PerfAsset(Maps,Tex,Tex->GetName()+TEXT(" / ")+Size);
            if(auto* Image=Cast<UTexture2D>(Tex))PerfText(Maps,FString::Printf(TEXT("%d x %d / %s / %d mips"),Image->GetSizeX(),Image->GetSizeY(),GetPixelFormatString(Image->GetPixelFormat()),Image->GetNumMips()));
        }
        for(auto& Note:Data.Notes)PerfText(Out,Note);
        Status=TEXT("Snapshot ready. Analyze again after edits.");
    }
    void ResetQuality(){
        PendingChanges.Reset();PlanRoot.Reset();QualityResults->ClearChildren();
    }
    void ReviewQuality(bool Commit){
        if(!GEditor || GEditor->PlayWorld || !Target.IsValid()){ResetQuality();Status=TEXT("Select a model in edit mode.");return;}
        TArray<UMaterialInstanceConstant*> List;
        for(auto* P:FVRLPerformance::Parts(Target.Get()))for(int I=0;I<P->GetNumMaterials();I++)
            if(auto* M=FVRLPerformance::Editable(P->GetMaterial(I)))List.AddUnique(M);
        if(List.IsEmpty()){ResetQuality();Status=TEXT("No active editable Toon materials. Exit Original comparison first.");return;}
        if(SharedQuality){
            BindEdges();
            if(!Inner.IsValid()){ResetQuality();Status=TEXT("No shared VRL effects found. Uncheck shared rendering or set up Rendering first.");return;}
        }
        auto Plan=QualityPlan.Plan(List,SharedQuality?Inner.Get():nullptr,QualityTier);
        if(Commit){
            if(PlanRoot!=Target || PendingChanges.IsEmpty() || Plan!=PendingChanges || !QualityPlan.Apply(PendingChanges)){
                ResetQuality();Status=TEXT("Target or parameters changed. Preview again.");return;
            }
            Status=FString::Printf(TEXT("Applied %d changes. Ctrl+Z to undo. Analyze again to refresh."),Plan.Num());
            ResetQuality();PerfResults->ClearChildren();return;
        }
        ResetQuality();PlanRoot=Target;PendingChanges=MoveTemp(Plan);
        auto Out=QualityResults.ToSharedRef();
        PerfText(Out,FString::Printf(TEXT("Preview / %d Toon materials / %d changes"),List.Num(),PendingChanges.Num()));
        UObject* Last=nullptr;
        for(auto& C:PendingChanges){
            auto* Obj=C.Target.Get();
            if(Obj!=Last){
                Last=Obj;
                if(Obj->IsAsset())PerfAsset(Out,Obj,Obj->GetName());else PerfText(Out,TEXT("Level / ")+Obj->GetName());
            }
            PerfText(Out,FString::Printf(TEXT("%s    %.4g  ->  %.4g"),*C.Label,C.Current,C.Next));
        }
        Status=PendingChanges.IsEmpty()?TEXT("No changes needed for this tier."):TEXT("Preview ready. No assets changed.");
    }
