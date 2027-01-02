#include "VRLInnerOutline.h"
#include "UObject/Package.h"
#include "VRLLightingController.h"
#include "EngineUtils.h"
#include "UObject/ObjectSaveContext.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/MeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"

AVRLInnerOutline::AVRLInnerOutline()
{
    PrimaryActorTick.bCanEverTick=true;
    bAllowTickBeforeBeginPlay=true;
    Capture=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("OutlineNormals"));
    SetRootComponent(Capture);
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->bMainViewCamera=true;
    Capture->bMainViewFamily=true;
    Capture->bMainViewResolution=true;
    Capture->bRenderInMainRenderer=true;
    Capture->CaptureSource=SCS_SceneColorSceneDepth;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->PostProcessSettings.bOverride_UserFlags=true;
    Capture->PostProcessSettings.UserFlags=0x56524C;
    Capture->PostProcessBlendWeight=1;
    Capture->ShowFlags.SetTranslucency(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetAtmosphere(false);
    FeatureCapture=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("BrowFeatures"));
    FeatureCapture->SetupAttachment(Capture);
    FeatureCapture->bCaptureEveryFrame=false;
    FeatureCapture->bCaptureOnMovement=false;
    FeatureCapture->bMainViewCamera=true;
    FeatureCapture->bMainViewFamily=true;
    FeatureCapture->bMainViewResolution=true;
    FeatureCapture->bRenderInMainRenderer=true;
    FeatureCapture->CaptureSource=SCS_SceneColorSceneDepth;
    FeatureCapture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    FeatureCapture->PostProcessSettings.bOverride_UserFlags=true;
    FeatureCapture->PostProcessSettings.UserFlags=0x56524D;
    FeatureCapture->PostProcessBlendWeight=1;
    FeatureCapture->ShowFlags.SetTranslucency(false);
    FeatureCapture->ShowFlags.SetFog(false);
    FeatureCapture->ShowFlags.SetAtmosphere(false);
    GradeCapture=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("CharacterLayers"));
    GradeCapture->SetupAttachment(Capture);
    GradeCapture->bCaptureEveryFrame=false;
    GradeCapture->bCaptureOnMovement=false;
    GradeCapture->bMainViewCamera=true;
    GradeCapture->bMainViewFamily=true;
    GradeCapture->bMainViewResolution=true;
    GradeCapture->bRenderInMainRenderer=true;
    GradeCapture->CaptureSource=SCS_SceneColorSceneDepth;
    GradeCapture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    GradeCapture->PostProcessSettings.bOverride_UserFlags=true;
    GradeCapture->PostProcessSettings.UserFlags=0x56524C;
    GradeCapture->PostProcessBlendWeight=1;
    GradeCapture->ShowFlags.SetTranslucency(false);
    GradeCapture->ShowFlags.SetFog(false);
    GradeCapture->ShowFlags.SetAtmosphere(false);
    GlowCapture=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("ToonEmission"));
    GlowCapture->SetupAttachment(Capture);
    GlowCapture->bCaptureEveryFrame=false;
    GlowCapture->bCaptureOnMovement=false;
    GlowCapture->bMainViewCamera=true;
    GlowCapture->bMainViewFamily=true;
    GlowCapture->bMainViewResolution=true;
    GlowCapture->bRenderInMainRenderer=true;
    GlowCapture->CaptureSource=SCS_SceneColorSceneDepth;
    GlowCapture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    GlowCapture->PostProcessSettings.bOverride_UserFlags=true;
    GlowCapture->PostProcessSettings.UserFlags=0x56524E;
    GlowCapture->PostProcessBlendWeight=1;
    GlowCapture->ShowFlags.SetTranslucency(false);
    GlowCapture->ShowFlags.SetFog(false);
    GlowCapture->ShowFlags.SetAtmosphere(false);
    Composite=CreateDefaultSubobject<UPostProcessComponent>(TEXT("InnerEdges"));
    Composite->SetupAttachment(Capture);
    Composite->bUnbound=true;
    Composite->bEnabled=false;
}

void AVRLInnerOutline::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    NextScan=0;
    if(GetWorld() && !IsTemplate()) Refresh();
