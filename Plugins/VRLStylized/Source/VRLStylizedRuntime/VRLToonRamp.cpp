#include "VRLToonRamp.h"
#include "Engine/Texture2D.h"

#if WITH_EDITOR
void UVRLToonRamp::Init(const UVRLToonRamp* Source)
{
    if(Source && Source->Stops.Num()>=2) Stops=Source->Stops;
    else Stops={{0,FLinearColor(.36f,.31f,.56f)},{.48f,FLinearColor(.58f,.45f,.63f)},
                {.56f,FLinearColor(1,.88f,.72f),EVRLRampEdge::Smooth},{1,FLinearColor::White}};
    Bake();
}
FLinearColor UVRLToonRamp::Sample(float U) const
{
    if(Stops.IsEmpty())return FLinearColor::White;
    for(int32 I=1;I<Stops.Num();++I){
        const auto& R=Stops[I];
        if(U>=R.Position)continue;
        const auto& L=Stops[I-1];
        if(R.Edge==EVRLRampEdge::Hard || R.Width<=0 || U<=L.Position)return L.RGB;
        float Blend=FMath::Clamp(1-(R.Position-U)/((R.Position-L.Position)*R.Width),0.f,1.f);
        if(R.Edge==EVRLRampEdge::Smooth)Blend=Blend*Blend*(3-2*Blend);
        return FMath::Lerp(L.RGB,R.RGB,Blend);
    }
    return Stops.Last().RGB;
}
int32 UVRLToonRamp::Insert(float U)
{
    int32 I=Stops.IndexOfByPredicate([U](const FVRLRampStop& S){return S.Position>=U;});
    if(I<=0 || U-Stops[I-1].Position<Step || Stops[I].Position-U<Step)return INDEX_NONE;
    Modify();
    Stops.Insert(FVRLRampStop(U,Sample(U),Stops[I].Edge),I);
    Bake();
    return I;
}
void UVRLToonRamp::Bake()
{
    auto* Tex=Cast<UTexture2D>(GetOuter());
    if(!Tex || Stops.Num()<2)return;
    TArray<FColor> Pixels;
    Pixels.Reserve(512);
    for(int32 I=0;I<512;++I)Pixels.Add(Sample(I/511.f).ToFColor(false));
    Tex->Source.Init(512,1,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Pixels.GetData()));
    Tex->SRGB=true;
    Tex->CompressionSettings=TC_EditorIcon;
    Tex->MipGenSettings=TMGS_NoMipmaps;
    Tex->NeverStream=true;
    Tex->AddressX=Tex->AddressY=TA_Clamp;
    Tex->Filter=Stops.ContainsByPredicate([](const FVRLRampStop& S){return S.Edge==EVRLRampEdge::Hard || S.Width<=0;})?TF_Nearest:TF_Bilinear;
    Tex->PostEditChange();
    Tex->MarkPackageDirty();
}
void UVRLToonRamp::PostEditUndo(){Super::PostEditUndo();Bake();}
#endif
