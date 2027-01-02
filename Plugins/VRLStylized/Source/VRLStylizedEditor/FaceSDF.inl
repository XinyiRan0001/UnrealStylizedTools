// X = height from chin to forehead, Y = left-to-right split, Z = tangent.
struct FVRLFaceBoundary
{
    TArray<FVector3f> Keys={{0,.5f,0},{.32f,.51f,0},{.43f,.41f,0},{.53f,.49f,0},{.72f,.52f,0},{1,.5f,0}};
    // Optional anatomical landmarks in texture space. Manual curves keep their original field.
    float NoseHeight=-1,Center=.5f;
    static constexpr const TCHAR* ProfileTag=TEXT("VRL.NoseProfile.v1");
    float Smoothness=.5f;
    struct FDetail {
        float Nose=1,Lips=0,Height=.21f,Width=.018f,Chin=0;
        float Upper=.008f,Lower=.01f,Jaw=.13f,JawDepth=.006f,Tip=.016f;
        float& Control(int I){
            switch(I){case 0:return Nose;case 1:return Lips;case 2:return Height;case 3:return Width;default:return Chin;}
        }
    } Detail;
    static constexpr const TCHAR* DetailTag=TEXT("VRL.FaceDetail.v2");
    FString DetailData()const{
        const auto& D=Detail;
        return FString::Printf(TEXT("%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g"),
            D.Nose,D.Lips,D.Height,D.Width,D.Chin,D.Upper,D.Lower,D.Jaw,D.JawDepth,D.Tip);
    }
    static constexpr int Segments=256;
    static constexpr int Resolution=512;
    static constexpr const TCHAR* SmoothTag=TEXT("VRL.FaceContour.v1");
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
    // Convolve horizontal displacement along face height, never the light band.
    // A symmetric kernel preserves straight lines and leaves the artist keys intact.
    float Filtered(float Height)const{
        const float Radius=FMath::Min(.1f*Smoothness,FMath::Min(Height,1-Height));
        if(Radius<=0)return Evaluate(Height);
        float Sum=Evaluate(Height),Weights=1;
        for(int J=1;J<=24;++J){
            const float T=J/24.f;
            const float W=FMath::Exp(-4.5f*T*T);
            Sum+=W*(Evaluate(Height-Radius*T)+Evaluate(Height+Radius*T));
            Weights+=2*W;
        }
        return Sum/Weights;
    }
    // Apply measured relief after the broad filter. Negative offsets face the light sooner.
    float Contour(float H)const{
        const auto& D=Detail;
        auto Bell=[](float T){return FMath::Exp(-.5f*T*T);};
        const float T=(H-D.Height)/D.Width;
        const float Lip=D.Upper*Bell((T-.58f)/.32f)+D.Lower*Bell((T+.65f)/.39f)
            -.30f*(D.Upper+D.Lower)*Bell(T/.24f)-.2f*D.Upper*Bell((T-1.35f)/.42f);
        const float Jaw=D.Chin*D.JawDepth*Bell((H-D.Jaw)/.022f);
        float X=Filtered(H)-Lip*D.Lips-Jaw;
        if(NoseHeight>0)X-=(D.Nose-1)*D.Tip*Bell((H-NoseHeight)/.028f);
        return FMath::Clamp(X,0.f,1.f);
    }
    FString Serialize()const{
        FString S;
        for(auto K:Keys)S+=FString::Printf(TEXT("%.9g,%.9g,%.9g;"),K.X,K.Y,K.Z);
        return S;
    }
    bool HasValidDetail=false;
    bool Load(UTexture2D* Tex){
        HasValidDetail=false;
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
        NoseHeight=-1;Center=.5f;
        FString Profile=Tex->GetPackage()->GetMetaData().GetValue(Tex,ProfileTag);
        FString H,C;
        float H0=0,C0=0;
        if(Profile.Split(TEXT(","),&H,&C) && LexTryParseString(H0,*H) && LexTryParseString(C0,*C)
            && H0>0 && H0<1 && C0>0 && C0<1){NoseHeight=H0;Center=C0;}
        float Amount=0;
        FString Saved=Tex->GetPackage()->GetMetaData().GetValue(Tex,SmoothTag);
        Smoothness=LexTryParseString(Amount,*Saved) && FMath::IsFinite(Amount)?FMath::Clamp(Amount,0.f,1.f):0.f;
        Detail=FDetail();
        FString Encoded=Tex->GetPackage()->GetMetaData().GetValue(Tex,DetailTag);
        TArray<FString> Fields;
        Encoded.ParseIntoArray(Fields,TEXT(","),false);
        if(Fields.Num()==10){
            float Values[10]={};
            bool Valid=true;
            for(int I=0;I<10;++I)
                Valid&=LexTryParseString(Values[I],*Fields[I]) && FMath::IsFinite(Values[I]) && Values[I]>=0 && Values[I]<=2;
            if(Valid && Values[3]>=.005f && Values[3]<=.08f && Values[2]<=1 && Values[7]<=1 &&
                Values[5]<=.04f && Values[6]<=.04f && Values[8]<=.04f && Values[9]<=.04f){
                HasValidDetail=true;
                Detail={Values[0],Values[1],Values[2],Values[3],Values[4],Values[5],Values[6],Values[7],Values[8],Values[9]};
            }
        }
        Keys=MoveTemp(Parsed);
        return true;
    }
    TArray<float> Raster(int Size)const{
        float X[Segments+1];
        constexpr float B=1.f/Segments;
        for(int I=0;I<=Segments;I++)X[I]=Contour(I*B);
        TArray<float> Pixels;
        Pixels.SetNumUninitialized(Size*Size);
        for(int Y=0;Y<Size;Y++){
            // UE texture rows start at the forehead.
            float V=1-(Y+.5f)/Size;
            int Row=int(V*Segments);
            float Split=FMath::Lerp(X[Row],X[Row+1],V*Segments-Row);
            for(int U=0;U<Size;U++){
                float P=(U+.5f)/Size;
                // The crossing at this height bounds the nearest segment search.
                float Limit=FMath::Min(.5f,FMath::Abs(P-Split)),Best=Limit*Limit;
                int Start=FMath::Max(0,FMath::FloorToInt((V-Limit)*Segments));
                int End=FMath::Min(Segments,FMath::FloorToInt((V+Limit)*Segments)+1);
                for(int I=Start;I<End;I++){
                    float Dx=P-X[I],Dy=V-I*B,A=X[I+1]-X[I];
                    float T0=FMath::Clamp((Dx*A+Dy*B)/(A*A+B*B),0.f,1.f);
                    Dx-=T0*A;Dy-=T0*B;
                    Best=FMath::Min(Best,Dx*Dx+Dy*Dy);
                }
                float Signed=(P<Split?-1.f:1.f)*FMath::Sqrt(Best);
                if(NoseHeight>0 && Signed>0){
                    // A protruding nose faces the key sooner than the cheek. Steepen the
                    // light response locally without moving the artist's zero contour.
                    const float Relief=FMath::Clamp((Center-Split)/.055f,0.f,1.f);
                    const float Radius=1+Smoothness;
                    const float Dx=(P-Center-.007f)/(.016f*Radius),Dy=(V-NoseHeight+.010f)/(.012f*Radius);
                    const float Weight=FMath::Max(0.f,1-Dx*Dx-Dy*Dy);
                    Signed+=Detail.Nose*.070f*(1-Smoothness)*Weight*Weight*Relief*FMath::SmoothStep(0.f,.022f,Signed);
                }
                Pixels[Y*Size+U]=FMath::Clamp(.5f+Signed,0.f,1.f);
            }
        }
        return Pixels;
    }
    void Bake(UTexture2D* Tex)const{
        auto Values=Raster(Resolution);
        TArray<FFloat16Color> Pixels;
        Pixels.Reserve(Values.Num());
        for(float V:Values)Pixels.Emplace(FLinearColor(V,V,V,1.f));
        Tex->Source.Init(Resolution,Resolution,1,1,TSF_RGBA16F,reinterpret_cast<const uint8*>(Pixels.GetData()));
        Tex->SRGB=false;Tex->CompressionSettings=TC_HDR;
        Tex->VirtualTextureStreaming=false;
        Tex->GetPackage()->GetMetaData().SetValue(Tex,SmoothTag,*FString::Printf(TEXT("%.9g"),Smoothness));
        Tex->MipGenSettings=TMGS_NoMipmaps;Tex->NeverStream=true;
        Tex->AddressX=Tex->AddressY=TA_Clamp;Tex->Filter=TF_Bilinear;
        Tex->GetPackage()->GetMetaData().SetValue(Tex,Tag,*Serialize());
        Tex->GetPackage()->GetMetaData().SetValue(Tex,DetailTag,*DetailData());
        if(NoseHeight>0)Tex->GetPackage()->GetMetaData().SetValue(Tex,ProfileTag,*FString::Printf(TEXT("%.9g,%.9g"),NoseHeight,Center));
        Tex->PostEditChange();
        Tex->MarkPackageDirty();
    }
};

