// Sample frontmost intersections in the same eye-space units as BodySkin.ush.
// Use paired samples to suppress asymmetric triangulation and avoid baking light direction.
struct FVRLFaceProfile
{
    static constexpr int Rows=41;
    float Surface[Rows][5];
    static constexpr int Samples=201;
    float Profile[Samples][3];
    float Radius,Chin;
    FVRLFaceProfile(float InRadius,float InChin):Radius(InRadius),Chin(InChin){
        for(auto& Row:Profile)for(float& D:Row)D=-100.f;
        for(auto& Row:Surface)for(float& D:Row)D=-100.f;
    }
    void Triangle(FVector3f A,FVector3f B,FVector3f C){
        const FVector3f U=B-A,V=C-A;
        const float Det=U.X*V.Y-U.Y*V.X;
        if(FMath::Abs(Det)<1.e-9f)return;
        if(Chin>=-.2f)return;
        const float Scale=(Samples-1)/Chin;
        int First=FMath::Max(0,FMath::CeilToInt(FMath::Max3(A.Y,B.Y,C.Y)*Scale));
        int Last=FMath::Min(Samples-1,FMath::FloorToInt(FMath::Min3(A.Y,B.Y,C.Y)*Scale));
        for(int I=First;I<=Last;++I)for(int J=0;J<3;++J){
            const float X=(J-1)*Radius*.055f,Y=I/Scale;
            const float S=((X-A.X)*V.Y-(Y-A.Y)*V.X)/Det;
            const float T=(U.X*(Y-A.Y)-U.Y*(X-A.X))/Det;
            if(S>=-.0001f && T>=-.0001f && S+T<=1.0001f)
                Profile[I][J]=FMath::Max(Profile[I][J],A.Z+U.Z*S+V.Z*T);
        }
        for(int I=0;I<Rows;++I){
            float Y=Chin*I/(Rows-1);
            if(Y<FMath::Min3(A.Y,B.Y,C.Y) || Y>FMath::Max3(A.Y,B.Y,C.Y))continue;
            for(int J=0;J<5;++J){
                float X=(J-2)*Radius*.16f;
                float S=((X-A.X)*V.Y-(Y-A.Y)*V.X)/Det;
                float T0=(U.X*(Y-A.Y)-U.Y*(X-A.X))/Det;
                if(S>=-.0001f && T0>=-.0001f && S+T0<=1.0001f)
                    Surface[I][J]=FMath::Max(Surface[I][J],A.Z+U.Z*S+V.Z*T0);
            }
        }
    }
    bool Build(float Width,float Height,float ShiftX,float ShiftY,FVRLFaceBoundary& Out)const{
        if(Width<.5f || Height<.5f || Radius<.2f || Chin>=-.2f)return false;
        // Remove the broad curvature of the cheek using the outer pair as a baseline.
        float Peak=-1,Cheek=0;int Tip=-1,Count=0;
        for(int I=5;I<=23;++I){
            float Relief=0,Bow=0;int Valid=0;
            for(int K=I-1;K<=I+1;++K){
                const auto& D=Surface[K];
                if(D[0]<-10 || D[1]<-10 || D[2]<-10 || D[3]<-10 || D[4]<-10)continue;
                float Inner=(D[1]+D[3])*.5f,Outer=(D[0]+D[4])*.5f;
                Relief+=D[2]-Inner-FMath::Max(0.f,Inner-Outer)/3.f;
                Bow+=Inner-Outer;
                ++Valid;
            }
            if(Valid<2)continue;
            ++Count;
            Cheek+=Bow/Valid;
            if(Relief/Valid>Peak){Peak=Relief/Valid;Tip=I;}
        }
        if(Count<6 || Tip<0)return false;
        const float Protrusion=FMath::Clamp(Peak/Width*.52f,0.f,.024f);
        const float Roundness=FMath::Clamp(Cheek/(Count*Width),0.f,.04f);
        const float Mid=.5f-ShiftX/Width;
        const float Eye=.5f-ShiftY/Height,Jaw=Eye+Chin/Height;
        const float Nose=FMath::Lerp(Eye,Jaw,Tip/float(Rows-1));
        if(Jaw<.015f || Eye>.88f || Eye-Jaw<.10f || Mid<.2f || Mid>.8f)return false;
        const float Base=Mid+.004f+Roundness*.18f;
        Out.NoseHeight=Nose;
        Out.Center=Mid;
        auto& D=Out.Detail;
        D.Tip=Protrusion;
        // Seek the crease between two ridges, below the nose. Reject deep mouth cavities.
        const int TipRow=Tip*(Samples-1)/(Rows-1);
        const int Span=Samples-1-TipRow;
        auto HeightAt=[&](int I){return FMath::Lerp(Eye,Jaw,I/float(Samples-1));};
        auto Depth=[&](int I){
            const auto& P=Profile[I];
            return FMath::Min3(P[0],P[1],P[2])<-10.f?-100.f:(P[0]+P[1]+P[2])/3.f;
        };
        float Best=0;
        int Seam=TipRow+Span/2;
        D.Height=HeightAt(Seam);
        for(int I=TipRow+Span*32/100;I<=TipRow+Span*70/100;++I){
            float Z=Depth(I);
            if(Z<-10)continue;
            for(int R=3;R<=Span/9;++R){
                float Top=Depth(I-R)-Z,Bottom=Depth(I+R)-Z;
                if(Top<=0 || Bottom<=0 || FMath::Max(Top,Bottom)>.07f*Width)continue;
                float Score=FMath::Min(Top,Bottom)/(1+.06f*R);
                if(Score<=Best)continue;
                Best=Score;Seam=I;
                D.Height=HeightAt(I);
                D.Width=FMath::Clamp((Eye-Jaw)*R/((Samples-1)*.63f),.012f,.034f);
                D.Upper=FMath::Clamp(Top*.8f/Width,.004f,.012f);
                D.Lower=FMath::Clamp(Bottom*.8f/Width,.005f,.014f);
            }
        }
        D.Lips=FMath::SmoothStep(.00015f,.002f,Best/Width);
        D.Jaw=FMath::Lerp(Jaw,D.Height,.34f);
        const int Rad=FMath::Max(2,(Samples-1-Seam)/6);
        float ChinScore=0;
        for(int I=Seam+2*Rad;I<Samples-Rad;++I){
            if(FMath::Min3(Depth(I-Rad),Depth(I),Depth(I+Rad))<-10.f)continue;
            float Bend=(Depth(I)-.5f*(Depth(I-Rad)+Depth(I+Rad)))/Width;
            if(Bend>ChinScore){ChinScore=Bend;D.Jaw=HeightAt(I);}
        }
        D.JawDepth=FMath::Clamp(ChinScore*.35f,.002f,.009f);
        D.Chin=FMath::SmoothStep(.001f,.008f,ChinScore);
        UE_LOG(LogTemp,Display,TEXT("Face landmarks %s"),*Out.DetailData());
        Out.Keys={{0,Mid,0},{Jaw,Mid,0},{FMath::Lerp(Jaw,Nose,.48f),Base,0},
            {Nose-(Nose-Jaw)*.24f,Mid,0},{Nose,Mid-Protrusion,0},
            {FMath::Lerp(Nose,Eye,.55f),Mid-Protrusion*.32f,0},
            {Eye+.018f,Mid,0},{FMath::Lerp(Eye,1.f,.44f),Base,0},{1,Mid,0}};
        return true;
    }
};
