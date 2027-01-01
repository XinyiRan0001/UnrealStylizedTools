#if WITH_EDITOR
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "VRLLightingController.h"
#include "Engine/GameViewportClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "VRLInnerOutline.h"
#include "VRLFaceFrame.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
namespace VRLBrowTest {
static void Tick(UWorld* W,ELevelTick,float){
 if(!W || !W->IsGameWorld() || !W->GetGameViewport() || !W->GetFirstPlayerController())return;
 static int Frame=0;
 static const bool FeatureTest=FParse::Param(FCommandLine::Get(),TEXT("VRLFeatureTest"));
 static const bool NoseTest=FParse::Param(FCommandLine::Get(),TEXT("VRLNoseTest"));
 static const bool SideSweep=FParse::Param(FCommandLine::Get(),TEXT("VRLSideSweep"));
 static const float SideAngles[]={-84.f,84.f,-90.f,90.f,-180.f,0.f};
 static UMaterialInstanceDynamic* TestFace=nullptr;
 static UTexture* DefaultSDF=nullptr;
 static const bool EyeTest=FParse::Param(FCommandLine::Get(),TEXT("VRLEyeLightTest"));
 static const TCHAR* Views[]={TEXT("Front"),TEXT("Side"),TEXT("Back"),TEXT("FrontRepeat")};
 static int ViewIndex=0;
 static ADirectionalLight* Sun=nullptr;
 static AVRLInnerOutline* FX=nullptr;
 ++Frame;
 if(Frame==120){
  auto* PC=W->GetFirstPlayerController();
  for(TActorIterator<AActor> It(W);It;++It){
   if(auto* E=Cast<AVRLInnerOutline>(*It))FX=E;
   if(auto* F=It->FindComponentByClass<UVRLFaceFrame>();F && F->Target){
    auto Eyes=(F->Target->GetSocketLocation(F->LeftEye)+F->Target->GetSocketLocation(F->RightEye))*.5;
    auto* Cam=W->SpawnActor<ACameraActor>(Eyes+FVector(FeatureTest?27.:NoseTest?29.:(EyeTest?82.:135.),0,0),FRotator(0,180,0));
    Cam->GetCameraComponent()->SetFieldOfView(58);
    Cam->GetCameraComponent()->bConstrainAspectRatio=false;
    PC->bAutoManageActiveCameraTarget=false;
    PC->SetViewTarget(Cam);
    if(NoseTest){
     for(int I=0;I<F->Target->GetNumMaterials();++I){
      auto* Mat=F->Target->GetMaterial(I);
      UTexture* Map=nullptr;
      if(Mat && Mat->GetTextureParameterValue(FMaterialParameterInfo(TEXT("ProjectedSDF")),Map) && Map){
       TestFace=F->Target->CreateDynamicMaterialInstance(I,Mat);
       auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/VRLStylized/Core/MI_VRLBodySkin"));
       if(Base)Base->GetTextureParameterValue(FMaterialParameterInfo(TEXT("ProjectedSDF")),DefaultSDF);
       UE_LOG(LogTemp,Display,TEXT("Nose comparison %s vs %s"),*GetNameSafe(Map),*GetNameSafe(DefaultSDF));
       break;
      }
     }
    }
   }
   if(It->GetClass()->GetName().Contains(TEXT("VolumetricCloud")))It->SetActorHiddenInGame(true);
  }
  W->GetGameViewport()->EngineShowFlags.SetTemporalAA(false);
  if(EyeTest){
   Sun=UVRLLightingController::FindKey(W);
   if(!Sun){UE_LOG(LogTemp,Error,TEXT("Eye test needs a directional light"));RequestEngineExit(TEXT("Missing light"));return;}
   Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
   UVRLLightingController::AddToKey(Sun);
  }
  UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 X,int32 Y,const TArray<FColor>& Pixels){
   TArray64<uint8> PNG;
   FImageUtils::PNGCompressImageArray(X,Y,Pixels,PNG);
   if(FeatureTest){
    FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/(Frame<450?TEXT("FeatureOn.png"):TEXT("FeatureOff.png"))));
    return;
   }
   if(NoseTest && SideSweep){
    const FString File=FString::Printf(TEXT("FaceYaw%d.png"),int32(SideAngles[ViewIndex]));
    FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/File));
    return;
   }
   if(NoseTest){
    FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/(Frame<450?TEXT("NoseAfter.png"):TEXT("NoseBefore.png"))));
    return;
   }
   if(EyeTest){
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("EyeLighting");
    IFileManager::Get().MakeDirectory(*Dir,true);
    FFileHelper::SaveArrayToFile(PNG,*(Dir/(FString(Views[ViewIndex])+TEXT(".png"))));
    return;
   }
   FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/(FX && FX->bHairTransparency?TEXT("BrowsOn.png"):TEXT("BrowsOff.png"))));
  });
 }
 if(EyeTest){
  if(Frame>=120 && IsValid(Sun)){
   const int Elapsed=Frame-120;
   if(Elapsed==0 || Elapsed==320 || Elapsed==440 || Elapsed==560){
    ViewIndex=Elapsed==0?0:1+(Elapsed-320)/120;
    const float Angle=ViewIndex==3?0.f:90.f*ViewIndex;
    auto* Key=Sun->GetLightComponent();
    Key->SetWorldRotation(FRotator(-15.,180.+Angle,0.));
    if(auto* Rig=Sun->FindComponentByClass<UVRLLightingController>())Rig->Refresh();
    UE_LOG(LogTemp,Display,TEXT("EyeLight %s direction=%s intensity=%.3f"),Views[ViewIndex],*(-Key->GetForwardVector()).ToString(),Key->Intensity);
   }
   if(Elapsed==300 || Elapsed==420 || Elapsed==540 || Elapsed==660)FScreenshotRequest::RequestScreenshot(false);
  }
  if(Frame>800)RequestEngineExit(TEXT("Eye lighting finished"));
  return;
 }
 if(NoseTest){
  if(SideSweep){
   if(Frame==150 || (Frame>=450 && Frame<950 && Frame%100==50)){
    ViewIndex=Frame==150?0:1+(Frame-450)/100;
    for(TActorIterator<ADirectionalLight> It(W);It;++It){
     It->GetLightComponent()->SetMobility(EComponentMobility::Movable);
     It->SetActorRotation(FRotator(-13,SideAngles[ViewIndex],0));
    }
   }
   if(Frame>=425 && Frame%100==25)FScreenshotRequest::RequestScreenshot(false);
   if(Frame>950)RequestEngineExit(TEXT("Face sweep finished"));
   return;
  }
  if(Frame==150){
   for(TActorIterator<ADirectionalLight> It(W);It;++It){
    It->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    It->SetActorRotation(FRotator(-13,-84,0));
   }
  }
  if(Frame==425 || Frame==500)FScreenshotRequest::RequestScreenshot(false);
  if(Frame==450 && TestFace && DefaultSDF)TestFace->SetTextureParameterValue(TEXT("ProjectedSDF"),DefaultSDF);
  if(Frame>525)RequestEngineExit(TEXT("Nose comparison finished"));
  return;
 }
 if(Frame==420 && FX){
  TInlineComponentArray<USceneCaptureComponent2D*> Comps(FX);
  for(auto* C:Comps)if(auto* RT=C->TextureTarget.Get()){
   auto* R=RT->GameThread_GetRenderTargetResource();
   TArray<FFloat16Color> Pixels;
   if(R->ReadFloat16Pixels(Pixels)){
    UE_LOG(LogTemp,Warning,TEXT("VRLBrow %s %d x %d"),*C->GetName(),R->GetSizeXY().X,R->GetSizeXY().Y);
    FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Pixels.GetData(),Pixels.Num()*sizeof(FFloat16Color)),*(FPaths::ProjectSavedDir()/(C->GetName()+TEXT(".bin"))));
   }
  }
 }
 if(Frame==425 || Frame==500)FScreenshotRequest::RequestScreenshot(false);
 if(Frame==450 && FX){FX->bHairTransparency=false;FX->Refresh();}
 if(Frame>525)RequestEngineExit(TEXT("Brow comparison finished"));
}
}
#endif
