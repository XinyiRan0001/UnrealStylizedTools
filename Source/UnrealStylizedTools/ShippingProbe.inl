#include "CoreMinimal.h"
#if VRL_SHIPPING_PROBE
#include "DynamicRHI.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_4.h>
#include "Windows/HideWindowsPlatformTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Texture.h"
#include "Engine/GameViewportClient.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/SpotLight.h"
#include "Components/SpotLightComponent.h"
#include "VRLDeformationOutline.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "VRLInnerOutline.h"
#include "VRLLightingController.h"
#include "VRLFaceFrame.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "ImageUtils.h"

namespace VRLCheck {
static const TCHAR* const Cases[]={
 TEXT("Sample"),TEXT("Base"),TEXT("Repeat"),TEXT("CoolWarm"),TEXT("FaceSDF"),TEXT("Bangs"),TEXT("Sockets"),TEXT("Skin"),
 TEXT("Hair"),TEXT("MatCap"),TEXT("Specular"),TEXT("Cloth"),TEXT("Rim"),TEXT("Ambient"),TEXT("Point"),
 TEXT("Cast"),TEXT("ScreenRim"),TEXT("Contact"),TEXT("Inner"),TEXT("Smooth"),TEXT("CharacterGrade"),TEXT("GlobalGrade"),
 TEXT("Emission"),TEXT("Bloom"),TEXT("Brow"),TEXT("Outline"),TEXT("Debug"),TEXT("Paint"),TEXT("Normals"),TEXT("Ramp"),TEXT("Spot"),TEXT("ExtraSun"),TEXT("Body"),TEXT("Blend"),TEXT("FinalRepeat"),TEXT("Baked"),TEXT("NoShadow"),TEXT("ShadowRig")};
static int32 Step=-1,Frames=0;
static bool Pending=false;
static FString Dir;
static AVRLInnerOutline* FX=nullptr;
static UVRLFaceFrame* Face=nullptr;
static UVRLLightingController* Rig=nullptr;
static APointLight* Point=nullptr;
static ASpotLight* Spot=nullptr;
static ADirectionalLight* Extra=nullptr;
static double WaitStart=0;
struct FSlot {
 USkeletalMeshComponent* Mesh;
 int32 Index;
 TStrongObjectPtr<UMaterialInterface> Original;
 TStrongObjectPtr<UMaterialInstanceDynamic> MID;
};
static TArray<FSlot> Slots;
static void Note(const FString& Line){
 FFileHelper::SaveStringToFile(Line+LINE_TERMINATOR,*(Dir/TEXT("events.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
}
static void Shot(int32 W,int32 H,const TArray<FColor>& Pixels){
 if(!Pending)return;
 TArray64<uint8> PNG;
 FImageUtils::PNGCompressImageArray(W,H,Pixels,PNG);
 const bool Ok=FFileHelper::SaveArrayToFile(PNG,*(Dir/(FString(Cases[Step])+TEXT(".png"))));
 Note(FString::Printf(TEXT("%s %dx%d saved=%d dynamicHair=%d"),Cases[Step],W,H,Ok,Face && Face->IsCapturingHair()));
 Pending=false;
 ++Step;
 if(Step==UE_ARRAY_COUNT(Cases)){Note(TEXT("DONE"));Slots.Reset();RequestEngineExit(TEXT("VRL validation complete"));}
 Frames=0;
}
static bool Init(UWorld* World,APlayerController* PC){
 Dir=FPaths::ProjectSavedDir()/TEXT("VRLValidation");
 IFileManager::Get().MakeDirectory(*Dir,true);
 FFileHelper::SaveStringToFile(World->GetMapName()+LINE_TERMINATOR,*(Dir/TEXT("events.txt")));
 for(TActorIterator<AActor> It(World);It;++It){
  if(auto* F=It->FindComponentByClass<UVRLFaceFrame>();F && F->Target)Face=F;
  if(auto* E=Cast<AVRLInnerOutline>(*It))FX=E;
 }
 if(!Face){Note(TEXT("FAIL no face target"));return false;}
 const FVector Eyes=(Face->Target->GetSocketLocation(Face->LeftEye)+Face->Target->GetSocketLocation(Face->RightEye))*.5;
 auto* Cam=World->SpawnActor<ACameraActor>(Eyes+FVector(85,0,-14),FRotator(0,180,0));
 Cam->GetCameraComponent()->SetFieldOfView(75);
 Cam->GetCameraComponent()->bConstrainAspectRatio=false;
 World->GetGameViewport()->EngineShowFlags.SetTemporalAA(false);
 for(TActorIterator<AActor> It(World);It;++It)if(It->GetClass()->GetName().Contains(TEXT("VolumetricCloud")))It->SetActorHiddenInGame(true);
 auto& PP=Cam->GetCameraComponent()->PostProcessSettings;
 PP.bOverride_AutoExposureMinBrightness=PP.bOverride_AutoExposureMaxBrightness=true;
 PP.AutoExposureMinBrightness=PP.AutoExposureMaxBrightness=10;
 PC->bAutoManageActiveCameraTarget=false;
 PC->SetViewTarget(Cam);
 if(!FX)FX=World->SpawnActor<AVRLInnerOutline>();
 Rig=UVRLLightingController::AddToKey(UVRLLightingController::FindKey(World));
 Note(FString::Printf(TEXT("camera %s rig=%d"),*Eyes.ToString(),Rig!=nullptr));
 Spot=World->SpawnActor<ASpotLight>(Eyes+FVector(75,0,0),FRotator(0,180,0));
 Extra=World->SpawnActor<ADirectionalLight>(FRotator(0,180,0).Vector(),FRotator(0,180,0));
 for(auto* L:{Spot->GetLightComponent(),Extra->GetLightComponent()}){
  L->SetMobility(EComponentMobility::Movable);
  L->SetLightColor(FLinearColor(.05f,1,.15f)); L->SetIntensity(0);
 }
 Point=World->SpawnActor<APointLight>(Eyes+FVector(60,-40,0),FRotator::ZeroRotator);
 Point->GetLightComponent()->SetMobility(EComponentMobility::Movable);
 Point->GetLightComponent()->SetLightColor(FLinearColor(.05f,.15f,1));
 Point->GetLightComponent()->SetIntensity(0);
 for(auto* L:{Point->FindComponentByClass<UPointLightComponent>(),Spot->FindComponentByClass<UPointLightComponent>()}){
  L->SetIntensityUnits(ELightUnits::Candelas);
  L->SetAttenuationRadius(500.f);
 }
 auto* Cone=Spot->FindComponentByClass<USpotLightComponent>();
 Cone->SetOuterConeAngle(70);
 Cone->SetInnerConeAngle(55);
 Cone->SetWorldRotation(FRotator(-12,180,0));
 for(TActorIterator<AActor> It(World);It;++It){
  TInlineComponentArray<USkeletalMeshComponent*> Meshes(*It);
  for(auto* M:Meshes)for(int32 i=0;i<M->GetNumMaterials();++i){
   auto* Mat=M->GetMaterial(i);
   if(!Mat || !Mat->GetMaterial() || !Mat->GetMaterial()->GetName().StartsWith(TEXT("M_VRL")))continue;
   auto& S=Slots.AddDefaulted_GetRef();
   S.Mesh=M;S.Index=i;S.Original.Reset(Mat);
   auto* Old=Cast<UMaterialInstanceDynamic>(Mat);
   auto* D=Old?Old:UMaterialInstanceDynamic::Create(Mat,M);
   S.MID.Reset(D);
   Note(Mat->GetName()+TEXT(" -> ")+Mat->GetMaterial()->GetPathName());
  }
 }
 for(const TCHAR* Name:{TEXT("M_VRLBloomAdd"),
TEXT("M_VRLBloomExtract"),
TEXT("M_VRLBloomX"),
TEXT("M_VRLBloomY"),
TEXT("M_VRLBodySkin"),
TEXT("M_VRLBrowReveal"),
TEXT("M_VRLContactShadow"),
TEXT("M_VRLHairCaster"),
TEXT("M_VRLInnerEdges"),
TEXT("M_VRLNormalX"),
TEXT("M_VRLNormalY"),
TEXT("M_VRLOutline"),
TEXT("M_VRLScreenRim"),
TEXT("M_VRLStudioBackground"),
TEXT("M_VRLStylizedGrade"),
TEXT("M_VRLToon"),
TEXT("M_VRLToon_Auto"),
TEXT("MI_VRLBodySkin"),
TEXT("MI_VRLToon"),
TEXT("MI_VRLToon_Auto"),
TEXT("MPC_VRLDebug"),
TEXT("MPC_VRLLighting"),
TEXT("RT_VRLCastDepth"),
TEXT("RT_VRLHair"),
TEXT("T_BangsMask"),
TEXT("T_HairNeutral"),
TEXT("T_HairWhite"),
TEXT("T_MatCapPearl"),
TEXT("T_MatCapSatin"),
TEXT("T_MatCapSteel"),
TEXT("T_VRLFaceSDF")}){
  FString Path=FString(TEXT("/VRLStylized/Core/"))+Name+TEXT(".")+Name;
  auto* Obj=LoadObject<UObject>(nullptr,*Path);
  Note(FString(Obj?TEXT("Loaded "):TEXT("MISSING "))+Name);
 }
 UGameViewportClient::OnScreenshotCaptured().AddStatic(&Shot);
 return Slots.Num()>0;
}
static void Apply(){
 if(!Step)return;
 FString K=Cases[Step];
 if(Step==1 && Rig){
  auto* Sun=Rig->GetOwner()->FindComponentByClass<ULightComponent>();
  Sun->SetMobility(EComponentMobility::Movable);
  Sun->SetWorldRotation(FRotator(-32,124,0));
  Sun->SetIntensity(1.2f);
 }
 if(K=="Baked" || K=="NoShadow" || K=="ShadowRig"){
  Face->DynamicHair=false;
 }
 Face->Refresh();

 FX->bScreenRim=K=="ScreenRim";FX->ScreenRimIntensity=2;FX->RimDirection=EVRLRimDirection::AllSides;
 FX->bContactShadow=K=="Contact";FX->ContactStrength=1;
 FX->bInnerOutline=K=="Inner" || K=="Smooth";FX->bSmoothNormalOutline=K=="Smooth";
 FX->bStylizedBloom=K=="Bloom";FX->BloomIntensity=2;
 FX->bColorGrading=K=="CharacterGrade" || K=="GlobalGrade";FX->bCharacterOnly=K!="GlobalGrade";FX->GradeExposure=-2;
 FX->bHairTransparency=K=="Brow";FX->Refresh();
 if(Rig){Rig->bAccents=K=="ShadowRig";Rig->ShadowFocus=Face->GetOwner();Rig->bRealTimeCastShadow=K=="Cast";Rig->Refresh();}
 Spot->GetLightComponent()->SetIntensity(K=="Spot"?15.f:0.f);
 Extra->GetLightComponent()->SetIntensity(K=="ExtraSun"?.5f:0.f);
 Point->GetLightComponent()->SetIntensity(K=="Point"?12.f:0.f);
 for(auto& S:Slots){
  auto* D=S.MID.Get();
  if(S.Mesh->GetMaterial(S.Index)!=D)S.Mesh->SetMaterial(S.Index,D);
  const bool Head=S.Mesh==Face->Target;
  const bool Hair=S.Original->GetName().Contains(TEXT("Hair"));
  auto Set=[D](FName N,float V){D->SetScalarParameterValue(N,V);};
  Set("MaterialStyle",K=="CoolWarm"); Set("FaceWeight",K=="FaceSDF"?0:1);
  Set("BodyShading",K=="Body"?1:2); Set("FringeBlend",K=="Blend"?1:0);Set("FringeEnabled",1);Set("FringeStrength",(K=="Bangs" || K=="Blend" || K=="Baked")?1:0);Set("FringeDrop",.09f);if(K=="Baked")D->SetTextureParameterValue(TEXT("FringeMap"),LoadObject<UTexture>(nullptr,TEXT("/VRLStylized/Core/T_BangsMask.T_BangsMask")));
  Set("SocketFill",K=="Sockets"); Set("SkinAmount",K=="Skin");Set("Scatter",1);
  Set("HairEnabled",K=="Hair" && Hair);Set("HairStrength",2);Set("HairWidth",.45f);
  Set("MatCapEnabled",K=="MatCap");Set("MatCapIntensity",1);
  Set("StylizedSpecular",K=="Specular");Set("SpecIntensity",1);Set("SpecSize",1);
  Set("ClothEnabled",K=="Cloth");Set("ClothSheen",1);
  Set("RimStrength",K=="Rim"?2:0); Set("AmbientStrength",K=="Ambient"?2:0);
  Set("GlowEnabled",(K=="Emission" || K=="Bloom") && Hair);Set("GlowPower",4);
  Set("BrowRole",Hair?1:(Head && S.Index==1?2:0));Set("BrowOpacity",1);Set("BrowSource",2);
  Set("ArtPreview",K=="Debug"?1:0); Set("PaintEnabled",K=="Paint");Set("PaintMode",0);Set("PaintInvert",1);Set("PaintStrength",1);
  Set("EditNormals",K=="Normals");Set("EditShape",0);Set("EditWeight",1);Set("RampAssigned",K=="Ramp");Set("RampStrength",K=="Ramp"?1:0);
  if(K=="Outline")S.Mesh->SetOverlayMaterial(LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/M_VRLOutline.M_VRLOutline")));
  else S.Mesh->SetOverlayMaterial(nullptr);
 }
}
// Peak DXGI local memory charged to this process across adapters at a case boundary.
static double LocalMiB(){
 IDXGIFactory1* Factory=nullptr;
 if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&Factory))))return -1;
 double Peak=-1;
 IDXGIAdapter1* Adapter=nullptr;
 for(UINT I=0;SUCCEEDED(Factory->EnumAdapters1(I,&Adapter));++I){
  IDXGIAdapter3* A=nullptr;
  if(SUCCEEDED(Adapter->QueryInterface(IID_PPV_ARGS(&A)))){
   DXGI_QUERY_VIDEO_MEMORY_INFO Info{};
   if(SUCCEEDED(A->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&Info)))
    Peak=FMath::Max(Peak,double(Info.CurrentUsage)/1048576.);
   A->Release();
  }
  Adapter->Release();
 }
 Factory->Release();
 return Peak;
}
static void Tick(UWorld* World,ELevelTick,float){
 if(!World || !World->IsGameWorld() || !World->GetFirstPlayerController() || !World->GetGameViewport())return;
 if(Step>=int32(UE_ARRAY_COUNT(Cases)))return;
 ++Frames;
 if(Step<0){
  if(Frames<400)return;
  if(!Init(World,World->GetFirstPlayerController())){RequestEngineExit(TEXT("VRL validation complete"));return;}
  Step=0;Frames=1;
 }
 if(Pending){if(Frames>240){Note(TEXT("FAIL screenshot timeout"));RequestEngineExit(TEXT("VRL validation complete"));}return;}
 if(Frames==1 && Step>=0 && !Dir.IsEmpty() && Step>0)Apply();
 static const bool Profile=FParse::Param(FCommandLine::Get(),TEXT("VRLProfile"));
 if(Profile && Frames>24){
  static double Last=0;
  static FString Rows;
  const double Now=FPlatformTime::Seconds();
  if(Frames>64){
   Rows+=FString::Printf(TEXT("%s,%.6f,%.6f\n"),Cases[Step],(Now-Last)*1000.,FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
  }
  Last=Now;
  if(Frames==224){
   Note(FString::Printf(TEXT("Memory %s %.2f"),Cases[Step],LocalMiB()));
   ++Step;Frames=0;
   if(Step==UE_ARRAY_COUNT(Cases)){
    bool Saved=FFileHelper::SaveStringToFile(Rows,*(Dir/TEXT("frames.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    Note(Saved?TEXT("DONE"):TEXT("FAIL CSV"));Slots.Reset();RequestEngineExit(TEXT("Profile complete"));
   }
  }
  return;
 }
 if(Frames==24){
  if(!WaitStart)WaitStart=FPlatformTime::Seconds();
  int Missing=0;
  for(auto& S:Slots)if(!S.Mesh->GetSceneProxy())++Missing;
  if(Missing && FPlatformTime::Seconds()-WaitStart<120){--Frames;return;}
  if(Missing){Note(TEXT("FAIL mesh proxy timeout"));RequestEngineExit(TEXT("Missing proxy"));return;}
  static int Stable=0;
  if(++Stable<10){--Frames;return;}
  Stable=0;
  Note(FString::Printf(TEXT("ready %s missing=%d wait=%.2f"),Cases[Step],Missing,FPlatformTime::Seconds()-WaitStart));
  WaitStart=0;
  if(Profile)return;
  if(!Step){
   auto* Probe=NewObject<UVRLDeformationOutline>(Face->GetOwner());
   bool Success=Probe->Sample(Face->Target,.1f,true);
   Note(FString::Printf(TEXT("Deformation=%d %s"),Success,*Probe->Status));
   Probe->Release();
  }
  auto* PC=World->GetFirstPlayerController();
  FVector V;FRotator R;
  PC->GetPlayerViewPoint(V,R);
  auto* M=Face->Target.Get();
  if(Step<3 || Step==12 || Step==30)Note(FString::Printf(TEXT("proxy=%d mesh=%d data=%d lod=%d render=%d mainPass=%d captureOnly=%d hideSkin=%d recently=%d"),M->GetSceneProxy()!=nullptr,M->GetMeshObject()!=nullptr,M->GetSkeletalMeshRenderData()!=nullptr,M->GetPredictedLODLevel(),M->ShouldRender(),int(M->bRenderInMainPass),int(M->bVisibleInSceneCaptureOnly),int(M->bHideSkin),int(M->WasRecentlyRendered())));
  if(Step<3)Note(FString::Printf(TEXT("view=%s rot=%s bounds=%s size=%s eye=%s visible=%d hidden=%d actorHidden=%d recent=%d"),*V.ToString(),*R.ToString(),*M->Bounds.Origin.ToString(),*M->Bounds.BoxExtent.ToString(),*M->GetSocketLocation(Face->LeftEye).ToString(),M->IsVisible(),int(M->bHiddenInGame),M->GetOwner()->IsHidden(),M->WasRecentlyRendered()));

  Pending=true;
  FScreenshotRequest::RequestScreenshot(false);
 }
}
}
#endif
