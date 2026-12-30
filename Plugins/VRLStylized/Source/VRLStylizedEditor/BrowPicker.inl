// The canvas uses UE UV0 (V down). Only brow bounds are persisted V up.
struct FRegionUV
{
    static FLinearColor Encode(FBox2D B,bool Eye){
        auto C=B.GetCenter(),H=B.GetSize()*.5;
        return Eye?FLinearColor(C.X,C.Y,H.X,H.Y):FLinearColor(B.Min.X,1-B.Max.Y,B.Max.X,1-B.Min.Y);
    }
    static FBox2D Decode(FLinearColor V,bool Eye){
        FVector2D C(V.R,V.G),H(V.B,V.A);
        return Eye?FBox2D(C-H,C+H):FBox2D(FVector2D(V.R,1-V.A),FVector2D(V.B,1-V.G));
    }
    struct FPiece {
        FVector2D P[3];
        int32 Id;
        bool Contains(FVector2D Q)const{
            auto X=P[1]-P[0],Y=P[2]-P[0],D=Q-P[0];
            double A=X^Y,U=(D^Y)/A,V=(X^D)/A;
            return U>=0 && V>=0 && U+V<=1;
        }
        bool Intersects(const FBox2D& Box)const{
            auto C=Box.GetCenter(),H=Box.GetSize()*.5;
            for(int I=0;I<5;++I){
                auto E=P[(I+1)%3]-P[I%3];
                FVector2D N=I==3?FVector2D(1,0):I==4?FVector2D(0,1):FVector2D(-E.Y,E.X);
                double R=FMath::Abs(N.X)*H.X+FMath::Abs(N.Y)*H.Y;
                double A=(P[0]-C)|N,B=(P[1]-C)|N,D=(P[2]-C)|N;
                if(FMath::Min3(A,B,D)>R || FMath::Max3(A,B,D)<-R)return false;
            }
            return true;
        }
    };
    TArray<FPiece> Faces;
    TMap<int32,FBox2D> Bounds;
    TMap<FVector3f,TMap<FVector2f,int32>> Vertices;
    TMap<FIntPoint,int32> Edges;
    TArray<int32> Parents;
    int32 Next=0;
    bool Limited=false;
    static constexpr int32 Limit=250000;
    void NewMesh(){Vertices.Reset();Edges.Reset();Next=0;}
    int32 Root(int32 I){
        while(Parents[I]!=I){Parents[I]=Parents[Parents[I]];I=Parents[I];}
        return I;
    }
    void Add(const FVector3f* Pos,const FVector2D* UV){
        if(Faces.Num()>=Limit){Limited=true;return;}
        FVector2D Lo=UV[0],Hi=Lo;
        for(int K=0;K<3;K++){
            if(UV[K].ContainsNaN() || Pos[K].ContainsNaN() || UV[K].GetAbsMax()>1.e6){Limited=true;return;}
            Lo=Lo.ComponentMin(UV[K]);Hi=Hi.ComponentMax(UV[K]);
        }
        if(FMath::Abs((UV[1]-UV[0])^(UV[2]-UV[0]))<1.e-14)return;
        int X0=FMath::FloorToInt(Lo.X),Y0=FMath::FloorToInt(Lo.Y),X1=FMath::CeilToInt(Hi.X),Y1=FMath::CeilToInt(Hi.Y);
        if(X1-X0>16 || Y1-Y0>16){Limited=true;return;}
        int32 Id=Parents.Num(),Ids[3];
        Parents.Add(Id);
        for(int K=0;K<3;K++){
            auto& Map=Vertices.FindOrAdd(Pos[K]);
            auto& V=Map.FindOrAdd(FVector2f(UV[K]),0);
            if(!V)V=++Next;
            Ids[K]=V;
        }
        for(int K=0;K<3;K++){
            int A=Ids[K],B=Ids[(K+1)%3];
            FIntPoint Edge(FMath::Min(A,B),FMath::Max(A,B));
            if(auto* Prior=Edges.Find(Edge))Parents[Root(Id)]=Root(*Prior);
            else Edges.Add(Edge,Id);
        }
        for(int X=X0;X<X1;X++)for(int Y=Y0;Y<Y1;Y++){
            FVector2D Tile(X,Y);
            FPiece F={{UV[0]-Tile,UV[1]-Tile,UV[2]-Tile},Id};
            if(Faces.Num()>=Limit){Limited=true;return;}
            if(F.Intersects(FBox2D(FVector2D::ZeroVector,FVector2D(1,1))))Faces.Add(F);
        }
    }
    void Finish(){
        for(auto& F:Faces){
            F.Id=Root(F.Id);
            auto& B=Bounds.FindOrAdd(F.Id,FBox2D(ForceInit));
            for(auto Q:F.P)B+=Q.ComponentMax(FVector2D::ZeroVector).ComponentMin(FVector2D(1,1));
        }
        Vertices.Empty();Edges.Empty();Parents.Empty();
    }
    int32 Hit(FVector2D Q)const{
        int32 Found=-1;
        for(auto& F:Faces)if(F.Contains(Q)){
            if(Found>=0 && Found!=F.Id)return -2;
            Found=F.Id;
        }
        return Found;
    }
};
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLRegionTest,"VRL.Editor.UVRegionPicker",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLRegionTest::RunTest(const FString&){
    FBox2D B(FVector2D(.125,.25),FVector2D(.625,.5));
    for(bool Eye:{false,true}){
        auto V=FRegionUV::Encode(B,Eye);
        TestTrue(TEXT("Shader coordinates"),V==(Eye?FLinearColor(.375,.375,.25,.125):FLinearColor(.125,.5,.625,.75)));
        auto R=FRegionUV::Decode(V,Eye);
        TestTrue(TEXT("Round trip"),R.Min==B.Min && R.Max==B.Max);
    }
    FRegionUV D;
    auto Tri=[&](FVector2D A,FVector2D C,FVector2D E){
        FVector2D UV[]={A,C,E};
        FVector3f Pos[3];
        for(int I=0;I<3;I++)Pos[I]=FVector3f(UV[I].X,UV[I].Y,0);
        D.Add(Pos,UV);
    };
    Tri({0,0},{.5,0},{0,.5});
    Tri({.5,.5},{0,.5},{.5,0});
    Tri({.5,.5},{1,.5},{1,1});
    Tri({1.1,.1},{1.2,.1},{1.1,.2});
    D.NewMesh();
    Tri({0,0},{.5,0},{0,.5});
    D.Finish();
    TestEqual(TEXT("Join shared edges only"),D.Bounds.Num(),4);
    TestEqual(TEXT("Overlapping meshes"),D.Hit({.05,.05}),-2);
    TestTrue(TEXT("Repeated UV"),D.Faces[3].Contains({.12,.12}));
    TestEqual(TEXT("Outside"),D.Hit({.6,.9}),-1);
    TestTrue(TEXT("Triangle bounds reject empty corner"),!D.Faces[0].Intersects(FBox2D({.4,.4},{.45,.45})));
    TestTrue(TEXT("Shared edge bounds"),D.Bounds.FindChecked(D.Hit({.4,.4})).Min==FVector2D::ZeroVector);
    return true;
}
#endif
class SVRLRegionPicker final : public SLeafWidget
{
    TWeakObjectPtr<UMaterialInstanceConstant> Material;
    FSlateBrush Brush;
    FRegionUV Geo;
    TWeakObjectPtr<AActor> ActorRoot;
    TWeakObjectPtr<UPrimitiveComponent> Filter;
    TWeakObjectPtr<UTexture> PreviewMap;
    bool Eye=false;
    mutable FBox2D Last=FBox2D(ForceInit);
    mutable FString Stats;
    FName Key(int32 I,int32 R)const{
        return Eye?FName(*FString::Printf(TEXT("Socket%c%c"),R?'B':'A',TEXT("UVWH")[I]))
                  :FName(*FString::Printf(TEXT("Brow%d%d"),R,I));
    }
    FVector2D Pan=FVector2D::ZeroVector,Start=Pan,End=Pan;
    double Zoom=1,Aspect=1;
    int32 Region=0;
    bool Island=false,Wire=true,Texture=true,Drawing=false;
    static FVector2D ClampUV(FVector2D P){return P.ComponentMax(FVector2D::ZeroVector).ComponentMin(FVector2D(1,1));}
    FVector2D Size(const FGeometry& G) const {
        FVector2D S=G.GetLocalSize();
        return FVector2D(Aspect,1)*FMath::Min(S.X/Aspect,S.Y)*Zoom;
    }
    FVector2D Origin(const FGeometry& G) const {return (FVector2D(G.GetLocalSize())-Size(G))*.5+Pan;}
    FVector2D At(const FGeometry& G,const FPointerEvent& E) const {
        return (G.AbsoluteToLocal(E.GetScreenSpacePosition())-Origin(G))/Size(G);
    }
    void Apply(FVector2D A,FVector2D B){
        if(!Material.IsValid())return;
        FScopedTransaction Tx(T(TEXT("Edit UV region")));
        Material->Modify();
        FLinearColor V=FRegionUV::Encode(FBox2D(A.ComponentMin(B),A.ComponentMax(B)),Eye);
        for(int I=0;I<4;I++)Material->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(Key(I,Region)),V.Component(I));
        Material->PostEditChange();
        GEditor->RedrawLevelEditingViewports();
        Notice.Empty();
    }
    void Pick(FVector2D P){
        int Id=Geo.Hit(P);
        if(Id<0){Notice=Id==-1?TEXT("No island here. Try Box mode."):TEXT("Overlapping islands. Try filtering by mesh or use Box.");return;}
        auto& B=Geo.Bounds.FindChecked(Id);
        Apply(B.Min,B.Max);
    }
    FBox2D ReadBox(int R) const {
        FLinearColor V(0,0,0,0);
        if(Material.IsValid())for(int I=0;I<4;I++)Material->GetScalarParameterValue(FMaterialParameterInfo(Key(I,R)),V.Component(I));
        return FRegionUV::Decode(V,Eye);
    }
    TArray<UPrimitiveComponent*> Sources()const{
        TArray<UPrimitiveComponent*> Result;
        if(!ActorRoot.IsValid() || !Material.IsValid())return Result;
        TArray<AActor*> Actors;
        ActorRoot->GetAttachedActors(Actors,true,true);
        Actors.Insert(ActorRoot.Get(),0);
        for(auto* Actor:Actors)if(IsValid(Actor)){
            TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
            for(auto* Part:Parts)if(IsValid(Part) && (Part->IsA<USkinnedMeshComponent>() || Part->IsA<UStaticMeshComponent>())){
                for(int I=0;I<Part->GetNumMaterials();I++)if(Part->GetMaterial(I)==Material.Get()){Result.Add(Part);break;}
            }
        }
        return Result;
    }
