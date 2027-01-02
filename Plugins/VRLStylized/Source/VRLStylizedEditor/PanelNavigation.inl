// Search and layout are editor-only. No display setting is stored on the actor.
struct FToolGroup {
    FString Name,Terms;
    int32 Tab=0;
    TWeakPtr<SExpandableArea> Area;
    bool WasOpen=false,Visible=false;
};
TArray<FToolGroup> Groups;
bool Basic=false;
int32 VisibleCount=0;
static const TCHAR* TabLabel(int32 I){
    static const TCHAR* Labels[]={TEXT("Setup"),TEXT("Material"),TEXT("Face & Eyes"),TEXT("Lighting"),TEXT("Rendering"),TEXT("Diagnostics"),TEXT("Presets"),TEXT("Hair"),TEXT("Motion")};
    return Labels[I];
}
static bool Essential(const FString& Name){
    static const TSet<FString> Extra={
        TEXT("Material Preview"),TEXT("Normal Editing"),TEXT("Shadow Mask"),TEXT("Artistic Skin"),
        TEXT("Material Lighting"),TEXT("Body Skin Diagnostics"),TEXT("Environment"),TEXT("Local Skin Preset"),
        TEXT("Animation-driven outlines"),TEXT("Shader Feature Optimization"),TEXT("Socket UV Regions")
    };
    return !Extra.Contains(Name);
}
void IndexControl(const FString& Label){
    if(Groups.Num())Groups.Last().Terms+=TEXT(" ")+Label;
}
void FilterTools(const FString& Input,bool Top=true){
    bool WasSearching=!Query.IsEmpty();
    Query=Input.TrimStartAndEnd();
    TArray<FString> Words;
    Query.ParseIntoArrayWS(Words);
    VisibleCount=0;
    for(auto& G:Groups){
        G.Visible=Favorites?Favorite(G.Name):(!Query.IsEmpty() || (G.Tab==Page && (!Basic || Essential(G.Name))));
        for(auto& Word:Words)if(!G.Terms.Contains(Word)){G.Visible=false;break;}
        VisibleCount+=G.Visible;
        if(auto Area=G.Area.Pin()){
            if(!WasSearching && !Query.IsEmpty())G.WasOpen=Area->IsExpanded();
            if(!Query.IsEmpty() && G.Visible)Area->SetExpanded(true);
            if(WasSearching && Query.IsEmpty())Area->SetExpanded(G.WasOpen);
        }
    }
    UpdateShortcuts();
    if(Top && Scroll)Scroll->ScrollToStart();
}
void Navigate(int32 Next){
    Page=Next;Favorites=false;
    if(Search)Search->SetText(FText::GetEmpty());
    FilterTools(FString());
}
void SetBasic(bool On){
    Basic=On;
    GConfig->SetBool(TEXT("VRLPanel"),TEXT("Basic"),Basic,GEditorPerProjectIni);
    FilterTools(Query);
}
TSharedRef<SWidget> ResetControl(FName Key,int Channel,bool SkinOnly=false){
    return SNew(SButton).ContentPadding(FMargin(4,1)).Text(T(TEXT("Reset")))
        .ToolTipText(T(TEXT("Copy the parent material value to this control. Linked skin edits also apply. Undo with Ctrl+Z.")))
        .IsEnabled_Lambda([this,Key,SkinOnly](){
            auto* MI=Edited(Key);
            return GEditor && !GEditor->PlayWorld && MI && MI->Parent && (!SkinOnly || IsBody());
        })
        .OnClicked_Lambda([this,Key,Channel](){
            auto* MI=Edited(Key);
            if(!MI || !MI->Parent || GEditor->PlayWorld)return FReply::Handled();
            FMaterialParameterInfo Info(Key);
            float Value=0;
            FLinearColor Color;
            if(Channel==-1){
                if(!MI->Parent->GetScalarParameterValue(Info,Value))return FReply::Handled();
                Write(Key,-1,Value);
            }else if(MI->Parent->GetVectorParameterValue(Info,Color)){
                if(Channel>=0)Write(Key,Channel,Color.Component(Channel));
                else{
                    FScopedTransaction Tx(T(TEXT("Reset VRL color")));
                    MI->Modify();
                    MI->SetVectorParameterValueEditorOnly(Info,Color);
                    MI->PostEditChange();
                    if(FVRLBatch::LinkedColor(Key))SyncFaceEdit(MI);
                    GEditor->RedrawLevelEditingViewports();
                }
            }
            return FReply::Handled();
        });
}
void BuildNavigation(TSharedRef<SVerticalBox> Header){
    GConfig->GetBool(TEXT("VRLPanel"),TEXT("Basic"),Basic,GEditorPerProjectIni);
    auto Tabs=SNew(SWrapBox).UseAllottedSize(true);
    for(int32 I:{0,1,2,7,3,4,8,6,5}){
        Tabs->AddSlot().Padding(1)[SNew(SButton).ContentPadding(FMargin(1,4)).Text(T(TabLabel(I))).HAlign(HAlign_Center)
            .ButtonColorAndOpacity_Lambda([this,I](){return FSlateColor(Page==I && Query.IsEmpty() && !Favorites?FLinearColor(.18f,.68f,1.25f):FLinearColor(.48f,.52f,.58f));})
            .OnClicked_Lambda([this,I](){Navigate(I);return FReply::Handled();})];
    }
    Header->AddSlot().AutoHeight().Padding(0,4)[Tabs];
    Header->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[SAssignNew(Search,SSearchBox).HintText(T(TEXT("Find tools or parameters")))
            .OnTextChanged_Lambda([this](const FText& X){FilterTools(X.ToString());})]
        +SHorizontalBox::Slot().AutoWidth().Padding(5,0)[SNew(SCheckBox)
            .ToolTipText(T(TEXT("Show pinned sections across all tabs.")))
            .IsChecked_Lambda([this](){return Favorites?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState X){Favorites=X==ECheckBoxState::Checked;FilterTools(Query);})
            [SNew(STextBlock).Text(T(TEXT("Favorites")))]]];
    auto Actions=SNew(SHorizontalBox);
    Header->AddSlot().AutoHeight().Padding(1,4)[Actions];
    for(bool Simple:{true,false})
        Actions->AddSlot().AutoWidth().Padding(1)[SNew(SButton).Text(T(Simple?TEXT("Basic"):TEXT("Advanced")))
            .ToolTipText(T(Simple?TEXT("Hide specialized groups. Search still finds them."):TEXT("Show all groups, including masks and diagnostics.")))
            .ButtonColorAndOpacity_Lambda([this,Simple](){return FSlateColor(Basic==Simple?FLinearColor(.18f,.68f,1.25f):FLinearColor(.48f,.52f,.58f));})
            .OnClicked_Lambda([this,Simple](){SetBasic(Simple);return FReply::Handled();})];
    Actions->AddSlot().VAlign(VAlign_Center).HAlign(HAlign_Center)[SNew(STextBlock).Text_Lambda([this](){const int N=VisibleCount+ShortcutCount;return T(N==1?FString(TEXT("1 item")):FString::Printf(TEXT("%d items"),N));})];
    for(bool Open:{true,false})
        Actions->AddSlot().AutoWidth().Padding(1)[SNew(SButton).Text(T(Open?TEXT("Expand"):TEXT("Collapse")))
            .ToolTipText(T(TEXT("Change all visible groups on this page.")))
            .OnClicked_Lambda([this,Open](){
                for(auto& G:Groups)if(G.Visible)if(auto Area=G.Area.Pin())Area->SetExpanded(Open);
                return FReply::Handled();
            })];
}

