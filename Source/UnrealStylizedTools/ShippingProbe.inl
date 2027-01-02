#include "CoreMinimal.h"
#if VRL_SHIPPING_PROBE
#include "DynamicRHI.h"
#include "Animation/AnimSequence.h"
#include "Misc/App.h"
#include "HAL/IConsoleManager.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ContentStreaming.h"
#include "Kismet/GameplayStatics.h"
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
 TEXT("Emission"),TEXT("Bloom"),TEXT("Brow"),TEXT("Outline"),TEXT("Debug"),TEXT("Paint"),TEXT("Normals"),TEXT("Ramp"),TEXT("Spot"),TEXT("ExtraSun"),TEXT("Body"),TEXT("Blend"),TEXT("Overlap"),TEXT("Protected"),TEXT("FinalRepeat"),TEXT("Baked"),TEXT("NoShadow"),TEXT("ShadowRig")};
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
 float BaseOffset=0;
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
 FFileHelper::SaveStringToFile(World->GetMapName()+TEXT(" ")+GDynamicRHI->GetName()+LINE_TERMINATOR,*(Dir/TEXT("events.txt")));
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
   Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FaceOffset")),S.BaseOffset);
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
TEXT("M_VRLFeatureCapture"),
TEXT("M_VRLNeutral"),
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
  Set("BodyShading",K=="Body"?1:2); const bool Overlap=K=="Overlap" || K=="Protected"; Set("FaceOffset",Overlap?-.72f:S.BaseOffset); Set("FringeBlend",K=="Blend" || K=="Protected"?1:0);Set("FringeEnabled",1);Set("FringeStrength",(Overlap || K=="Bangs" || K=="Blend" || K=="Baked")?1:0);Set("FringeDrop",.09f);if(K=="Baked")D->SetTextureParameterValue(TEXT("FringeMap"),LoadObject<UTexture>(nullptr,TEXT("/VRLStylized/Core/T_BangsMask.T_BangsMask")));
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
// Optional local VRoid fixture, never included in a regular build.
static void SpeechTick(UWorld* W){
 static const TCHAR* Names[]={TEXT("Closed"),TEXT("OpenA"),TEXT("StaticA"),TEXT("OpenO"),TEXT("Return"),TEXT("NoReveal"),TEXT("Reveal")};
 static bool Travel=false;
 static int Age=0,Index=0,Ready=0;
 static double Begin=FPlatformTime::Seconds();
 if(Index>=UE_ARRAY_COUNT(Names))return;
 if(!W->GetMapName().EndsWith(TEXT("ShippingFace"))){
  if(!Travel){
   Travel=true;
   UGameplayStatics::OpenLevel(W,FName(TEXT("/Game/VRoidTest/Regression/ShippingFace")));
  }else if(++Age>1800)RequestEngineExit(TEXT("VRoid travel timeout"));
  return;
 }
 if(!Face){
  Dir=FPaths::ProjectSavedDir()/TEXT("VRLValidation");
  IFileManager::Get().MakeDirectory(*Dir,true);
  for(TActorIterator<AActor> It(W);It;++It){
   if(auto* F=It->FindComponentByClass<UVRLFaceFrame>();F && F->Target)Face=F;
   if(auto* E=Cast<AVRLInnerOutline>(*It))FX=E;
  }
  if(!Face){if(++Age>1200){Note(TEXT("FAIL face missing"));RequestEngineExit(TEXT("Missing face"));}return;}
  Age=0;
  auto* M=Face->Target.Get();
  FVector Eyes=(M->GetSocketLocation(Face->LeftEye)+M->GetSocketLocation(Face->RightEye))*.5;
  auto* Cam=W->SpawnActor<ACameraActor>(Eyes+FVector(22,0,-3),FRotator(0,180,0));
  Cam->GetCameraComponent()->SetFieldOfView(90);
  auto& Exposure=Cam->GetCameraComponent()->PostProcessSettings;
  Exposure.bOverride_AutoExposureMinBrightness=Exposure.bOverride_AutoExposureMaxBrightness=true;
  Exposure.AutoExposureMinBrightness=Exposure.AutoExposureMaxBrightness=1.f;
  Exposure.bOverride_AutoExposureBias=true;
  Exposure.AutoExposureBias=0.f;
  Cam->GetCameraComponent()->bConstrainAspectRatio=false;
  auto* PC=W->GetFirstPlayerController();
  PC->bAutoManageActiveCameraTarget=false;PC->SetViewTarget(Cam);
  W->GetGameViewport()->EngineShowFlags.SetTemporalAA(false);
  Note(FString::Printf(TEXT("VRoid %s savedDynamic=%d FX=%d"),GDynamicRHI->GetName(),Face->DynamicFacialSDF,FX!=nullptr));
  UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 X,int32 Y,const TArray<FColor>& Pixels){
   if(!Pending || Index>=UE_ARRAY_COUNT(Names))return;
   TArray64<uint8> PNG;
   FImageUtils::PNGCompressImageArray(X,Y,Pixels,PNG);
   bool Ok=FFileHelper::SaveArrayToFile(PNG,*(Dir/(FString(Names[Index])+TEXT(".png"))));
   auto* Part=Face->Target.Get();
   const auto& D=Part->GetCustomPrimitiveData().Data;
   Note(FString::Printf(TEXT("%s saved=%d shapes=%d active=%d lower=%.6f"),Names[Index],Ok,Face->MouthCount(),Part->ActiveMorphTargets.Num(),D.IsValidIndex(27)?D[27]:0.f));
   Pending=false;Age=0;Begin=FPlatformTime::Seconds();
   if(++Index==UE_ARRAY_COUNT(Names)){Note(TEXT("DONE"));RequestEngineExit(TEXT("Speech done"));}
  });
 }
 ++Age;
 auto* M=Face->Target.Get();
 if(Age==1){
  M->SetMorphTarget(TEXT("Fcl_MTH_A"),Index==1 || Index==2?1.f:0.f);
  M->SetMorphTarget(TEXT("Fcl_MTH_O"),Index==3?1.f:0.f);
  Face->DynamicFacialSDF=Index!=2;
  Face->Refresh();
  if(FX && (Index==0 || Index>=5)){FX->bHairTransparency=Index==6;FX->Refresh();}
 }
 if(Index==0 && M->GetSceneProxy() && ++Ready==60){
  const int Left=IStreamingManager::Get().StreamAllResources(30.f);
  Note(FString::Printf(TEXT("speech wait=%.2f streaming=%d"),FPlatformTime::Seconds()-Begin,Left));
 }
 if(!Pending && Age>=90 && (Index || Ready>=150) && FPlatformTime::Seconds()-Begin>(Index==0?4.:1.2) && M->GetSceneProxy()){
  Pending=true;FScreenshotRequest::RequestScreenshot(false);
 }
 if(FPlatformTime::Seconds()-Begin>235.){Note(TEXT("FAIL speech timeout"));RequestEngineExit(TEXT("Speech timeout"));}
}
// Shipping probe only. Reuse the source poses but allocate independent face frames,
// draw components, material instances and live masks. Alternate ABBA, never time setup.
static TArray<UVRLFaceFrame*> Crowd;
// Each character has its own animation player. Modular meshes follow that character alone.
static int StressCount=0;
static int StressBlock=0;
static int StressFrame=0;
static float ClipSeconds=0;
static bool StressShot=false;
static TArray<FTransform> StressHeads;
static TArray<bool> StressMoved;
static void StressFail(const FString& Reason){
 Note(TEXT("FAIL ")+Reason);StressBlock=8;RequestEngineExit(TEXT("Stress failed"));
}
static void SetupStress(UWorld* W){
 auto* Clip=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Character/final-repaired/SkeletalMeshes/Idle.Idle"));
 if(!Clip || Clip->GetPlayLength()<=0){StressFail(TEXT("Idle missing"));return;}
 ClipSeconds=Clip->GetPlayLength();
 FApp::SetFixedDeltaTime(1./60.);FApp::SetUseFixedTimeStep(true);
 auto* Camera=Cast<ACameraActor>(W->GetFirstPlayerController()->GetViewTarget());
 if(!Camera){StressFail(TEXT("camera"));return;}
 Camera->SetActorLocation(Camera->GetActorLocation()+FVector(1550,0,-245+158*((StressCount-1)/5)));
 FX->bStylizedBloom=true;FX->BloomIntensity=1;FX->bEmissionOnly=false;
 FX->bContactShadow=true;FX->ContactStrength=1;
 StressHeads.SetNum(StressCount);StressMoved.Init(false,StressCount);
 for(int I=0;I<StressCount;++I){
  auto* F=Crowd[I];auto* Head=F->Target.Get();
  if(!Head || Head->GetSkeletalMeshAsset()->GetSkeleton()!=Clip->GetSkeleton()){StressFail(TEXT("skeleton mismatch"));return;}
  Head->SetLeaderPoseComponent(nullptr,true,true);
  Head->SetComponentTickEnabled(true);
  Head->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
  Head->PlayAnimation(Clip,true);
  if(I==0){
   TSet<USkeletalMeshComponent*> Parts;
   for(auto& S:Slots)Parts.Add(S.Mesh);
   for(auto* P:Parts)if(P!=Head)P->SetLeaderPoseComponent(Head,true);
  }else{
   TInlineComponentArray<USkeletalMeshComponent*> Parts(F->GetOwner());
   for(auto* P:Parts)if(P!=Head)P->SetLeaderPoseComponent(Head,true);
  }
 }
 UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 X,int32 Y,const TArray<FColor>& Pixels){
  if(!StressShot)return;
  TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(X,Y,Pixels,PNG);
  if(X!=1920 || Y!=1080 || !FFileHelper::SaveArrayToFile(PNG,*(Dir/TEXT("grid.png"))))StressFail(TEXT("image"));
  StressShot=false;
 });
 Note(FString::Printf(TEXT("stress count=%d slots=%d clip=%.3f"),StressCount,Slots.Num(),ClipSeconds));
}
static void StressTick(){
 if(StressBlock>=8)return;
 static FString Rows;
 static double Last=0;
 static uint64 Prev=0;
 const int Tiers[]={0,1,2,3,3,2,1,0};
 int Tier=Tiers[StressBlock];
 if(!StressFrame){
  FX->SetVRLQuality(EVRLQuality(Tier));
  for(int I=0;I<StressCount;++I){
   Crowd[I]->Target->SetPosition(ClipSeconds*I/StressCount,false);
   StressMoved[I]=false;
  }
 }
 if(StressBlock==2 && StressFrame==20){StressShot=true;FScreenshotRequest::RequestScreenshot(false);}
 uint64 Count=0;
 for(int I=0;I<StressCount;++I){
  auto* F=Crowd[I];auto* M=F->Target.Get();
  Count+=F->GetHairCaptureCount();
  if(StressFrame>=96){
   if(!M->GetSceneProxy() || !F->IsCapturingHair() || !M->IsPlaying()){StressFail(TEXT("inactive character"));return;}
   if(StressFrame==96 || StressFrame==335 || StressFrame%32==0){
    auto Pose=M->GetSocketTransform(F->HeadBone);
    if(StressFrame==96)StressHeads[I]=Pose;
    else if(!StressHeads[I].Equals(Pose,1.e-6))StressMoved[I]=true;
    UTexture* Mask=nullptr;
    M->GetMaterial(F->HairSlot)->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeLive")),Mask);
    auto* RT=Cast<UTextureRenderTarget2D>(Mask);
    if(!RT || RT->SizeX!=(128<<Tier)){StressFail(TEXT("mask"));return;}
   }
  }
 }
 double Now=FPlatformTime::Seconds();
 if(StressFrame>=96)Rows+=FString::Printf(TEXT("%d,%d,%d,%.6f,%.6f,%d\n"),StressCount,StressBlock,Tier,1000*(Now-Last),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),int(Count-Prev));
 Last=Now;Prev=Count;
 if(++StressFrame<336)return;
 if(StressMoved.Contains(false) || StressShot || FX->HasBloomPasses()!=(Tier!=0) || (FX->ContactPass!=nullptr)!=(Tier>=2)){
  for(int I=0;I<StressCount;++I)Note(FString::Printf(TEXT("actor=%d moved=%d time=%.3f"),I,int(StressMoved[I]),Crowd[I]->Target->GetPosition()));
  StressFail(FString::Printf(TEXT("motion=%d pending=%d bloom=%d contact=%d"),StressMoved.Contains(false),StressShot,FX->HasBloomPasses(),FX->ContactPass!=nullptr));return;
 }
 Note(FString::Printf(TEXT("block=%d tier=%d localMiB=%.2f"),StressBlock,Tier,LocalMiB()));
 StressFrame=0;
 if(++StressBlock==8){
  bool Ok=FFileHelper::SaveStringToFile(Rows,*(Dir/TEXT("stress.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
  Note(Ok?TEXT("DONE"):TEXT("FAIL output"));Slots.Reset();RequestEngineExit(TEXT("Stress complete"));
 }
}

static void BeginCrowd(UWorld* World){
 Step=5;Apply();
 if(StressCount){
  TSet<USkeletalMeshComponent*> Existing;
  for(auto& Item:Slots)Existing.Add(Item.Mesh);
  for(TActorIterator<AActor> It(World);It;++It){
   TInlineComponentArray<USkeletalMeshComponent*> Parts(*It);
   for(auto* P:Parts){
    if(Existing.Contains(P) || !P->IsRegistered() || !P->GetSkeletalMeshAsset() || P->bVisibleInSceneCaptureOnly)continue;
    if(P->GetSkeletalMeshAsset()->GetSkeleton()!=Face->Target->GetSkeletalMeshAsset()->GetSkeleton())continue;
    Slots.AddDefaulted_GetRef().Mesh=P;
    Existing.Add(P);
   }
  }
  Note(FString::Printf(TEXT("mesh components per character=%d"),Existing.Num()));
 }
 Crowd.Add(Face);
 for(int N=1;N<(StressCount?StressCount:4);++N){
  auto* Owner=World->SpawnActor<AActor>();
  TMap<UMeshComponent*,USkeletalMeshComponent*> Copies;
  for(auto& Item:Slots){
   auto* Src=Item.Mesh;
   if(Copies.Contains(Src))continue;
   auto* Part=NewObject<USkeletalMeshComponent>(Owner);
   Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Part->SetGenerateOverlapEvents(false);
   Part->SetSkeletalMesh(Src->GetSkeletalMeshAsset());
   if(!Owner->GetRootComponent())Owner->SetRootComponent(Part);
   auto Pose=Src->GetComponentTransform();
   const int Cols[]={0,-1,1,-2,2};
   Pose.AddToTranslation(StressCount?FVector(0,300*Cols[N%5],316*(N/5)):FVector(0,60*N,0));
   Part->SetWorldTransform(Pose);
   for(int I=0;I<Src->GetNumMaterials();++I){
    auto* Mat=Src->GetMaterial(I);
    if(Src==Face->Target && I==Face->HairSlot && Mat){
     auto* Parent=Mat;
     while(auto* Dyn=Cast<UMaterialInstanceDynamic>(Parent))Parent=Dyn->Parent;
     auto* Base=UMaterialInstanceDynamic::Create(Parent,Part);
     Base->CopyMaterialUniformParameters(Mat);
     Base->SetTextureParameterValue(TEXT("FringeLive"),Face->EditorMask); Base->SetScalarParameterValue(TEXT("FringeEnabled"),1);Base->SetScalarParameterValue(TEXT("FringeStrength"),1);
     Mat=Base;
    }
    Part->SetMaterial(I,Mat);
   }
   Part->RegisterComponent();
   if(!StressCount)Part->SetLeaderPoseComponent(Src,true);
   Copies.Add(Src,Part);
  }
  auto* F=NewObject<UVRLFaceFrame>(Owner);
  F->HeadBone=Face->HeadBone;F->NeckBone=Face->NeckBone;
  F->LeftEye=Face->LeftEye;F->RightEye=Face->RightEye;
  F->FlipForward=Face->FlipForward;F->FollowLight=Face->FollowLight;
  F->bUseAnchors=Face->bUseAnchors;F->LocalA=Face->LocalA;F->LocalB=Face->LocalB;F->LocalUp=Face->LocalUp;
  F->DynamicHair=true;F->HairParts=Face->HairParts;F->HairSlot=Face->HairSlot;
  F->HairMaterial=Face->HairMaterial;F->CasterMaterial=Face->CasterMaterial;F->EditorMask=Face->EditorMask;
  F->Target=Copies.FindRef(Face->Target.Get());
  F->NormalReceivers.Reset();
  for(auto& P:F->HairParts)P.Mesh=Copies.FindRef(P.Mesh.Get());
  F->HairSource=Copies.FindRef(Face->HairSource.Get());
  F->RegisterComponent();
  Note(FString::Printf(TEXT("copy refresh=%d source=%d parts=%d tick=%d"),F->Refresh(),F->HasHairSource(),F->HairParts.Num(),F->IsComponentTickEnabled()));
  Crowd.Add(F);
 }
 if(auto* Camera=Cast<ACameraActor>(World->GetFirstPlayerController()->GetViewTarget()))
  if(!StressCount)Camera->AddActorWorldOffset(FVector(105,90,0));
 if(StressCount){SetupStress(World);return;}
 Note(FString::Printf(TEXT("crowd=%d shared poses"),Crowd.Num()));
}
static int QualityIndex=-1;
static void QualityTick(){
 static int FramesInTier=0;
 static uint64 StartCount=0;
 const int Sequence[]={0,1,2,3,2};
 if(QualityIndex>=5)return;
 const int Tier=Sequence[QualityIndex];
 if(!FramesInTier)FX->SetVRLQuality(EVRLQuality(Tier));
 ++FramesInTier;
 if(FramesInTier==32)StartCount=Face->GetHairCaptureCount();
 if(FramesInTier<128)return;
 UTexture* Mask=nullptr;
 if(auto* M=Face->Target->GetMaterial(Face->HairSlot))
  M->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeLive")),Mask);
 auto* RT=Cast<UTextureRenderTarget2D>(Mask);
 const int Counts=int(Face->GetHairCaptureCount()-StartCount);
 const int Expected[]={6,8,12,96};
 const bool Ok=RT && RT->SizeX==(128<<Tier) && RT->SizeY==RT->SizeX &&
  Face->IsCapturingHair() && Counts==Expected[Tier] &&
  FX->bContactShadow && FX->bStylizedBloom && (FX->ContactPass!=nullptr)==(Tier>=2) && FX->HasBloomPasses()==(Tier>0);
 Note(FString::Printf(TEXT("quality=%d pixels=%d captures=%d contact=%d bloom=%d ok=%d"),Tier,RT?RT->SizeX:0,Counts,(FX->ContactPass!=nullptr),FX->HasBloomPasses(),Ok));
 FramesInTier=0;
 if(!Ok || ++QualityIndex==5){
  QualityIndex=5;
  Note(Ok?TEXT("DONE"):TEXT("FAIL quality"));
  Slots.Reset();RequestEngineExit(TEXT("Quality check complete"));
 }
}
static void CrowdTick(){
 static int TickIndex=0,Block=0;
 static uint64 Previous=0;
 static double LastTime=0;
 static FString Results;
 if(Block>=8)return;
 auto* Idle=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VRL.IdleHairFrames"));
 auto* Hidden=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VRL.OffscreenHairFrames"));
 const bool Optimized=Block%4==1 || Block%4==2;
 if(TickIndex==0){
  Idle->Set(Optimized?8:4,ECVF_SetByCode);
  Hidden->Set(Optimized?24:0,ECVF_SetByCode);
 }
 int Active=0,Ready=0;
 uint64 Count=0;
 for(auto* F:Crowd){
  if(F->IsCapturingHair())++Active;
  if(F->Target && F->Target->GetSceneProxy())++Ready;
  Count+=F->GetHairCaptureCount();
 }
 const double Now=FPlatformTime::Seconds();
 if(TickIndex==160 && (Ready!=4 || Active!=4)){
  for(auto* F:Crowd){
   auto* M=F->Target.Get();auto* Mat=M->GetMaterial(F->HairSlot);
   float E=-1,S=-1;UTexture* T=nullptr;
   Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeEnabled")),E);
   Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FringeStrength")),S);
   Mat->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FringeLive")),T);
   Note(FString::Printf(TEXT("live=%d n=%llu refresh=%d src=%d visible=%d E=%f S=%f mask=%d mat=%s"),F->IsCapturingHair(),(unsigned long long)F->GetHairCaptureCount(),F->Refresh(),F->HasHairSource(),M->IsVisible(),E,S,T==F->EditorMask.Get(),*Mat->GetName()));
  }
  Note(FString::Printf(TEXT("FAIL ready=%d active=%d"),Ready,Active));
  Block=8;RequestEngineExit(TEXT("Incomplete crowd"));return;
 }
 if(TickIndex>=160){
  Results+=FString::Printf(TEXT("%d,%d,%.6f,%.6f,%d,%d\n"),Block,Optimized?1:0,(Now-LastTime)*1000.,FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),int(Count-Previous),Active);
 }
 Previous=Count;LastTime=Now;
 if(++TickIndex==480){
  TickIndex=0;
  if(++Block==8){
   bool Saved=FFileHelper::SaveStringToFile(Results,*(Dir/TEXT("crowd.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
   Note(Saved?TEXT("DONE"):TEXT("FAIL crowd output"));
   Slots.Reset();RequestEngineExit(TEXT("Crowd benchmark complete"));
  }
 }
}
static void Tick(UWorld* World,ELevelTick,float){
 if(!World || !World->IsGameWorld() || !World->GetFirstPlayerController() || !World->GetGameViewport())return;
 static const bool Speech=FParse::Param(FCommandLine::Get(),TEXT("VRLSpeech"));
 if(Speech){SpeechTick(World);return;}
 if(QualityIndex>=0){QualityTick();return;}
 if(StressCount){StressTick();return;}
 if(Crowd.Num()){CrowdTick();return;}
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
  if(!WaitStart){
   WaitStart=FPlatformTime::Seconds();
   if(!Step){
    int PendingPSO=0;
    for(auto& Item:Slots)if(Item.Mesh->IsPSOPrecaching())++PendingPSO;
    Note(FString::Printf(TEXT("pendingPSOSlots=%d"),PendingPSO));
    for(const TCHAR* Name:{TEXT("r.PSOPrecaching"),TEXT("r.PSOPrecache.Components"),TEXT("r.PSOPrecache.DrawnComponentBoostStrategy"),TEXT("r.PSOPrecache.KeepInMemoryUntilUsed"),TEXT("r.PSOPrecache.KeepInMemoryGraphicsMaxNum"),TEXT("r.PSOPrecache.KeepInMemoryComputeMaxNum")})
     if(auto* Var=IConsoleManager::Get().FindConsoleVariable(Name))Note(FString::Printf(TEXT("%s=%d"),Name,Var->GetInt()));
   }
  }
  int Missing=0;
  for(auto& S:Slots)if(!S.Mesh->GetSceneProxy())++Missing;
  if(Missing && FPlatformTime::Seconds()-WaitStart<225){--Frames;return;}
  if(Missing){Note(TEXT("FAIL mesh proxy timeout"));RequestEngineExit(TEXT("Missing proxy"));return;}
  static int Stable=0;
  if(!Stable && !Step)Note(FString::Printf(TEXT("proxySeconds=%.4f"),FPlatformTime::Seconds()-WaitStart));
  ++Stable;
  if(Step==0 && Stable==60){
   const int Left=IStreamingManager::Get().StreamAllResources(30.f);
   Note(FString::Printf(TEXT("streaming=%d"),Left));
  }
  if(Stable<(Step==0?150:10)){--Frames;return;}
  Stable=0;
  Note(FString::Printf(TEXT("ready %s missing=%d wait=%.2f"),Cases[Step],Missing,FPlatformTime::Seconds()-WaitStart));
  WaitStart=0;
  if(!Step && FParse::Param(FCommandLine::Get(),TEXT("VRLQualityTest"))){
   Step=5;Apply();FX->bContactShadow=true;FX->bStylizedBloom=true;
   FX->BloomIntensity=1;FX->ContactStrength=1;QualityIndex=0;return;
  }
  if(!Step && FParse::Value(FCommandLine::Get(),TEXT("VRLStress="),StressCount)){
   if(StressCount<1 || StressCount>20){StressFail(TEXT("invalid count"));return;}
   BeginCrowd(World);return;
  }
  if(!Step && FParse::Param(FCommandLine::Get(),TEXT("VRLCrowd"))){BeginCrowd(World);return;}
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