#if WITH_EDITOR
    // Editor worlds can skip actor/component ticks when the viewport is idle.
    if(!IsTemplate() && GetWorld() && GetWorld()->WorldType==EWorldType::Editor && !EditorTick.IsValid()){
        EditorTick=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float){
            if(!Capture->IsRegistered() || !Composite->bEnabled || !GetWorld()) return true;
            if(ContactPass || (RimPass && RimDirection==EVRLRimDirection::MainLight))UpdateScreenLight();
            if(FPlatformTime::Seconds()>=NextScan) ScanMeshes();
            if(Buffer) Capture->CaptureSceneDeferred();
            if(GradeBuffer) GradeCapture->CaptureSceneDeferred();
            if(GlowBuffer) GlowCapture->CaptureSceneDeferred();
            if(RevealPass){UpdateFeatureCopies();FeatureCapture->CaptureSceneDeferred();}
            return true;
        }));
    }
#endif
}

void AVRLInnerOutline::UnregisterAllComponents(bool bForReregister)
{
    UpdateFeatureCopies(true);
    FTSTicker::GetCoreTicker().RemoveTicker(EditorTick);
    EditorTick.Reset();
    if(auto* World=GetWorld())
        if(auto* State=World->GetSubsystem<UVRLQualityState>();State && State->Owner.Get()==this){
            State->Owner.Reset();
            State->Tier=EVRLQuality::High;
        }
    Super::UnregisterAllComponents(bForReregister);
}

void AVRLInnerOutline::SetVRLQuality(EVRLQuality NewQuality)
{
    Quality=NewQuality;
    if(GetWorld())Refresh();
}

