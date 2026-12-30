#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VRLStylePresets.generated.h"

class UTexture;
USTRUCT()
struct FVRLStyleEntry
{
    GENERATED_BODY()
    UPROPERTY() FString Label;
    UPROPERTY() FString SourcePath;
    UPROPERTY() FName Role=TEXT("Other");
    UPROPERTY() TMap<FName,float> Scalars;
    UPROPERTY() TMap<FName,FLinearColor> Colors;
    UPROPERTY() TMap<FName,TSoftObjectPtr<UTexture>> Maps;
};

UCLASS()
class VRLSTYLIZEDRUNTIME_API UVRLMaterialPreset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY() FVRLStyleEntry Style;
};

UCLASS()
class VRLSTYLIZEDRUNTIME_API UVRLCharacterPreset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY() TArray<FVRLStyleEntry> Entries;
    UPROPERTY() bool HasLight=false;
    UPROPERTY() FRotator KeyRotation=FRotator::ZeroRotator;
    UPROPERTY() FColor KeyColor=FColor::White;
    UPROPERTY() float KeyPower=1;
    UPROPERTY() float KeyShadow=1;
    UPROPERTY() TMap<FName,FString> Rig;
    UPROPERTY() TMap<FName,FString> Effects;
};
