// X = height from chin to forehead, Y = left-to-right split, Z = tangent.
struct FVRLFaceBoundary
{
    TArray<FVector3f> Keys={{0,.5f,0},{.32f,.51f,0},{.43f,.41f,0},{.53f,.49f,0},{.72f,.52f,0},{1,.5f,0}};
    static constexpr int Segments=64;
    static constexpr const TCHAR* Tag=TEXT("VRL.FaceBoundary.v1");
    float Evaluate(float Height)const{
        for(int I=1;I<Keys.Num();I++){
            auto A=Keys[I-1],B=Keys[I];
            if(Height>B.X)continue;
            float Span=B.X-A.X;
            return FMath::Clamp(FMath::CubicInterp(A.Y,A.Z*Span,B.Y,B.Z*Span,(Height-A.X)/Span),0.f,1.f);
        }
        return Keys.Last().Y;
    }
    FString Serialize()const{
        FString S;
        for(auto K:Keys)S+=FString::Printf(TEXT("%.9g,%.9g,%.9g;"),K.X,K.Y,K.Z);
        return S;
    }
    bool Load(UTexture2D* Tex){
        if(!Tex)return false;
        FString S=Tex->GetPackage()->GetMetaData().GetValue(Tex,Tag);
        TArray<FString> Rows;
        S.ParseIntoArray(Rows,TEXT(";"),true);
        if(Rows.Num()<2 || Rows.Num()>128)return false;
        TArray<FVector3f> Parsed;
        for(auto& Row:Rows){
            TArray<FString> Values;
            Row.ParseIntoArray(Values,TEXT(","),false);
            FVector3f K;
            if(Values.Num()!=3 || !LexTryParseString(K.X,*Values[0]) || !LexTryParseString(K.Y,*Values[1]) ||
               !LexTryParseString(K.Z,*Values[2]) || K.ContainsNaN() || K.X<0 || K.X>1 || K.Y<0 || K.Y>1 ||
               FMath::Abs(K.Z)>64 || (!Parsed.IsEmpty() && K.X-Parsed.Last().X<.0009f))return false;
            Parsed.Add(K);
        }
        if(Parsed[0].X!=0 || Parsed.Last().X!=1)return false;
        Keys=MoveTemp(Parsed);
        return true;
    }
    TArray<FColor> Raster(int Size)const{
        float X[Segments+1];
        constexpr float B=1.f/Segments;
        for(int I=0;I<=Segments;I++)X[I]=Evaluate(I*B);
        TArray<FColor> Pixels;
        Pixels.SetNumUninitialized(Size*Size);
        for(int Y=0;Y<Size;Y++){
            // UE texture rows start at the forehead.
            float V=1-(Y+.5f)/Size;
            int Row=int(V*Segments);
            float Split=FMath::Lerp(X[Row],X[Row+1],V*Segments-Row);
            for(int U=0;U<Size;U++){
                float P=(U+.5f)/Size,Best=.25f;
                for(int I=0;I<Segments;I++){
                    float Dx=P-X[I],Dy=V-I*B,A=X[I+1]-X[I];
                    float T0=FMath::Clamp((Dx*A+Dy*B)/(A*A+B*B),0.f,1.f);
                    Dx-=T0*A;Dy-=T0*B;
                    Best=FMath::Min(Best,Dx*Dx+Dy*Dy);
                }
                uint8 Value=uint8(FMath::RoundToInt(255*(.5f+(P<Split?-1.f:1.f)*FMath::Sqrt(Best))));
                Pixels[Y*Size+U]=FColor(Value,Value,Value,255);
            }
        }
        return Pixels;
    }
    void Bake(UTexture2D* Tex)const{
        auto Pixels=Raster(256);
        Tex->Source.Init(256,256,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Pixels.GetData()));
        Tex->SRGB=false;Tex->CompressionSettings=TC_EditorIcon;
        Tex->MipGenSettings=TMGS_NoMipmaps;Tex->NeverStream=true;
        Tex->AddressX=Tex->AddressY=TA_Clamp;Tex->Filter=TF_Bilinear;
        Tex->GetPackage()->GetMetaData().SetValue(Tex,Tag,*Serialize());
        Tex->PostEditChange();
        Tex->MarkPackageDirty();
    }
};