void AVRLInnerOutline::Refresh()
{
    Capture->bCaptureEveryFrame=false;
    Composite->bEnabled=false;
    if(auto* World=GetWorld())
        if(auto* State=World->GetSubsystem<UVRLQualityState>()){
            State->Owner=this;
            State->Tier=Quality;
        }
    const bool Masked=GradeActive() && bCharacterOnly;
    const bool Filtered=Masked && !CharacterLayers.IsEmpty();
    const bool NeedNormals=bInnerOutline || ContactActive() || RimActive() || RevealActive() || (Masked && !Filtered);
    GradeCapture->bCaptureEveryFrame=false;
    GradeCapture->TextureTarget=nullptr;
    GradeCapture->ClearShowOnlyComponents();
    if(!Filtered) GradeBuffer=nullptr;
    if(!GradeActive()) GradePass=nullptr;
    GlowCapture->bCaptureEveryFrame=false;
    GlowCapture->TextureTarget=nullptr;
    GlowCapture->ClearShowOnlyComponents();
    if(!BloomActive() || !bEmissionOnly) GlowBuffer=nullptr;
    if(!BloomActive()) BloomPasses.Reset();
    if(!ContactActive()) ContactPass=nullptr;
    if(!RimActive()) RimPass=nullptr;
    FeatureCapture->bCaptureEveryFrame=false;
#if WITH_EDITOR
    if(bDebugPaused) return;
#endif
    if(!RevealActive()){
        UpdateFeatureCopies(true);
        FeatureCapture->TextureTarget=nullptr;
        FeatureCapture->ClearShowOnlyComponents();
        FeatureBuffer=nullptr;
        RevealPass=nullptr;
    }
    if(!bInnerOutline && !RimActive() && !RevealActive() && !ContactActive() && !BloomActive() && !GradeActive()){
        Composite->Settings.WeightedBlendables.Array.Reset();
        Capture->TextureTarget=nullptr;
        Capture->ClearShowOnlyComponents();
        Passes.Reset();
        Buffer=nullptr;
        return;
    }
    if(!NeedNormals) Buffer=nullptr;
    if(NeedNormals && !Buffer){
        Buffer=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
        Buffer->RenderTargetFormat=RTF_RGBA16f;
        Buffer->Filter=TF_Nearest;
        Buffer->ClearColor=FLinearColor::Transparent;
        Buffer->InitAutoFormat(32,32);
        Buffer->UpdateResourceImmediate(true);
    }
    Capture->TextureTarget=Buffer;
    if(bInnerOutline && Passes.Num()!=3){
        Passes.Reset();
        Sources.Reset();
        for(const TCHAR* Path:{TEXT("/VRLStylized/Core/M_VRLNormalX"),TEXT("/VRLStylized/Core/M_VRLNormalY"),TEXT("/VRLStylized/Core/M_VRLInnerEdges")}){
            auto* Base=LoadObject<UMaterialInterface>(nullptr,Path);
            if(!Base){UE_LOG(LogTemp,Error,TEXT("Missing %s. Run build_inner_outline.py."),Path);return;}
            Sources.Add(Base);
            Passes.Add(UMaterialInstanceDynamic::Create(Base,this));
        }
    }
    Composite->Settings.WeightedBlendables.Array.Reset();
    if(RevealActive()){
        if(!RevealSource) RevealSource=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLBrowReveal"));
        if(!RevealSource){UE_LOG(LogTemp,Error,TEXT("Run build_inner_outline.py to install Hair Transparency."));}
        else{
            if(!FeatureBuffer){
                FeatureBuffer=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
                FeatureBuffer->RenderTargetFormat=RTF_RGBA16f;
                FeatureBuffer->Filter=TF_Nearest;
                FeatureBuffer->ClearColor=FLinearColor::Transparent;
                FeatureBuffer->InitAutoFormat(32,32);
                FeatureBuffer->UpdateResourceImmediate(true);
            }
            FeatureCapture->TextureTarget=FeatureBuffer;
            FeatureCapture->bCaptureEveryFrame=true;
            if(!RevealPass) RevealPass=UMaterialInstanceDynamic::Create(RevealSource,this);
            RevealPass->SetTextureParameterValue(TEXT("OutlineBuffer"),Buffer);
            RevealPass->SetTextureParameterValue(TEXT("FeatureBuffer"),FeatureBuffer);
            Composite->Settings.WeightedBlendables.Array.Emplace(1.f,RevealPass.Get());
        }
    }
    if(ContactActive()){
        if(!ContactSource) ContactSource=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLContactShadow"));
        if(!ContactSource){UE_LOG(LogTemp,Error,TEXT("Run build_inner_outline.py to generate M_VRLContactShadow."));}
        else {
            if(!ContactPass) ContactPass=UMaterialInstanceDynamic::Create(ContactSource,this);
            ContactPass->SetTextureParameterValue(TEXT("OutlineBuffer"),Buffer);
            ContactPass->SetVectorParameterValue(TEXT("ContactSettings"),FLinearColor(100*ContactLength,100*ContactThickness,100*ContactBias,ContactSoftness));
            ContactPass->SetVectorParameterValue(TEXT("ContactTint"),FLinearColor(ContactTint.R,ContactTint.G,ContactTint.B,ContactStrength));
            UpdateScreenLight();
            Composite->Settings.WeightedBlendables.Array.Emplace(1.f,ContactPass.Get());
        }
    }
    if(RimActive()){
        if(!RimSource) RimSource=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLScreenRim"));
        if(!RimSource){UE_LOG(LogTemp,Error,TEXT("Run build_inner_outline.py to generate M_VRLScreenRim."));}
        else{
            if(!RimPass) RimPass=UMaterialInstanceDynamic::Create(RimSource,this);
            const float Angle=FMath::DegreesToRadians(RimAngle);
            RimPass->SetTextureParameterValue(TEXT("OutlineBuffer"),Buffer);
            RimPass->SetVectorParameterValue(TEXT("RimSettings"),FLinearColor(ScreenRimWidth,ScreenRimIntensity,ScreenRimSoftness,RimDepthThreshold));
            RimPass->SetVectorParameterValue(TEXT("RimDirection"),FLinearColor(FMath::Cos(Angle),FMath::Sin(Angle),int32(RimDirection),bSilhouetteOnly?1.f:0.f));
            RimPass->SetVectorParameterValue(TEXT("RimColor"),ScreenRimColor);
            UpdateScreenLight();
            Composite->Settings.WeightedBlendables.Array.Emplace(1.f,RimPass.Get());
        }
    }
    const bool Smooth=bSmoothNormalOutline && NormalSmoothing>0 && NormalSensitivity>0 && DebugView!=EVRLEdgeView::DepthEdges;
    for(int32 i=0;bInnerOutline && i<3;i++){
        auto* P=Passes[i].Get();
        P->SetVectorParameterValue(TEXT("FilterSettings"),FLinearColor(Smooth?NormalSmoothing:0,SmoothingRadius,FMath::Cos(FMath::DegreesToRadians(SmoothingAngle)),SmoothingDepth));
        if(i==0) P->SetTextureParameterValue(TEXT("OutlineBuffer"),Buffer);
        if(i==2){
            P->SetVectorParameterValue(TEXT("EdgeSettings"),FLinearColor(DepthSensitivity,NormalSensitivity,InnerWidth,int32(DebugView)));
            P->SetVectorParameterValue(TEXT("InnerInk"),FLinearColor(InnerColor.R,InnerColor.G,InnerColor.B,InnerOpacity));
        }
        Composite->Settings.WeightedBlendables.Array.Emplace(1.f,P);
    }
    if(BloomActive()){
        if(BloomPasses.Num()!=4){
            BloomPasses.Reset();
            BloomSources.Reset();
            for(const TCHAR* Path:{TEXT("/VRLStylized/Core/M_VRLBloomExtract"),TEXT("/VRLStylized/Core/M_VRLBloomX"),TEXT("/VRLStylized/Core/M_VRLBloomY"),TEXT("/VRLStylized/Core/M_VRLBloomAdd")}){
                auto* Base=LoadObject<UMaterialInterface>(nullptr,Path);
                if(!Base){UE_LOG(LogTemp,Error,TEXT("Missing %s. Run build_inner_outline.py."),Path);break;}
                BloomSources.Add(Base);
                BloomPasses.Add(UMaterialInstanceDynamic::Create(Base,this));
            }
        }
        if(BloomPasses.Num()==4){
            if(bEmissionOnly){
                if(!GlowBuffer){
                    GlowBuffer=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
                    GlowBuffer->RenderTargetFormat=RTF_RGBA16f;
                    GlowBuffer->Filter=TF_Nearest;
                    GlowBuffer->ClearColor=FLinearColor::Transparent;
                    GlowBuffer->InitAutoFormat(32,32);
                    GlowBuffer->UpdateResourceImmediate(true);
                }
                GlowCapture->TextureTarget=GlowBuffer;
                GlowCapture->bCaptureEveryFrame=true;
            }
            auto* Extract=BloomPasses[0].Get();
            Extract->ClearParameterValues();
            if(GlowBuffer) Extract->SetTextureParameterValue(TEXT("EmissionBuffer"),GlowBuffer);
            Extract->SetScalarParameterValue(TEXT("EmissionOnly"),bEmissionOnly?1.f:0.f);
            BloomPasses[3]->SetVectorParameterValue(TEXT("GlowTint"),BloomTint);
            for(auto& Pass:BloomPasses){
                Pass->SetVectorParameterValue(TEXT("BloomSettings"),FLinearColor(BloomThreshold,BloomIntensity,BloomRadius,BloomSoftness));
                Composite->Settings.WeightedBlendables.Array.Emplace(1.f,Pass.Get());
            }
        }
    }
    if(GradeActive()){
        if(!GradeSource) GradeSource=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLStylizedGrade"));
        if(!GradeSource){UE_LOG(LogTemp,Error,TEXT("Run build_inner_outline.py to install Stylized Color Grading."));}
        else{
            if(Filtered){
                if(!GradeBuffer){
                    GradeBuffer=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
                    GradeBuffer->RenderTargetFormat=RTF_RGBA16f;
                    GradeBuffer->Filter=TF_Nearest;
                    GradeBuffer->ClearColor=FLinearColor::Transparent;
                    GradeBuffer->InitAutoFormat(32,32);
                    GradeBuffer->UpdateResourceImmediate(true);
                }
                GradeCapture->TextureTarget=GradeBuffer;
                GradeCapture->bCaptureEveryFrame=true;
            }
            if(!GradePass) GradePass=UMaterialInstanceDynamic::Create(GradeSource,this);
            GradePass->ClearParameterValues();
            if(Masked) GradePass->SetTextureParameterValue(TEXT("OutlineBuffer"),Filtered?GradeBuffer.Get():Buffer.Get());
            GradePass->SetVectorParameterValue(TEXT("GradeTone"),FLinearColor(GradeExposure,GradeContrast,GradeSaturation,GradeStrength));
            GradePass->SetVectorParameterValue(TEXT("GradeBalance"),FLinearColor(GradeTemperature,GradeTint,GradeBalance,Masked?1.f:0.f));
            GradePass->SetVectorParameterValue(TEXT("GradeShadows"),GradeShadow);
            GradePass->SetVectorParameterValue(TEXT("GradeMidtones"),GradeMidtone);
            GradePass->SetVectorParameterValue(TEXT("GradeHighlights"),GradeHighlight);
            Composite->Settings.WeightedBlendables.Array.Emplace(1.f,GradePass.Get());
        }
    }
    Capture->bCaptureEveryFrame=NeedNormals;
    Composite->bEnabled=true;
    ScanMeshes();
    if(Buffer) Capture->CaptureSceneDeferred();
    if(GradeBuffer) GradeCapture->CaptureSceneDeferred();
    if(GlowBuffer) GlowCapture->CaptureSceneDeferred();
    if(RevealPass) FeatureCapture->CaptureSceneDeferred();
}

