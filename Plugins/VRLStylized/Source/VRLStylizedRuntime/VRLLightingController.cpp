#include "VRLLightingController.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
    bPublished=Enabled;
}
void UVRLLightingController::Refresh(){
    if(!IsRegistered() || !GetWorld())return;
    ReadKey();
    auto* Main=FindKey(GetWorld());
    if(Main && Main!=GetOwner() && Main->FindComponentByClass<UVRLLightingController>()){bPublished=false;return;}
    Publish(Main && Main==GetOwner());
}
void UVRLLightingController::OnRegister(){
    Super::OnRegister();
    if(!GetWorld() || IsTemplate())return;
    if(!Collection) Collection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/VRL/MPC_VRLLighting"));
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
    if(GetWorld() && !GetWorld()->bIsTearingDown) Publish(false);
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