class SVRLFaceCurve final:public SLeafWidget
{
    static constexpr int N=64;
    TArray<FColor> Preview;
    TArray<FVRLFaceBoundary> History;
    int Selected=2;
    bool Drag=false;
    FVector2f Plot(const FGeometry& G)const{
        float W=G.GetLocalSize().X;
        return FVector2f(FMath::Max(1.f,W-FMath::Min(124.f,W*.35f)-26),112);
    }
    FVector2f Point(const FGeometry& G,float X,float Y)const{
        return FVector2f(7,7)+FVector2f(X,1-Y)*Plot(G);
    }
    int Near(const FGeometry& G,FVector2f Mouse)const{
        float Best=9;int Index=-1;
        for(int I=0;I<Curve.Keys.Num();I++){
            auto K=Curve.Keys[I];
            float D=(Point(G,K.X,K.Y)-Mouse).Size();
            if(D<Best){Best=D;Index=I;}
        }
        return Index;
    }
    void Update(){Preview=Curve.Raster(N);Invalidate(EInvalidateWidgetReason::Paint);}
public:
    FVRLFaceBoundary Curve;
    SLATE_BEGIN_ARGS(SVRLFaceCurve){} SLATE_END_ARGS()
    void Construct(const FArguments&){SetClipping(EWidgetClipping::ClipToBounds);Update();}
    void Remember(){if(History.Num()>=64)History.RemoveAt(0);History.Add(Curve);}
    void Replace(const FVRLFaceBoundary& Other){Remember();Curve=Other;Selected=0;Update();}
    void Undo(){if(!History.IsEmpty()){Curve=History.Pop();Selected=0;Update();}}
    float Value(int I)const{return Curve.Keys[Selected][I];}
    void Set(int I,float V){
        auto& Keys=Curve.Keys;
        if(I==0){
            if(!Selected || Selected==Keys.Num()-1)return;
            V=FMath::Clamp(V,Keys[Selected-1].X+.001f,Keys[Selected+1].X-.001f);
        }
        if(Value(I)!=V){Keys[Selected][I]=V;Update();}
    }
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D(280,128);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 L,const FWidgetStyle&,bool)const override{
        auto Box=[&](FVector2f P,FVector2f S,FLinearColor Color,int Layer){
            FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(S,FSlateLayoutTransform(P)),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Color);
        };
        auto Size=Plot(G);
        Box({7,7},Size,FLinearColor(.013f,.018f,.025f),L);
        for(int I=1;I<4;I++){
            Box(Point(G,I*.25f,1),{1,Size.Y},FLinearColor(.08f,.09f,.11f),L+1);
            Box(Point(G,0,I*.25f),{Size.X,1},FLinearColor(.08f,.09f,.11f),L+1);
        }
        TArray<FVector2f> Line;
        for(int I=0;I<=64;I++)Line.Add(Point(G,I/64.f,Curve.Evaluate(I/64.f)));
        FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Line,ESlateDrawEffect::None,FLinearColor(0,.82f,.95f),true,2);
        for(int I=0;I<Curve.Keys.Num();I++){
            auto K=Curve.Keys[I];
            Box(Point(G,K.X,K.Y)-FVector2f(4,4),{8,8},I==Selected?FLinearColor(1,.5f,.05f):FLinearColor::White,L+3);
        }
        float Side=FMath::Min(112.f,float(G.GetLocalSize().X)*.35f);
        for(int Y=0;Y<N;Y++){
            TArray<FSlateGradientStop> Stops;
            Stops.Reserve(N);
            for(int X=0;X<N;X++){
                float V=Preview[Y*N+X].R/255.f;
                Stops.Emplace(FVector2f((X+.5f)*Side/N,0),FLinearColor(V,V,V));
            }
            FSlateDrawElement::MakeGradient(Out,L,G.ToPaintGeometry(FVector2f(Side,Side/N+1),FSlateLayoutTransform(FVector2f(Size.X+19,7+Y*Side/N))),Stops,Orient_Vertical);
        }
        return L+3;
    }
    virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)override{
        FVector2f P(G.AbsoluteToLocal(E.GetScreenSpacePosition()));
        int I=Near(G,P);
        if(E.GetEffectingButton()==EKeys::RightMouseButton){
            if(I>0 && I<Curve.Keys.Num()-1){Remember();Curve.Keys.RemoveAt(I);Selected=I-1;Update();}
            return FReply::Handled();
        }
        if(I<0 || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        Remember();Selected=I;Drag=true;Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& G,const FPointerEvent& E)override{
        FVector2f P(G.AbsoluteToLocal(E.GetScreenSpacePosition()));
        auto Q=(P-FVector2f(7,7))/Plot(G);
        if(E.GetEffectingButton()==EKeys::LeftMouseButton && Q.Y>=0 && Q.Y<=1 && Curve.Keys.Num()<128){
            for(int I=1;I<Curve.Keys.Num();I++)if(Q.X>=Curve.Keys[I-1].X+.001f && Q.X<=Curve.Keys[I].X-.001f){
                Remember();Curve.Keys.Insert(FVector3f(Q.X,1-Q.Y,0),I);Selected=I;Update();break;
            }
        }
        return FReply::Handled();
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E)override{
        if(!Drag || !HasMouseCapture())return FReply::Unhandled();
        auto Q=(FVector2f(G.AbsoluteToLocal(E.GetScreenSpacePosition()))-FVector2f(7,7))/Plot(G);
        Set(0,Q.X);Set(1,FMath::Clamp(1-Q.Y,0.f,1.f));
        return FReply::Handled();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&)override{Drag=false;}
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E)override{
        if(!Drag || E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        Drag=false;return FReply::Handled().ReleaseMouseCapture();
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLBoundaryTest,"VRL.Editor.FaceSDF",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLBoundaryTest::RunTest(const FString&){
    FVRLFaceBoundary Curve;
    TestTrue(TEXT("Default nose"),FMath::IsNearlyEqual(Curve.Evaluate(.43f),.41f));
    auto* Tex=NewObject<UTexture2D>(GetTransientPackage(),NAME_None,RF_Transient);
    Curve.Bake(Tex);
    TestTrue(TEXT("Linear sampler"),MaterialExpressionUtils::GetSamplerTypeForTexture(Tex)==SAMPLERTYPE_LinearColor);
    TestTrue(TEXT("Source"),Tex->Source.GetSizeX()==256 && Tex->Source.GetSizeY()==256 && !Tex->SRGB);
    FVRLFaceBoundary Copy;
    Copy.Keys.Empty();
    TestTrue(TEXT("Stored curve"),Copy.Load(Tex) && Copy.Keys==Curve.Keys);
    auto* Master=LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin"));
    if(!TestNotNull(TEXT("Body Skin"),Master))return false;
    auto* MI=NewObject<UMaterialInstanceConstant>(GetTransientPackage(),NAME_None,RF_Transient);
    MI->SetParentEditorOnly(Master);
    FMaterialParameterInfo Param(TEXT("ProjectedSDF"));
    UTexture* Map=nullptr;
    TestTrue(TEXT("SDF input"),MI->GetTextureParameterValue(Param,Map) && Map!=nullptr);
    MI->SetTextureParameterValueEditorOnly(Param,Tex);
    TestTrue(TEXT("Material assignment"),MI->GetTextureParameterValue(Param,Map) && Map==Tex);
    Curve.Keys={{0,.5f,0},{1,.5f,0}};
    auto Pixels=Curve.Raster(256);
    int Errors=0;
    for(int I=0;I<Pixels.Num();I++)if(Pixels[I].R!=I%256)Errors++;
    TestEqual(TEXT("Straight signed distance"),Errors,0);
    Curve.Keys={{0,.25f,0},{1,.75f,0}};
    auto Tilt=Curve.Raster(64);
    TestTrue(TEXT("Forehead at top"),Tilt[32].R<128 && Tilt[63*64+32].R>128);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLManualFaceTest,"VRL.Editor.FaceAnchors",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLManualFaceTest::RunTest(const FString&){
    auto* Master=LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin"));
    if(!Master)return false;
    for(auto K:{TEXT("FaceEnabled"),TEXT("FaceClean"),TEXT("FaceMatchShadow"),TEXT("FaceRampPoint")}){
        float V=0;TestTrue(K,Master->GetScalarParameterValue(FMaterialParameterInfo(K),V) && V>0);
    }
    auto* World=GEditor->GetEditorWorldContext().World();
    int Count=0;
    for(TActorIterator<ASkeletalMeshActor> It(World);It;++It){
        auto* M=It->GetSkeletalMeshComponent();
        if(!M->DoesSocketExist(TEXT("Head")) || !M->DoesSocketExist(TEXT("Eye_L")) || !M->DoesSocketExist(TEXT("Eye_R")))continue;
        auto* F=NewObject<UVRLFaceFrame>(GetTransientPackage(),NAME_None,RF_Transient);
        F->Target=M;
        auto A=M->GetSocketLocation(TEXT("Eye_L")),B=M->GetSocketLocation(TEXT("Eye_R"));
        F->SetAnchors(A,B,M->GetUpVector());
        auto H=M->GetSocketTransform(TEXT("Head"));
        TestTrue(TEXT("Local positions"),F->bUseAnchors && H.TransformPosition(F->LocalA).Equals(A,.0001) && H.TransformPosition(F->LocalB).Equals(B,.0001));
        TestTrue(TEXT("Local up"),H.TransformVectorNoScale(F->LocalUp).Equals(M->GetUpVector(),.0001));
        Count++;
    }
    AddInfo(FString::Printf(TEXT("VRLAnchors tested %d meshes"),Count));
    return true;
}
#endif