void AVRLInnerOutline::Tick(float Delta)
{
    Super::Tick(Delta);
#if WITH_EDITOR
    if(bDebugPaused) return;
#endif
    if(EditorTick.IsValid() || (!bInnerOutline && !RimActive() && !RevealActive() && !ContactActive() && !BloomActive() && !GradeActive()) || !GetWorld())return;
    if(ContactPass || (RimPass && RimDirection==EVRLRimDirection::MainLight)) UpdateScreenLight();
    if(RevealPass)UpdateFeatureCopies();
    const double Now=FPlatformTime::Seconds();
    if(Now<NextScan)return;
    ScanMeshes();
}

void AVRLInnerOutline::UpdateScreenLight()
{
    FVector Direction=FVector::ZeroVector;
    float Best=0;
    for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It){
        auto* Light=It->GetLightComponent();
        if(!Light || !Light->IsVisible() || !Light->IsRegistered() || Light->Intensity<=Best) continue;
        Best=Light->Intensity;
        Direction=-Light->GetForwardVector();
    }
    if(auto* Key=UVRLLightingController::FindKey(GetWorld());Key && Key->FindComponentByClass<UVRLLightingController>())
        Direction=Key->GetLightComponent()->Intensity>0 ? -Key->GetActorForwardVector():FVector::ZeroVector;
    if(ContactPass) ContactPass->SetVectorParameterValue(TEXT("ContactLight"),FLinearColor(Direction.X,Direction.Y,Direction.Z,bProtectFace?1.f:0.f));
    if(RimPass) RimPass->SetVectorParameterValue(TEXT("RimLightWS"),FLinearColor(Direction.X,Direction.Y,Direction.Z,1));
}