struct FQuickControl {
    FString Id,Label;
    int32 GroupIndex;
    TWeakPtr<SWidget> Button;
};
TArray<FQuickControl> Controls;
TSet<FString> SavedControls;
TSharedPtr<SVerticalBox> Shortcuts;
int32 ShortcutCount=0;
void UpdateShortcuts(){
    if(!Shortcuts)return;
    Shortcuts->ClearChildren();
    ShortcutCount=0;
    if(!Favorites)return;
    TArray<FString> Words;
    Query.ParseIntoArrayWS(Words);
    for(auto& C:Controls){
        if(!SavedControls.Contains(C.Id))continue;
        auto& G=Groups[C.GroupIndex];
        const FString Full=G.Name+TEXT("  /  ")+C.Label;
        if(Words.ContainsByPredicate([&](const FString& W){return !(Full+TEXT(" ")+C.Id).Contains(W);}))continue;
        ++ShortcutCount;
        Shortcuts->AddSlot().AutoHeight().Padding(1,2)[SNew(SButton).HAlign(HAlign_Left).Text(T(Full))
            .ToolTipText(T(TEXT("Open the parameter group. Some controls require a specific material or enabled feature.")))
            .OnClicked_Lambda([this,C](){
                const FQuickControl Selected=C;
                auto& Group=Groups[Selected.GroupIndex];
                Navigate(Group.Tab);
                if(!Group.Visible)Search->SetText(T(Group.Name));
                if(auto Area=Group.Area.Pin())Area->SetExpanded(true);
                if(auto Widget=Selected.Button.Pin())Scroll->ScrollDescendantIntoView(Widget,false,EDescendantScrollDestination::Center);
                Status=Selected.Label+TEXT("  /  Check the selected material and enable its feature if hidden.");
                return FReply::Handled();
            })];
    }
}
TSharedRef<SWidget> Bookmark(const TCHAR* Label,FName Param,int Channel){
    const FString Id=Groups.Last().Name+TEXT(".")+Param.ToString()+TEXT(".")+FString::FromInt(Channel);
    if(Favorite(Id))SavedControls.Add(Id);
    auto B=SNew(SButton).ContentPadding(FMargin(4,1))
        .ToolTipText(T(TEXT("Add or remove a shortcut in Favorites.")))
        .Text_Lambda([this,Id](){return T(SavedControls.Contains(Id)?TEXT("-"):TEXT("+"));})
        .ButtonColorAndOpacity_Lambda([this,Id](){return FSlateColor(SavedControls.Contains(Id)?FLinearColor(.18f,.68f,1.25f):FLinearColor(.42f,.46f,.5f));})
        .OnClicked_Lambda([this,Id](){
            if(!SavedControls.Remove(Id))SavedControls.Add(Id);
            GConfig->SetBool(TEXT("VRLFavorites"),*Id,SavedControls.Contains(Id),GEditorPerProjectIni);
            UpdateShortcuts();
            return FReply::Handled();
        });
    Controls.Add({Id,FString(Label),Groups.Num()-1,B});
    return B;
}
void CaptureTestLayout(){
    if(!FParse::Param(FCommandLine::Get(),TEXT("VRLPanelCapture")))return;
    TWeakPtr<SPanelTools> Weak=SharedThis(this);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak,Step=0](float)mutable{
        auto Panel=Weak.Pin();
        if(!Panel)return false;
        TArray<FColor> Pixels;
        FIntVector Size;
        if(FSlateApplication::Get().TakeScreenshot(Panel.ToSharedRef(),Pixels,Size) && Pixels.Num() && Pixels.Num()==Size.X*Size.Y){
            for(FColor& P:Pixels)P.A=255;
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Size.X,Size.Y,MakeArrayView(Pixels),Png);
            FFileHelper::SaveArrayToFile(Png,*(FPaths::ProjectSavedDir()/FString::Printf(TEXT("VRLLayout%d.png"),Step)));
        }
        if(Step==0)Panel->Navigate(1);
        if(Step==1)Panel->Search->SetText(T(TEXT("Lip Motion Strength")));
        return ++Step<3;
    }),.75f);
}
