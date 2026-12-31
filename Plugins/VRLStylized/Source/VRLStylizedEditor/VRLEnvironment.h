#pragma once
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SExpandableArea.h"

namespace VRL
{
class SEnvironment : public SCompoundWidget
{
    using Volume=APostProcessVolume;
    const FName Tag=TEXT("VRL.Environment.v1");
    mutable TWeakObjectPtr<Volume> Cached;
    TUniquePtr<FScopedTransaction> Drag;
    FString Message;

    Volume* Find() const
    {
        if (!GEditor) return nullptr;
        auto* W=GEditor->GetEditorWorldContext().World();
        if (!W) return nullptr;
        if (Cached.IsValid() && Cached->GetWorld()==W && Cached->ActorHasTag(Tag)) return Cached.Get();
        for (TActorIterator<Volume> It(W);It;++It)
            if (It->ActorHasTag(Tag)) { Cached=*It; return *It; }
        return nullptr;
    }
    static void Refresh(Volume* V)
    {
        V->MarkPackageDirty();
        GEditor->RedrawLevelEditingViewports();
    }
    static bool IsNeutral(const FWeightedBlendable& B)
    {
        return B.Object && B.Object->GetPathName()==TEXT("/VRLStylized/Core/M_VRLNeutral.M_VRLNeutral");
    }
    static void Preset(Volume* V)
    {
        auto& P=V->Settings;
        P.bOverride_AutoExposureMethod=true;
        P.AutoExposureMethod=AEM_Manual;
        P.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        P.AutoExposureApplyPhysicalCameraExposure=false;
        P.bOverride_AutoExposureBias=true;
        P.AutoExposureBias=1.25f;
        P.bOverride_AutoExposureBiasCurve=true;
        P.AutoExposureBiasCurve=nullptr;
        P.bOverride_ExpandGamut=true;
        P.ExpandGamut=0;
        P.bOverride_BlueCorrection=true;
        P.BlueCorrection=0;
        P.bOverride_ToneCurveAmount=true;
        P.WeightedBlendables.Array.RemoveAll(IsNeutral);
        auto* Neutral=LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLNeutral.M_VRLNeutral"));
        if(Neutral) P.WeightedBlendables.Array.Emplace(1.f,Neutral);
        P.ToneCurveAmount=Neutral?0.f:.25f;
        P.bOverride_BloomIntensity=true;
        P.BloomIntensity=0.1f;
        P.bOverride_BloomThreshold=true;
        P.BloomThreshold=1;
        P.bOverride_ColorSaturation=true;
        P.ColorSaturation=FVector4(1,1,1,1);
        P.bOverride_ColorContrast=true;
        P.ColorContrast=FVector4(1,1,1,1);
    }
    void Activate(bool Reset)
    {
        UWorld* W=GEditor->GetEditorWorldContext().World();
        if (!W || W->WorldType!=EWorldType::Editor || GEditor->PlayWorld) return;
        FScopedTransaction Tx(FText::FromString(TEXT("Enable VRL Environment")));
        Volume* V=Find();
        bool New=!V;
        if (New)
        {
            W->GetCurrentLevel()->Modify();
            FActorSpawnParameters Args;
            Args.OverrideLevel=W->GetCurrentLevel();
            Args.ObjectFlags|=RF_Transactional;
            V=W->SpawnActor<Volume>(Volume::StaticClass(),FTransform::Identity,Args);
            if (!V) {Message=TEXT("Unable to create volume.");return;}
            V->SetActorLabel(TEXT("VRL Stylized Environment"));
            V->Tags.Add(Tag);
            V->SetIsSpatiallyLoaded(false);
            Cached=V;
        }
        V->Modify();
        V->bUnbound=true;
        V->bEnabled=true;
        V->Priority=10000;
        V->BlendWeight=1;
        if (New || Reset) Preset(V);
        V->PostEditChange();
        Refresh(V);
        Message.Empty();
    }
    bool Active() const {auto* V=Find(); return V && V->bEnabled && !GEditor->PlayWorld;}
    static bool IsBackdrop(const FWeightedBlendable& B)
    {
        return B.Object && B.Object->GetPathName()==TEXT("/VRLStylized/Core/M_VRLStudioBackground.M_VRLStudioBackground");
    }
    void Edit(TFunctionRef<void(FPostProcessSettings&)> Fn)
    {
        if (!Active()) return;
        auto* V=Find();
        FScopedTransaction Tx(FText::FromString(TEXT("Adjust VRL Environment")),!Drag.IsValid());
        V->Modify();
        Fn(V->Settings);
        Refresh(V);
    }
    void Background(bool Enable)
    {
        auto* M=Enable?LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLStudioBackground.M_VRLStudioBackground")):nullptr;
        if (Enable && !M) {Message=TEXT("Run build_background.py first.");return;}
        Edit([M](FPostProcessSettings& P){
            P.WeightedBlendables.Array.RemoveAll(IsBackdrop);
            if (M) P.WeightedBlendables.Array.Add(FWeightedBlendable(1.f,M));
        });
        Message.Empty();
    }
    void Restore()
    {
        if (!Active()) return;
        FScopedTransaction Tx(FText::FromString(TEXT("Restore Environment")));
        auto* V=Find();
        V->Modify();
        V->bEnabled=false;
        Refresh(V);
        Message.Empty();
    }

public:
    SLATE_BEGIN_ARGS(SEnvironment) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        auto Box=SNew(SVerticalBox);
        auto Text=[](const TCHAR* S){return FText::FromString(S);};
        ChildSlot[SNew(SExpandableArea).InitiallyCollapsed(false)
            .HeaderContent()[SNew(STextBlock).Text(Text(TEXT("Rendering Environment"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",12))]
            .BodyContent()[Box]];
        Box->AddSlot().AutoHeight().Padding(2,4)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this](){
            if (!Message.IsEmpty()) return FText::FromString(Message);
            if(Active() && Find()->Settings.WeightedBlendables.Array.ContainsByPredicate(IsNeutral))
                return FText::FromString(TEXT("Entire level. Use Game Settings and enable post processing. Film Curve 0 uses Neutral. Set it to 1 for Unreal Film."));
            return FText::FromString(Active()?TEXT("Active | Entire level. Use Game Settings in the viewport."):TEXT("Off | Creates one level-wide post process volume. Save the level to keep it."));
        })];
        auto Button=[Box,Text](const TCHAR* Label,TFunction<void()> Fn){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SButton).Text(Text(Label)).HAlign(HAlign_Center)
            .OnClicked_Lambda([Fn](){Fn();return FReply::Handled();})];
        };
        Button(TEXT("Create / Enable Stylized Environment"),[this](){Activate(false);});
        Button(TEXT("Unity Style Preset"),[this](){Activate(true);});
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SCheckBox).IsEnabled(this,&SEnvironment::Active)
            .IsChecked_Lambda([this](){auto* V=Find();return V && V->Settings.bOverride_AutoExposureMethod && V->Settings.AutoExposureMethod==AEM_Manual ? ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Edit([State](FPostProcessSettings& P){
                P.bOverride_AutoExposureMethod=P.bOverride_AutoExposureApplyPhysicalCameraExposure=P.bOverride_AutoExposureBiasCurve=State==ECheckBoxState::Checked;
                P.AutoExposureMethod=AEM_Manual;
            });})[SNew(STextBlock).Text(Text(TEXT("Fixed Exposure")))]];
        auto Field=[this,Box,Text](const TCHAR* Label,float Low,float High,auto Get,auto Set){
            Box->AddSlot().AutoHeight().Padding(2)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().VAlign(VAlign_Center)[SNew(STextBlock).Text(Text(Label))]
            +SHorizontalBox::Slot()[SNew(SSpinBox<float>).MinValue(Low).MaxValue(High).Delta(0.01f)
                .IsEnabled(this,&SEnvironment::Active)
                .Value_Lambda([this,Get](){auto* V=Find();return V?float(Get(V->Settings)):0.f;})
                .OnBeginSliderMovement_Lambda([this](){Drag=MakeUnique<FScopedTransaction>(FText::FromString(TEXT("Tune Environment")));})
                .OnEndSliderMovement_Lambda([this](float){Drag.Reset();})
                .OnValueChanged_Lambda([this,Set,Get](float X){
                    if (Active() && !FMath::IsNearlyEqual(float(Get(Find()->Settings)),X))
                        Edit([Set,X](FPostProcessSettings& P){Set(P,X);});
                })]];
        };
        Field(TEXT("Exposure Comp. (EV)"),-8,8,[](const FPostProcessSettings& P){return P.AutoExposureBias;},[](FPostProcessSettings& P,float X){P.AutoExposureBias=X;});
        Field(TEXT("Unreal Film Curve"),0,1,[](const FPostProcessSettings& P){return P.ToneCurveAmount;},[](FPostProcessSettings& P,float X){P.ToneCurveAmount=X;
            for(auto& Entry:P.WeightedBlendables.Array)
                if(IsNeutral(Entry))Entry.Weight=1.f-X;});
        Field(TEXT("Bloom Intensity"),0,2,[](const FPostProcessSettings& P){return P.BloomIntensity;},[](FPostProcessSettings& P,float X){P.BloomIntensity=X;});
        Field(TEXT("Saturation"),0,2,[](const FPostProcessSettings& P){return P.ColorSaturation.W;},[](FPostProcessSettings& P,float X){P.ColorSaturation.W=X;});
        Field(TEXT("Contrast"),0,2,[](const FPostProcessSettings& P){return P.ColorContrast.W;},[](FPostProcessSettings& P,float X){P.ColorContrast.W=X;});
        Box->AddSlot().AutoHeight().Padding(2)[SNew(SCheckBox).IsEnabled(this,&SEnvironment::Active)
            .IsChecked_Lambda([this](){auto* V=Find();return V && V->Settings.WeightedBlendables.Array.ContainsByPredicate(IsBackdrop)?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){Background(State==ECheckBoxState::Checked);})
            [SNew(STextBlock).Text(Text(TEXT("Studio Background (beyond 5 m)")))]];
        Button(TEXT("Restore Environment"),[this](){Restore();});
        if (FParse::Param(FCommandLine::Get(),TEXT("VRLEnvironmentTest")) && !Find())
        {
            Activate(true);
            auto* V=Find();
            if (!V || !Active() || !V->bUnbound || V->Settings.AutoExposureMethod!=AEM_Manual) return;
            Background(true);
            if (!V->Settings.WeightedBlendables.Array.ContainsByPredicate(IsBackdrop)) return;
            Edit([](FPostProcessSettings& P){P.AutoExposureBias=-1.25f;});
            Restore();
            if (Active()) return;
            Activate(false);
            if (Find()!=V || V->Settings.AutoExposureBias!=-1.25f) return;
            Background(false);
            Restore();
            if (!Active() && !V->Settings.WeightedBlendables.Array.ContainsByPredicate(IsBackdrop) && V->Settings.WeightedBlendables.Array.ContainsByPredicate(IsNeutral)) UE_LOG(LogTemp,Display,TEXT("VRLE lifecycle PASS"));
        }
    }
};
}