void AVRLInnerOutline::PreSave(FObjectPreSaveContext ObjectSaveContext)
{
    // ShowOnlyComponents is serialized even though its entries are weak.
    // Never bake streamed actors into the persistent screen effects package.
    ResetMeshLists();
    NextScan=0; // Rebuild on the next editor or game tick.
    Super::PreSave(ObjectSaveContext);
}

void AVRLInnerOutline::ResetMeshLists()
{
    Capture->ClearShowOnlyComponents();
    FeatureCapture->ClearShowOnlyComponents();
    GlowCapture->ClearShowOnlyComponents();
    GradeCapture->ClearShowOnlyComponents();
}

// Keep main-view translucency untouched. Only the private depth capture sees these masks.
void AVRLInnerOutline::HideFeatureCopies(USceneCaptureComponent2D* Preview) const
{
    if(!Preview)return;
    for(const auto& Pair:FeatureCopies)
        if(IsValid(Pair.Value.Get())) Preview->HideComponent(Pair.Value.Get());
}

void AVRLInnerOutline::UpdateFeatureCopies(bool Clear){
    for(auto It=FeatureCopies.CreateIterator();It;++It){
        auto* S=It.Key().Get();
        auto* C=It.Value().Get();
        if(Clear || !IsValid(S) || !S->IsRegistered() || !IsValid(C)){
            if(IsValid(C))C->DestroyComponent();
            It.RemoveCurrent();
            continue;
        }
        C->SetWorldTransform(S->GetComponentTransform());
        C->SetVisibility(S->IsVisible() && !(GetWorld()->IsGameWorld() && (S->bHiddenInGame || (S->GetOwner() && S->GetOwner()->IsHidden()))));
    }
}

