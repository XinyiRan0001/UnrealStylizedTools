#pragma once
#include "CoreMinimal.h"
#include "Engine/AssetUserData.h"
#include "VRLToonRamp.generated.h"

UENUM()
enum class EVRLRampEdge : uint8 { Linear, Smooth, Hard };

USTRUCT()
struct VRLSTYLIZEDRUNTIME_API FVRLRampStop
{
    GENERATED_BODY()
    // Unity interpolates display RGB, then samples the baked texture as sRGB.
    UPROPERTY() FLinearColor RGB=FLinearColor::White;
    UPROPERTY() float Position=0;
    UPROPERTY() float Width=1;
    UPROPERTY() EVRLRampEdge Edge=EVRLRampEdge::Linear;
    FVRLRampStop()=default;
    FVRLRampStop(float X,FLinearColor C,EVRLRampEdge E=EVRLRampEdge::Linear):RGB(C),Position(X),Edge(E){}
};

UCLASS()
class VRLSTYLIZEDRUNTIME_API UVRLToonRamp : public UAssetUserData
{
    GENERATED_BODY()
public:
    static constexpr float Step=1.f/511;
    UPROPERTY() TArray<FVRLRampStop> Stops;
#if WITH_EDITOR
    void Init(const UVRLToonRamp* Source=nullptr);
    FLinearColor Sample(float U) const;
    int32 Insert(float U);
    void Bake();
    virtual void PostEditUndo() override;
#endif
};
