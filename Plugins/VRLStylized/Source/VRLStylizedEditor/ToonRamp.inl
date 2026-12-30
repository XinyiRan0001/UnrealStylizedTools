// The texture owns the stops. Each panel owns only its selection and drag transaction.
class SVRLRampStrip final : public SLeafWidget
{
    TAttribute<UTexture2D*> Map;
    TUniquePtr<FScopedTransaction> Drag;
    mutable TWeakObjectPtr<UVRLToonRamp> Last;
    mutable int32 Selected=0;
    float At(const FGeometry& G,const FPointerEvent& E) const {
        return FMath::Clamp(float(G.AbsoluteToLocal(E.GetScreenSpacePosition()).X-7)/FMath::Max(1.f,float(G.GetLocalSize().X)-14),0.f,1.f);
    }
public:
    SLATE_BEGIN_ARGS(SVRLRampStrip){} SLATE_ATTRIBUTE(UTexture2D*,Texture) SLATE_END_ARGS()
    void Construct(const FArguments& Args){Map=Args._Texture;}
    static UVRLToonRamp* OwnerOf(UTexture2D* Texture){
        auto* R=Texture?Cast<UVRLToonRamp>(Texture->GetAssetUserDataOfClass(UVRLToonRamp::StaticClass())):nullptr;
        return R && R->Stops.Num()>=2?R:nullptr;
    }
    UVRLToonRamp* Ramp() const {
        auto* R=OwnerOf(Map.Get());
        if(R!=Last.Get()){Last=R;Selected=0;}
        Selected=R?FMath::Clamp(Selected,0,R->Stops.Num()-1):0;
        return R;
    }
    int32 Index()const{Ramp();return Selected;}
    FVRLRampStop Stop()const{auto* R=Ramp();return R?R->Stops[Selected]:FVRLRampStop();}
    bool Interior()const{auto* R=Ramp();return R && Selected>0 && Selected+1<R->Stops.Num();}
    void Cycle(int Delta){if(auto* R=Ramp())Selected=(Selected+Delta+R->Stops.Num())%R->Stops.Num();}
    void Begin(){if(!Drag)Drag=MakeUnique<FScopedTransaction>(T(TEXT("Adjust Toon ramp")));}
    void End(){Drag.Reset();}
    void Change(TFunctionRef<void(FVRLRampStop&)> Fn){
        auto* R=Ramp();
        if(!R)return;
        FScopedTransaction Tx(T(TEXT("Edit Toon ramp")),!Drag.IsValid());
        R->Modify(); Fn(R->Stops[Selected]); R->Bake();
        GEditor->RedrawLevelEditingViewports();
    }
    void MoveStop(float U){
        if(!Interior())return;
        auto& Keys=Ramp()->Stops;
        U=FMath::Clamp(U,Keys[Selected-1].Position+UVRLToonRamp::Step,Keys[Selected+1].Position-UVRLToonRamp::Step);
        if(!FMath::IsNearlyEqual(U,Stop().Position))Change([U](FVRLRampStop& S){S.Position=U;});
    }
    void Remove(){
        if(!Interior())return;
        FScopedTransaction Tx(T(TEXT("Remove Toon ramp stop")));
        auto* R=Ramp(); R->Modify(); R->Stops.RemoveAt(Selected); --Selected;
        R->Bake(); GEditor->RedrawLevelEditingViewports();
    }
    void Add(float U){
        if(auto* R=Ramp()){
            FScopedTransaction Tx(T(TEXT("Insert Toon ramp stop")));
            const int32 I=R->Insert(U);
            if(I!=INDEX_NONE){Selected=I;GEditor->RedrawLevelEditingViewports();}
        }
    }
    static FLinearColor Display(FLinearColor RGB){return FLinearColor::FromSRGBColor(RGB.ToFColor(false));}
    void PickColor(){
        TWeakObjectPtr<UVRLToonRamp> Ref=Ramp();
        const int32 I=Selected;
        FColorPickerArgs Args(Display(Stop().RGB),FOnLinearColorValueChanged::CreateLambda([Ref,I](FLinearColor C){
            auto* R=Ref.Get();
            if(!R || !R->Stops.IsValidIndex(I))return;
            FScopedTransaction Tx(T(TEXT("Change Toon ramp color")));
            R->Modify();
            const FColor RGB=C.ToFColor(true);
            R->Stops[I].RGB=FLinearColor(RGB.R/255.f,RGB.G/255.f,RGB.B/255.f,1);
            R->Bake();
            GEditor->RedrawLevelEditingViewports();
        }));
        Args.ParentWidget=AsShared();
        Args.bOnlyRefreshOnOk=true;
        OpenColorPicker(Args);
    }
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D(180,58);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool)const override{
        auto* R=Ramp();
        if(!R)return Layer;
        const float W=FMath::Max(1.f,float(G.GetLocalSize().X)-14);
        auto Rect=[&](int32 L,float X,float Y,float Width,float Height,FLinearColor Color){
            FSlateDrawElement::MakeBox(Out,L,G.ToPaintGeometry(FVector2f(Width,Height),FSlateLayoutTransform(FVector2f(X,Y))),
                FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Color);
        };
        const int32 Count=FMath::Clamp(FMath::CeilToInt(W),1,512);
        for(int32 I=0;I<Count;++I)Rect(Layer,7+I*W/Count,2,W/Count+1,34,Display(R->Sample(float(I)/FMath::Max(1,Count-1))));
        for(int32 I=0;I<R->Stops.Num();++I){
            const auto& S=R->Stops[I];
            const float X=7+S.Position*W;
            const int32 L=Layer+(Selected==I?3:1);
            Rect(L,X-6,37,12,17,Selected==I?FLinearColor::White:FLinearColor::Black);
            Rect(L+1,X-4,39,8,13,Display(S.RGB));
        }
        return Layer+4;
    }
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& G,const FPointerEvent& E)override{
        if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        End();
        if(G.AbsoluteToLocal(E.GetScreenSpacePosition()).Y<37)Add(At(G,E));
        else PickColor();
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)override{
        auto* R=Ramp();
        if(!R || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        const float U=At(G,E);
        for(int32 I=0;I<R->Stops.Num();++I)
            if(FMath::Abs(R->Stops[I].Position-U)<FMath::Abs(R->Stops[Selected].Position-U))Selected=I;
        if(Interior()){Begin();return FReply::Handled().CaptureMouse(SharedThis(this));}
        return FReply::Handled();
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E)override{
        if(!HasMouseCapture())return FReply::Unhandled();
        MoveStop(At(G,E));return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E)override{
        if(!HasMouseCapture() || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        End();return FReply::Handled().ReleaseMouseCapture();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&)override{End();}
};
