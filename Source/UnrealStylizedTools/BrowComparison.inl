#if WITH_EDITOR
#include "Engine/World.h"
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
 static AVRLInnerOutline* FX=nullptr;
 ++Frame;
 if(Frame==120){
  auto* PC=W->GetFirstPlayerController();
  for(TActorIterator<AActor> It(W);It;++It){
   if(auto* E=Cast<AVRLInnerOutline>(*It))FX=E;
   if(auto* F=It->FindComponentByClass<UVRLFaceFrame>();F && F->Target){
    auto Eyes=(F->Target->GetSocketLocation(F->LeftEye)+F->Target->GetSocketLocation(F->RightEye))*.5;
    auto* Cam=W->SpawnActor<ACameraActor>(Eyes+FVector(135,0,0),FRotator(0,180,0));
    Cam->GetCameraComponent()->SetFieldOfView(58);
    Cam->GetCameraComponent()->bConstrainAspectRatio=false;
    PC->bAutoManageActiveCameraTarget=false;
    PC->SetViewTarget(Cam);
   }
   if(It->GetClass()->GetName().Contains(TEXT("VolumetricCloud")))It->SetActorHiddenInGame(true);
  }
  W->GetGameViewport()->EngineShowFlags.SetTemporalAA(false);
  UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 X,int32 Y,const TArray<FColor>& Pixels){
   TArray64<uint8> PNG;
   FImageUtils::PNGCompressImageArray(X,Y,Pixels,PNG);
   FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/(FX && FX->bHairTransparency?TEXT("BrowsOn.png"):TEXT("BrowsOff.png"))));
  });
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