class SVRLFaceCurve final:public SLeafWidget
{
    static constexpr int N=64;
    TArray<float> Preview;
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
    void SetDetail(int I,float V){
        if(Curve.Detail.Control(I)!=V){Curve.Detail.Control(I)=V;Update();}
    }
    void SetSmoothness(float V){
        V=FMath::Clamp(V,0.f,1.f);
        if(V!=Curve.Smoothness){Curve.Smoothness=V;Update();}
    }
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
        if(Curve.Smoothness>0 || Curve.Detail.Lips>0 || Curve.Detail.Chin>0 || Curve.Detail.Nose!=1){
            Line.Reset();
            for(int I=0;I<=256;++I)Line.Add(Point(G,I/256.f,Curve.Contour(I/256.f)));
            FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Line,ESlateDrawEffect::None,FLinearColor(1,.57f,.13f),true,1.5f);
        }
        for(int I=0;I<Curve.Keys.Num();I++){
            auto K=Curve.Keys[I];
            Box(Point(G,K.X,K.Y)-FVector2f(4,4),{8,8},I==Selected?FLinearColor(1,.5f,.05f):FLinearColor::White,L+3);
        }
        float Side=FMath::Min(112.f,float(G.GetLocalSize().X)*.35f);
        for(int Y=0;Y<N;Y++){
            TArray<FSlateGradientStop> Stops;
            Stops.Reserve(N);
            for(int X=0;X<N;X++){
                float V=Preview[Y*N+X];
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
    TestTrue(TEXT("Source"),Tex->Source.GetSizeX()==512 && Tex->Source.GetSizeY()==512 && Tex->Source.GetFormat()==TSF_RGBA16F && !Tex->SRGB);
    FVRLFaceBoundary Copy;
    Copy.Keys.Empty();
    TestTrue(TEXT("Stored curve"),Copy.Load(Tex) && Copy.Keys==Curve.Keys && Copy.Smoothness==Curve.Smoothness);
    TestTrue(TEXT("Rounded nose"),Curve.Contour(.43f)>Curve.Evaluate(.43f));
    Copy.Smoothness=0;
    TestTrue(TEXT("Manual contour retained"),Copy.Contour(.43f)==Curve.Evaluate(.43f));
    auto* Master=LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLBodySkin.M_VRLBodySkin"));
    if(!TestNotNull(TEXT("Body Skin"),Master))return false;
    auto* MI=NewObject<UMaterialInstanceConstant>(GetTransientPackage(),NAME_None,RF_Transient);
    MI->SetParentEditorOnly(Master);
    FMaterialParameterInfo Param(TEXT("ProjectedSDF"));
    UTexture* Map=nullptr;
    TestTrue(TEXT("SDF input"),MI->GetTextureParameterValue(Param,Map) && Map!=nullptr);
    MI->SetTextureParameterValueEditorOnly(Param,Tex);
    TestTrue(TEXT("Material assignment"),MI->GetTextureParameterValue(Param,Map) && Map==Tex);
    Curve.Detail.Lips=1;
    Curve.Detail.Chin=.75f;
    Curve.Detail.Height=.205f;
    Curve.Smoothness=1;
    Curve.Bake(Tex);
    TestTrue(TEXT("Stored landmarks"),Copy.Load(Tex) && Copy.DetailData()==Curve.DetailData());
    const float H=Curve.Detail.Height,W=Curve.Detail.Width;
    TestTrue(TEXT("Upper lip"),Curve.Contour(H+.58f*W)<Curve.Contour(H));
    TestTrue(TEXT("Lower lip"),Curve.Contour(H-.65f*W)<Curve.Contour(H));
    Curve.Detail=FVRLFaceBoundary::FDetail();
    Curve.Keys={{0,.5f,0},{1,.5f,0}};
    auto Pixels=Curve.Raster(256);
    int Errors=0;
    for(int I=0;I<Pixels.Num();I++)if(!FMath::IsNearlyEqual(Pixels[I],(I%256+.5f)/256.f,.00001f))Errors++;
    TestEqual(TEXT("Straight signed distance"),Errors,0);
    Curve.Keys={{0,.25f,0},{1,.75f,0}};
    auto Tilt=Curve.Raster(64);
    TestTrue(TEXT("Forehead at top"),Tilt[32]<.5f && Tilt[63*64+32]>.5f);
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