public:
    FString Notice;
    SLATE_BEGIN_ARGS(SVRLRegionPicker){} SLATE_END_ARGS()
    void Construct(const FArguments&){SetClipping(EWidgetClipping::ClipToBounds);}
    void Init(UMaterialInstanceConstant* MI,AActor* Root,bool Sockets){
        Material=MI;ActorRoot=Root;Eye=Sockets;Refresh();
    }
    FString Label(UPrimitiveComponent* Part)const{
        return Part && Part->GetOwner()?Part->GetOwner()->GetActorLabel()+TEXT(" / ")+Part->GetName():TEXT("All matching meshes");
    }
    FText FilterLabel()const{return T(Label(Filter.Get()));}
    TSharedRef<SWidget> Menu(){
        FMenuBuilder Builder(true,nullptr);
        auto Items=Sources();
        Items.Insert(nullptr,0);
        for(auto* Item:Items){
            TWeakObjectPtr<UPrimitiveComponent> Weak(Item);
            Builder.AddMenuEntry(T(Label(Item)),T(TEXT("Preview only. Shared UVs still affect all matching pixels.")),FSlateIcon(),
                FUIAction(FExecuteAction::CreateSP(this,&SVRLRegionPicker::Choose,Weak)));
        }
        return Builder.MakeWidget();
    }
    void Choose(TWeakObjectPtr<UPrimitiveComponent> Part){Filter=Part;Refresh();}
    FText Coverage()const{
        if(!Material.IsValid())return T(TEXT("Material unavailable. Reopen the picker."));
        auto B=ReadBox(Region);
        if(!Last.bIsValid || Last.Min!=B.Min || Last.Max!=B.Max){
            Last=B;
            TSet<int32> Hits;
            int Count=0;
            if(B.GetArea()>0)for(auto& F:Geo.Faces)if(F.Intersects(B)){Hits.Add(F.Id);Count++;}
            Stats=FString::Printf(TEXT("%d islands / %d triangles in bounds   |   %.4f, %.4f - %.4f, %.4f"),Hits.Num(),Count,B.Min.X,Eye?B.Min.Y:1-B.Max.Y,B.Max.X,Eye?B.Max.Y:1-B.Min.Y);
            if(Hits.Num()>1)Stats+=TEXT("   Multiple islands. Check for spill.");
        }
        FString Hint=Notice;
        if(Geo.Faces.IsEmpty())Hint+=TEXT(" No usable UV0. Box mode still works.");
        if(!PreviewMap.IsValid())Hint+=TEXT(" No base texture.");
        if(Geo.Limited)Hint+=TEXT(" Incomplete preview. Check topology or tiling.");
        if(Filter.IsValid())Hint+=TEXT(" Mesh filter affects preview only.");
        if(Hint.IsEmpty())Hint=Eye?TEXT("Socket corners are clipped in the shader. Shared UVs affect all matching pixels."):TEXT("Islands use rectangular bounds. Shared UVs affect all matching pixels.");
        return T(Stats+TEXT("\n")+Hint);
    }
    void Refresh(){
        Geo=FRegionUV();Notice.Empty();Last=FBox2D(ForceInit);
        PreviewMap.Reset();Brush.SetResourceObject(nullptr);Aspect=1;
        if(!Material.IsValid())return;
        UTexture* Map=nullptr;
        if(Material->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Albedo")),Map) && Map){
            PreviewMap=Map;Brush.SetResourceObject(Map);Brush.DrawAs=ESlateBrushDrawType::Image;
            Aspect=FMath::Max(1.,double(Map->GetSurfaceWidth()))/FMath::Max(1.,double(Map->GetSurfaceHeight()));
        }
        auto Items=Sources();
        if(!Items.Contains(Filter.Get()))Filter.Reset();
        if(Filter.IsValid()){Items.Reset();Items.Add(Filter.Get());}
        Gather(Geo,Items,Material.Get());
    }
    static void Gather(FRegionUV& DataUV,const TArray<UPrimitiveComponent*>& Items,UMaterialInterface* Wanted){
        for(auto* Mesh:Items){
            DataUV.NewMesh();
            int Before=DataUV.Faces.Num();
            auto Add=[&DataUV](const auto& VB,auto Index,uint32 First,uint32 Count){
                auto& UVs=VB.StaticMeshVertexBuffer;
                auto& Positions=VB.PositionVertexBuffer;
                if(!UVs.GetNumTexCoords() || !Positions.GetVertexData() || !UVs.GetTexCoordData()){DataUV.Limited=true;return;}
                for(uint32 N=0;N<Count;N++){
                    if(DataUV.Faces.Num()>=FRegionUV::Limit){DataUV.Limited=true;return;}
                    FVector3f Pos[3];FVector2D UV[3];
                    for(int K=0;K<3;K++){
                        uint32 Id=Index(First+N*3+K);
                        if(Id>=Positions.GetNumVertices() || Id>=UVs.GetNumVertices()){DataUV.Limited=true;return;}
                        Pos[K]=Positions.VertexPosition(Id);
                        UV[K]=FVector2D(UVs.GetVertexUV(Id,0));
                    }
                    DataUV.Add(Pos,UV);
                }
            };
            if(auto* Sk=Cast<USkinnedMeshComponent>(Mesh)){
                auto* Data=Sk->GetSkinnedAsset()?Sk->GetSkeletalMeshRenderData():nullptr;
                if(Data && Data->LODRenderData.Num()){
                    auto& L=Data->LODRenderData[0];
                    auto* IB=L.MultiSizeIndexContainer.GetIndexBuffer();
                    if(IB)for(auto& S:L.RenderSections)if(Mesh->GetMaterial(S.MaterialIndex)==Wanted)
                        Add(L.StaticVertexBuffers,[IB](uint32 I){return IB->Get(I);},S.BaseIndex,S.NumTriangles);
                }
            }else if(auto* SM=Cast<UStaticMeshComponent>(Mesh);SM && SM->GetStaticMesh()){
                auto* Data=SM->GetStaticMesh()->GetRenderData();
                if(Data && Data->LODResources.Num()){
                    auto& L=Data->LODResources[0];
                    for(auto& S:L.Sections)if(Mesh->GetMaterial(S.MaterialIndex)==Wanted)
                        Add(L.VertexBuffers,[&L](uint32 I){return L.IndexBuffer.GetIndex(I);},S.FirstIndex,S.NumTriangles);
                }
            }
            if(Before==DataUV.Faces.Num())DataUV.Limited=true;
        }
        DataUV.Finish();
    }
    bool Active(int I) const {return I==Region || I==2+int(Island) || (I==4&&Texture) || (I==5&&Wire);}
    void Tool(int I){
        Notice.Empty();
        if(I<2)Region=I;
        else if(I<4)Island=I==3;
        else if(I==4)Texture=!Texture;
        else if(I==5)Wire=!Wire;
        else if(I==6){Zoom=1;Pan=FVector2D::ZeroVector;}
        else if(I==7){
            auto B=ReadBox(Region);
            if(B.GetArea()>0){
                Zoom=FMath::Clamp(.8/B.GetSize().GetMax(),1.,512.);
                Pan=(FVector2D(.5,.5)-B.GetCenter())*Size(GetCachedGeometry());
            }
        }else Apply(FVector2D(0,Eye?0:1),FVector2D(0,Eye?0:1));
    }
    virtual FVector2D ComputeDesiredSize(float) const override {return FVector2D(512,512);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override {
        auto O=Origin(G),S=Size(G);
        if(Texture && PreviewMap.IsValid() && Brush.GetResourceObject())
            FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(FVector2f(S),FSlateLayoutTransform(FVector2f(O))),&Brush);
        auto Line=[&](TArray<FVector2f> P,FLinearColor Color,float W){
            FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),P,ESlateDrawEffect::None,Color,true,W);
        };
        if(Wire)for(auto& Face:Geo.Faces){
            FVector2f A(O+Face.P[0]*S),B(O+Face.P[1]*S),C(O+Face.P[2]*S);
            Line({A,B,C,A},FLinearColor(0,.75f,1,.45f),1.f);
        }
        for(int I:{1-Region,Region}){
            auto R=ReadBox(I);
            bool Drag=Drawing && I==Region;
            if(!Drag && R.GetArea()<=0)continue;
            FVector2f A(O+(Drag?Start:R.Min)*S),B(O+(Drag?End:R.Max)*S);
            Line({A,FVector2f(A.X,B.Y),B,FVector2f(B.X,A.Y),A},I==Region?FLinearColor::Green:FLinearColor(1,.45f,.15f),2.f);
        }
        return Layer+1;
    }
    virtual bool SupportsKeyboardFocus()const override{return true;}
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&)override{Drawing=false;}
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& E)override{
        if(E.GetKey()!=EKeys::Escape || !HasMouseCapture())return FReply::Unhandled();
        Drawing=false;return FReply::Handled().ReleaseMouseCapture();
    }
    virtual FReply OnMouseWheel(const FGeometry& G,const FPointerEvent& E) override {
        auto Q=At(G,E);
        Zoom=FMath::Clamp(Zoom*FMath::Pow(1.25,double(E.GetWheelDelta())),1.,512.);
        Pan+=G.AbsoluteToLocal(E.GetScreenSpacePosition())-Origin(G)-Q*Size(G);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override {
        if(E.GetEffectingButton()==EKeys::LeftMouseButton){
            Start=End=At(G,E);
            if(Start!=ClampUV(Start))return FReply::Handled();
            if(Island){Pick(Start);return FReply::Handled();}
            Drawing=true;
        }else if(E.GetEffectingButton()!=EKeys::RightMouseButton)return FReply::Unhandled();
        return FReply::Handled().SetUserFocus(SharedThis(this)).CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override {
        if(!HasMouseCapture())return FReply::Unhandled();
        if(Drawing)End=ClampUV(At(G,E));else Pan+=FVector2D(E.GetCursorDelta())/G.GetAccumulatedLayoutTransform().GetScale();
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E) override {
        if(Drawing){End=ClampUV(At(G,E));if(Start.X!=End.X && Start.Y!=End.Y)Apply(Start,End);}
        Drawing=false;
        return FReply::Handled().ReleaseMouseCapture();
    }
};