UMeshComponent* AVRLInnerOutline::FeatureCopy(UMeshComponent* Source){
    if(!FeatureMaterial)FeatureMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLFeatureCapture"));
    if(!FeatureMaterial)return nullptr;
    auto& Ptr=FeatureCopies.FindOrAdd(Source);
    UMeshComponent* Copy=Ptr.Get();
    auto* Skin=Cast<USkeletalMeshComponent>(Source);
    auto* Static=Cast<UStaticMeshComponent>(Source);
    if(!Skin && (!Static || Cast<UInstancedStaticMeshComponent>(Source)))return nullptr;
    if(!Copy){
        if(Skin){
            auto* Sk=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
            Sk->bDisableClothSimulation=true;
            Copy=Sk;
        }else Copy=NewObject<UStaticMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        Ptr=Copy;
        Copy->SetGenerateOverlapEvents(false);
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->SetCanEverAffectNavigation(false);
        Copy->SetCastShadow(false);
        Copy->SetVisibleInSceneCaptureOnly(true);
    }
    if(Skin){
        auto* Sk=CastChecked<USkeletalMeshComponent>(Copy);
        if(Sk->GetSkeletalMeshAsset()!=Skin->GetSkeletalMeshAsset())Sk->SetSkeletalMesh(Skin->GetSkeletalMeshAsset());
        auto* Leader=Skin->LeaderPoseComponent.IsValid()?Skin->LeaderPoseComponent.Get():Skin;
        if(Sk->LeaderPoseComponent.Get()!=Leader)Sk->SetLeaderPoseComponent(Leader);
    }else CastChecked<UStaticMeshComponent>(Copy)->SetStaticMesh(Static->GetStaticMesh());
    if(!HiddenFeature)HiddenFeature=UMaterialInstanceDynamic::Create(FeatureMaterial,this);
    for(int32 I=0;I<Copy->GetNumMaterials();++I){
        auto* Mat=Source->GetMaterial(I);
        auto Scalar=[Mat](FName K,float F=0.f){
            float V;
            return Mat && Mat->GetScalarParameterValue(FMaterialParameterInfo(K),V)?V:F;
        };
        const float LayerRole=Scalar(TEXT("BrowRole"));
        UTexture *Albedo=nullptr,*Mask=nullptr;
        const float Mode=Scalar(TEXT("BrowSource"));
        if(LayerRole<1.5f || !Mat->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Albedo")),Albedo) || !Albedo ||
           (Mode>.5f && Mode<1.5f && (Scalar(TEXT("FeatureMaskSet"))<.5f ||
             !Mat->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FeatureMask")),Mask) || !Mask))){
            Copy->SetMaterial(I,HiddenFeature);
            continue;
        }
        auto* D=Cast<UMaterialInstanceDynamic>(Copy->GetMaterial(I));
        if(!D || D==HiddenFeature || D->GetMaterial()!=FeatureMaterial->GetMaterial()){
            D=UMaterialInstanceDynamic::Create(FeatureMaterial,Copy);
            Copy->SetMaterial(I,D);
        }
        D->SetTextureParameterValue(TEXT("Albedo"),Albedo);
        if(Mask)D->SetTextureParameterValue(TEXT("FeatureMask"),Mask);
        FLinearColor Tint=FLinearColor::White,Base=FLinearColor::White;
        Mat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BrowTint")),Tint);
        Mat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseTint")),Base);
        Tint.A=1;
        D->SetVectorParameterValue(TEXT("ColorGain"),Tint*Base);
        D->SetVectorParameterValue(TEXT("Settings"),FLinearColor(LayerRole<2.5f?1.f:Scalar(TEXT("BrowOpacity")),Scalar(TEXT("BrowDistance"),.12f),Scalar(TEXT("BrowFade"),.5f),Mode+((LayerRole==4 || LayerRole==5)?4.f:0.f)));
        if(Mode<.5f){
            D->SetVectorParameterValue(TEXT("BoundsA"),FLinearColor(Scalar(TEXT("Brow00")),Scalar(TEXT("Brow01")),Scalar(TEXT("Brow02")),Scalar(TEXT("Brow03"))));
            D->SetVectorParameterValue(TEXT("BoundsB"),FLinearColor(Scalar(TEXT("Brow10")),Scalar(TEXT("Brow11")),Scalar(TEXT("Brow12")),Scalar(TEXT("Brow13"))));
        }
    }
    if(!Copy->IsRegistered())Copy->RegisterComponentWithWorld(GetWorld());
    return Copy;
}

void AVRLInnerOutline::ScanMeshes()
{
    NextScan=FPlatformTime::Seconds()+1;
    ResetMeshLists();
    if(!Buffer && !GlowBuffer && !GradeBuffer) return;
    TSet<UMeshComponent*> Active;
    for(TActorIterator<AActor> It(GetWorld());It;++It){
        TInlineComponentArray<UMeshComponent*> Meshes(*It);
        for(auto* Mesh:Meshes){
            if(!Mesh->IsRegistered())continue;
            bool Toon=false,Feature=false,Emits=false,NeedsCopy=false;
            for(int32 Slot=0;Slot<Mesh->GetNumMaterials();++Slot){
                auto* MI=Mesh->GetMaterial(Slot);
                auto* M=MI?MI->GetMaterial():nullptr;
                if(M && (M->GetFName()==TEXT("M_VRLToon_Auto") || M->GetFName()==TEXT("M_VRLToon") || M->GetFName()==TEXT("M_VRLBodySkin"))){
                    Toon=true;
                    float Glow=0;
                    if(GlowBuffer && MI->GetScalarParameterValue(FMaterialParameterInfo(TEXT("GlowEnabled")),Glow) && Glow>.5f) Emits=true;
                    float FeatureRole=0;
                    if(RevealPass && MI->GetScalarParameterValue(FMaterialParameterInfo(TEXT("BrowRole")),FeatureRole) && FeatureRole>1.5f){
                        Feature=true;
                        NeedsCopy|=FeatureRole>2.5f || MI->GetBlendMode()==BLEND_Translucent;
                    }
                }
            }
            if(GradeBuffer && Toon){
                for(const AActor* LayerActor=Mesh->GetOwner();LayerActor;LayerActor=LayerActor->GetAttachParentActor()){
                    if(CharacterLayers.ContainsByPredicate([LayerActor](FName Name){
                        return !Name.IsNone() && (LayerActor->Layers.Contains(Name) || LayerActor->ActorHasTag(Name));
                    })){
                        GradeCapture->ShowOnlyComponent(Mesh);
                        break;
                    }
                }
            }
            if(Emits) GlowCapture->ShowOnlyComponent(Mesh);
            if(Buffer && Toon) Capture->ShowOnlyComponent(Mesh);
            if(Feature){
                auto* Proxy=NeedsCopy?FeatureCopy(Mesh):nullptr;
                if(Proxy)Active.Add(Mesh);
                FeatureCapture->ShowOnlyComponent(Proxy?Proxy:Mesh);
            }
        }
    }
    for(auto It=FeatureCopies.CreateIterator();It;++It){
        if(!Active.Contains(It.Key().Get())){
            if(IsValid(It.Value().Get()))It.Value()->DestroyComponent();
            It.RemoveCurrent();
        }
    }
    UpdateFeatureCopies();
}

void AVRLInnerOutline::ApplyGradePreset(int32 Index)
{
    struct FLook { float EV, Contrast, Saturation, Temperature, Tint, Balance; uint32 Shadows, Mids, Highlights; };
    static constexpr FLook Looks[]={
        {0,0,0,0,0,0,0xffffff,0xffffff,0xffffff},
        {.16f,.12f,.24f,.02f,.04f,0,0xdadfff,0xfff7f5,0xfffdf4},
        {.32f,-.3f,-.18f,.05f,.08f,.1f,0xede3ff,0xffeff3,0xfffaf5},
        {.25f,.08f,.15f,.5f,.15f,.15f,0xa08add,0xffbe99,0xffda99},
        {-.85f,-.06f,-.1f,-.55f,.12f,0,0x697acc,0x9cafff,0xc3e7ff},
        {.12f,.22f,-.16f,.03f,0,.08f,0x80bdcc,0xffeee0,0xffd39c}
    };
    if(Index<0 || Index>=int32(UE_ARRAY_COUNT(Looks)))return;
    const auto& Look=Looks[Index];
    auto Linear=[](uint32 RGB){return FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB),255));};
    GradeStrength=1;
    GradeExposure=Look.EV;
    GradeContrast=Look.Contrast;
    GradeSaturation=Look.Saturation;
    GradeTemperature=Look.Temperature;
    GradeTint=Look.Tint;
    GradeBalance=Look.Balance;
    GradeShadow=Linear(Look.Shadows);
    GradeMidtone=Linear(Look.Mids);
    GradeHighlight=Linear(Look.Highlights);
    if(GetWorld()) Refresh();
}
