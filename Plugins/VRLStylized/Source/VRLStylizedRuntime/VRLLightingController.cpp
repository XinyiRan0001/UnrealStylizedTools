#include "VRLLightingController.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PrimitiveComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/SpotLightComponent.h"
#include "UObject/UObjectIterator.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace {
FLinearColor LinearRig(float R,float G,float B){
    auto C=[](float V){return V<=.04045f?V/12.92f:FMath::Pow((V+.055f)/1.055f,2.4f);};
    return FLinearColor(C(R),C(G),C(B));
}
UDirectionalLightComponent* Source(AActor* A){
    return A?A->FindComponentByClass<UDirectionalLightComponent>():nullptr;
}
}
UVRLLightingController::UVRLLightingController(){
    PrimaryComponentTick.bCanEverTick=true;
    bTickInEditor=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    FillColor=LinearRig(.78f,.86f,1);
    RimColor=LinearRig(1,.84f,.72f);
}
ADirectionalLight* UVRLLightingController::FindKey(UWorld* World){
    if(!World)return nullptr;
    ADirectionalLight* Best=nullptr;
    bool Sun=false;
    float Power=-1;
    for(TActorIterator<ADirectionalLight> It(World);It;++It){
        auto* C=Source(*It);
        if(!C || !C->IsRegistered() || !C->IsVisible() || It->IsHidden())continue;
        const bool Primary=C->bAtmosphereSunLight && C->AtmosphereSunLightIndex==0;
        if(!Best || (Primary && !Sun) || (Primary==Sun && C->Intensity>Power)){
            Best=*It; Sun=Primary; Power=C->Intensity;
        }
    }
    return Best;
}
UVRLLightingController* UVRLLightingController::AddToKey(ADirectionalLight* Key){
    if(!Key || !Source(Key)) return nullptr;
    if(auto* Existing=Key->FindComponentByClass<UVRLLightingController>())return Existing;
    Key->Modify();
    auto* Rig=NewObject<UVRLLightingController>(Key,NAME_None,RF_Transactional);
    Key->AddInstanceComponent(Rig);
    Rig->CaptureKey();
    Rig->RegisterComponent();
    return Rig;
}
void UVRLLightingController::ReadKey(){
    if(auto* C=Source(GetOwner())){
        const auto R=C->GetComponentRotation();
        KeyYaw=FRotator::NormalizeAxis(R.Yaw-180.);
        KeyElevation=-R.Pitch;
        KeyColor=FLinearColor::FromSRGBColor(C->LightColor);
        KeyIntensity=C->Intensity;
        KeyShadow=C->ShadowAmount;
    }
}
void UVRLLightingController::CaptureKey(){
    if(auto* C=Source(GetOwner())){
        ReadKey();
        OriginalRotation=C->GetRelativeRotation();
        OriginalColor=C->LightColor;
        OriginalPower=C->Intensity;
        OriginalShadow=C->ShadowAmount;
        bCaptured=true;
    }
}
void UVRLLightingController::RestoreOriginalKey(){
    auto* C=Source(GetOwner());
    if(!C || !bCaptured)return;
    C->Modify();
    C->SetRelativeRotation(OriginalRotation);
    C->LightColor=OriginalColor;
    C->Intensity=OriginalPower;
    C->ShadowAmount=OriginalShadow;
    C->MarkRenderStateDirty();
    Refresh();
}
void UVRLLightingController::WriteKey(bool Rotate,bool Photometry){
    auto* C=Source(GetOwner());
    if(!C)return;
    C->Modify();
    if(Rotate) C->SetWorldRotation(FRotator(-KeyElevation,180.+KeyYaw,C->GetComponentRotation().Roll));
    if(Photometry){
        C->LightColor=KeyColor.ToFColor(true);
        C->Intensity=FMath::Max(0.f,KeyIntensity);
        C->ShadowAmount=KeyShadow;
        C->MarkRenderStateDirty();
    }
}
void UVRLLightingController::ApplyLightingPreset(int32 Index){
    if(Index<0 || Index>3 || !Source(GetOwner()))return;
    Modify();
    bAccents=bFillEnabled=bRimEnabled=true;
    FillYaw=70; RimYaw=-105; FillElevation=12; RimElevation=25;
    RimWidth=.32f; RimSoftness=.5f;
    auto Set=[this](float Pitch,float Yaw,FLinearColor Main,float Intensity,FLinearColor Fill,float Bounce,FLinearColor Rim,float Edge){
        KeyElevation=Pitch; KeyYaw=Yaw; KeyColor=Main; KeyIntensity=Intensity;
        FillColor=Fill; FillIntensity=Bounce; RimColor=Rim; RimIntensity=Edge;
    };
    switch(Index){
        case 1:Set(52,-28,LinearRig(1,.97f,.9f),1.25f,LinearRig(.72f,.85f,1),.32f,FLinearColor::White,.48f);break;
        case 2:Set(15,-62,LinearRig(1,.68f,.42f),1.4f,LinearRig(.66f,.55f,1),.48f,LinearRig(1,.52f,.28f),1.3f);break;
        case 3:Set(32,-45,LinearRig(.52f,.64f,1),.65f,LinearRig(.52f,.42f,.9f),.22f,LinearRig(.35f,.78f,1),1.1f);break;
        default:Set(32,-35,LinearRig(1,.94f,.9f),1,LinearRig(.8f,.86f,1),.28f,LinearRig(1,.82f,.85f),.7f);break;
    }
    WriteKey(true,true);
    Refresh();
}
void UVRLLightingController::Publish(bool Enabled){
    if(!Collection || !GetWorld() || (!Enabled && !bPublished))return;
    auto* Instance=GetWorld()->GetParameterCollectionInstance(Collection);
    if(!Instance)return;
    auto Put=[Instance,Enabled](FName Name,FLinearColor Color){
        Instance->SetVectorParameterValue(Name,Enabled?Color:FLinearColor::Transparent);
    };
    auto Axis=[this](float Offset,float Elevation,float Shape){
        const FVector D=FRotator(Elevation,KeyYaw+Offset,0).Vector();
        return FLinearColor(D.X,D.Y,D.Z,Shape);
    };
    auto Radiance=[](FLinearColor Color,float Power){
        return FLinearColor(Color.R*Power,Color.G*Power,Color.B*Power,Power);
    };
    Put(TEXT("RigDirection"),Axis(0,KeyElevation,1));
    Put(TEXT("RigKey"),Radiance(KeyColor,KeyIntensity));
    Put(TEXT("RigFill"),Radiance(FillColor,bAccents && bFillEnabled?FillIntensity:0));
    Put(TEXT("RigRim"),Radiance(RimColor,bAccents && bRimEnabled?RimIntensity:0));
    Put(TEXT("RigFillAxis"),Axis(FillYaw,FillElevation,RimSoftness));
    Put(TEXT("RigRimAxis"),Axis(RimYaw,RimElevation,RimWidth));
    // Discover components periodically, but sample animated parameters every refresh.
    int32 Count=0;
    if(Enabled){
        const double Now=FPlatformTime::Seconds();
        if(Now>=NextLightScan){
            NextLightScan=Now+.25;
            SceneLights.Reset();
            for(TObjectIterator<ULightComponent> It;It;++It)
                if(It->GetWorld()==GetWorld() && (*It)!=Source(GetOwner()) &&
                    (It->IsA<UPointLightComponent>() || It->IsA<UDirectionalLightComponent>()))
                    SceneLights.Add(*It);
        }
        struct FEntry { float Score; FLinearColor Pos,Dir,Power; };
        TArray<FEntry,TInlineAllocator<8>> Entries;
        for(auto Weak:SceneLights){
            auto* Light=Weak.Get();
            if(!Light || !Light->IsRegistered() || !Light->IsVisible() || !Light->bAffectsWorld ||
                !Light->GetOwner() || Light->GetOwner()->IsHidden() || Light->Intensity<=0)continue;
#if WITH_EDITOR
            if(Light->GetOwner()->IsHiddenEd())continue;
#endif
            FVector P=Light->GetComponentLocation(),D=-Light->GetForwardVector();
            float Outer=-2,Scale=0,InvRadius=0,Power=Light->Intensity,Weight=1;
            if(auto* Point=Cast<UPointLightComponent>(Light)){
                if(Point->AttenuationRadius<=0)continue;
                InvRadius=1.f/Point->AttenuationRadius;
                if(auto* Spot=Cast<USpotLightComponent>(Point)){
                    Outer=FMath::Cos(FMath::DegreesToRadians(Spot->OuterConeAngle));
                    Scale=1.f/FMath::Max(.0001f,FMath::Cos(FMath::DegreesToRadians(Spot->InnerConeAngle))-Outer);
                }
                if(Point->bUseInverseSquaredFalloff)
                    Power*=ULocalLightComponent::GetUnitsConversionFactor(Point->IntensityUnits,ELightUnits::Candelas,FMath::Max(-1.f,Outer));
                else {
                    InvRadius=-InvRadius;
                    // Encode the nonphysical exponent in the length of the cone axis.
                    D*=1+FMath::Max(0.f,Point->LightFalloffExponent);
                }
                if(IsValid(ShadowFocus.Get())){
                    float Dist2=FVector::DistSquared(P,ShadowFocus->GetActorLocation());
                    Weight=1.f/(1+Dist2*InvRadius*InvRadius);
                    if(InvRadius>0)Weight/=FMath::Max(1.f,Dist2*.0001f);
                }
            }
            FLinearColor RGB=FLinearColor::FromSRGBColor(Light->LightColor)*Power;
            if(Light->bUseTemperature)RGB*=FLinearColor::MakeFromColorTemperature(Light->Temperature);
            RGB.A=Scale;
            Entries.Add(FEntry{Weight*FMath::Max3(RGB.R,RGB.G,RGB.B),FLinearColor(P.X,P.Y,P.Z,InvRadius),FLinearColor(D.X,D.Y,D.Z,Outer),RGB});
        }
        Entries.StableSort([](const FEntry& A,const FEntry& B){return A.Score>B.Score;});
        Count=FMath::Min(4,Entries.Num());
        for(int32 i=0;i<Count;++i){
            Put(FName(*FString::Printf(TEXT("ExtraPos%d"),i)),Entries[i].Pos);
            Put(FName(*FString::Printf(TEXT("ExtraDir%d"),i)),Entries[i].Dir);
            Put(FName(*FString::Printf(TEXT("ExtraPower%d"),i)),Entries[i].Power);
        }
    }
    Put(TEXT("ExtraSettings"),FLinearColor(Count,0,0,0));
    bPublished=Enabled;
}
void UVRLLightingController::StopShadow(){
    if(IsValid(ShadowCapture))ShadowCapture->DestroyComponent();
    ShadowCapture=nullptr;
    LastShadowFrame=MAX_uint64;
    NextCasterCheck=0;
}
void UVRLLightingController::UpdateShadow(bool Active){
    auto* World=GetWorld();
    auto* Light=Source(GetOwner());
    auto* Focus=ShadowFocus.Get();
    if(!World || World->bIsTearingDown || !Collection)return;
    auto* MPC=World->GetParameterCollectionInstance(Collection);
    if(!MPC)return;
    bool Allow=Active && bRealTimeCastShadow && Light && Light->CastShadows && KeyShadow>0 &&
        IsValid(Focus) && Focus->GetWorld()==World && World->GetNetMode()!=NM_DedicatedServer;
#if WITH_EDITOR
    // The baked texture binding is shared. Do not overwrite a PIE capture from the editor.
    if(World->WorldType==EWorldType::Editor && GEngine)
        for(const auto& Context:GEngine->GetWorldContexts())if(Context.WorldType==EWorldType::PIE)Allow=false;
#endif
    if(!Allow || !ShadowMap){
        if(ShadowCapture)StopShadow();
        MPC->SetVectorParameterValue(TEXT("CastOrigin"),FLinearColor::Transparent);
        return;
    }
    if(LastShadowFrame==GFrameCounter)return;
    LastShadowFrame=GFrameCounter;
    if(!ShadowCapture){
        ShadowCapture=NewObject<USceneCaptureComponent2D>(GetOwner(),NAME_None,RF_Transient|RF_DuplicateTransient);
        auto* C=ShadowCapture.Get();
        C->bCaptureEveryFrame=false;
        C->bCaptureOnMovement=false;
        C->ProjectionType=ECameraProjectionMode::Orthographic;
        C->bAutoCalculateOrthoPlanes=false;
        C->CaptureSource=SCS_SceneDepth;
        C->TextureTarget=ShadowMap;
        C->ShowFlags.SetLighting(false);
        C->ShowFlags.SetDynamicShadows(false);
        C->ShowFlags.SetTranslucency(false);
        C->ShowFlags.SetPostProcessing(false);
        C->ShowFlags.SetAtmosphere(false);
        C->ShowFlags.SetFog(false);
        C->RegisterComponentWithWorld(World);
    }
    auto* C=ShadowCapture.Get();
    const double Now=FPlatformTime::Seconds();
    if(Now>=NextCasterCheck){
        NextCasterCheck=Now+.5;
        C->HiddenComponents.Reset();
        for(TActorIterator<AActor> It(World);It;++It){
            TInlineComponentArray<UPrimitiveComponent*> Primitives(*It);
            for(auto* P:Primitives)if(IsValid(P)){
                bool Exclude=!P->CastShadow;
#if WITH_EDITORONLY_DATA
                Exclude|=P->IsEditorOnly() || P->IsVisualizationComponent();
#endif
                if(Exclude)C->HideComponent(P);
            }
        }
    }
    // A GLB root may be an empty actor with all geometry on attached siblings.
    TArray<AActor*> Members;
    Focus->GetAttachedActors(Members,true,true);
    Members.Add(Focus);
    FBox Bounds(ForceInit);
    for(auto* Member:Members)if(IsValid(Member)){
        TInlineComponentArray<UMeshComponent*> Parts(Member);
        for(auto* P:Parts)if(IsValid(P) && P->IsRegistered() && P->IsVisible() && P->GetNumMaterials()>0)
            Bounds+=P->Bounds.GetBox();
    }
    const FVector Center=Bounds.IsValid?Bounds.GetCenter():Focus->GetActorLocation();
    const double Width=FMath::Clamp(ShadowWidth,10.f,20000.f);
    const double Texel=Width/ShadowMap->SizeX;
    const FRotator Rotation=Light->GetComponentRotation();
    const FRotationMatrix Axes(Rotation);
    const FVector X=Axes.GetUnitAxis(EAxis::X),Y=Axes.GetUnitAxis(EAxis::Y),Z=Axes.GetUnitAxis(EAxis::Z);
    auto Snap=[Texel](double V){return FMath::GridSnap(V,Texel);};
    const FVector Origin=Y*Snap(Center|Y)+Z*Snap(Center|Z)+X*((Center|X)-FMath::Clamp(ShadowReach,10.f,50000.f));
    C->OrthoWidth=Width;
    C->SetWorldLocationAndRotation(Origin,Rotation);
    C->CaptureScene();
    auto Pack=[](FVector V,float W){return FLinearColor(V.X,V.Y,V.Z,W);};
    MPC->SetVectorParameterValue(TEXT("CastOrigin"),Pack(Origin,FMath::Clamp(KeyShadow,0.f,1.f)));
    MPC->SetVectorParameterValue(TEXT("CastRight"),Pack(Y,1./Width));
    MPC->SetVectorParameterValue(TEXT("CastUp"),Pack(Z,FMath::Max(0.f,ShadowBias)));
    MPC->SetVectorParameterValue(TEXT("CastForward"),Pack(X,FMath::Clamp(ShadowSoftness,0.f,4.f)));
}
void UVRLLightingController::Refresh(){
    if(!IsRegistered() || !GetWorld())return;
    ReadKey();
    auto* Main=FindKey(GetWorld());
    if(Main && Main!=GetOwner() && Main->FindComponentByClass<UVRLLightingController>()){StopShadow();bPublished=false;return;}
    const bool Active=Main && Main==GetOwner();
    Publish(Active);
    UpdateShadow(Active);
}
void UVRLLightingController::OnRegister(){
    Super::OnRegister();
    if(!GetWorld() || IsTemplate())return;
    if(!Collection) Collection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/VRLStylized/Core/MPC_VRLLighting"));
    if(!ShadowMap)ShadowMap=LoadObject<UTextureRenderTarget2D>(nullptr,TEXT("/VRLStylized/Core/RT_VRLCastDepth"),nullptr,LOAD_NoWarn);
    if(!bCaptured) CaptureKey();
#if WITH_EDITOR
    if(GetWorld()->WorldType==EWorldType::Editor && !EditorTick.IsValid())
        EditorTick=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float){Refresh();return true;}));
#endif
    Refresh();
}
void UVRLLightingController::OnUnregister(){
    FTSTicker::GetCoreTicker().RemoveTicker(EditorTick);
    EditorTick.Reset();
    if(GetWorld() && !GetWorld()->bIsTearingDown && bPublished){UpdateShadow(false);Publish(false);}
    StopShadow();
    Super::OnUnregister();
}
void UVRLLightingController::TickComponent(float Delta,ELevelTick Type,FActorComponentTickFunction* Tick){
    Super::TickComponent(Delta,Type,Tick);
    if(!EditorTick.IsValid())Refresh();
}
#if WITH_EDITOR
void UVRLLightingController::PostEditChangeProperty(FPropertyChangedEvent& E){
    const FName N=E.GetMemberPropertyName();
    WriteKey(N==TEXT("KeyYaw") || N==TEXT("KeyElevation"),N==TEXT("KeyIntensity") || N==TEXT("KeyColor") || N==TEXT("KeyShadow"));
    Super::PostEditChangeProperty(E);
    Refresh();
}
void UVRLLightingController::PostEditUndo(){Super::PostEditUndo();Refresh();}
#endif
