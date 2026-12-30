#pragma once
#include "CoreMinimal.h"
#include "Engine/AssetUserData.h"
#include "VRLMaterialBackup.generated.h"

class UMaterialInterface;
USTRUCT()
struct FVRLSavedSlot
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UMaterialInterface> Original=nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> Applied=nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> Outline=nullptr;
    UPROPERTY() FName SlotName;
    UPROPERTY() bool Inherited=false;
};

// Editor-only, instanced on the scene component, never on the shared mesh asset.
UCLASS()
class VRLSTYLIZEDRUNTIME_API UVRLMaterialBackup : public UAssetUserData
{
    GENERATED_BODY()
public:
    virtual bool IsEditorOnly() const override {return true;}
#if WITH_EDITORONLY_DATA
    UPROPERTY() TMap<int32,FVRLSavedSlot> Slots;
#endif
};
