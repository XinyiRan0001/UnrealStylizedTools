struct FVRLStyles
{
    static bool Editable(UMaterialInstanceConstant* M){
        if(!IsToonSurface(M) || !M->IsAsset())return false;
        auto P=M->GetPathName();
        return P!=TEXT("/VRLStylized/Core/MI_VRLBodySkin.MI_VRLBodySkin") && P!=TEXT("/VRLStylized/Core/MI_VRLToon.MI_VRLToon") && P!=TEXT("/VRLStylized/Core/MI_VRLToon_Auto.MI_VRLToon_Auto");
    }
    static float Value(UMaterialInstanceConstant* M,FName Key){
        float V=0;M->GetScalarParameterValue(FMaterialParameterInfo(Key),V);return V;
    }
    static FName Guess(UMaterialInstanceConstant* M,const FString& Owner){
        if(Value(M,TEXT("HairEnabled"))>.5f)return TEXT("Hair");
        if(Value(M,TEXT("ClothEnabled"))>.5f)return TEXT("Cloth");
        if(Value(M,TEXT("FaceWeight"))>.5f && M->GetMaterial()->GetName()==TEXT("M_VRLBodySkin"))return TEXT("Face");
        if(Value(M,TEXT("SkinAmount"))>.5f)return TEXT("Skin");
        for(auto S:{M->GetName(),Owner}){
            if(S.Contains(TEXT("hair")) || S.Contains(TEXT("bang")) || S.Contains(TEXT("fringe")) || S.Contains(TEXT("\u9aea")) || S.Contains(TEXT("\u53d1")))return TEXT("Hair");
            if(S.Contains(TEXT("eye")) || S.Contains(TEXT("iris")) || S.Contains(TEXT("pupil")) || S.Contains(TEXT("brow")) || S.Contains(TEXT("lash")) || S.Contains(TEXT("\u773c")) || S.Contains(TEXT("\u7709")))return TEXT("Eye");
            if(S.Contains(TEXT("head")) || S.Contains(TEXT("face")) || S.Contains(TEXT("\u8138")) || S.Contains(TEXT("\u9854")))return TEXT("Face");
            if(S.Contains(TEXT("body")) || S.Contains(TEXT("skin")) || S.Contains(TEXT("\u808c")) || S.Contains(TEXT("\u76ae\u80a4")))return TEXT("Skin");
            if(S.Contains(TEXT("cloth")) || S.Contains(TEXT("dress")) || S.Contains(TEXT("pants")) || S.Contains(TEXT("shirt")) || S.Contains(TEXT("coat")) || S.Contains(TEXT("skirt")) || S.Contains(TEXT("fabric")) || S.Contains(TEXT("\u8863")) || S.Contains(TEXT("\u88d9")))return TEXT("Cloth");
        }
        return TEXT("Other");
    }
    static int Match(const UVRLCharacterPreset* P,UMaterialInstanceConstant* M,FName Role){
        if(!P || !M)return -1;
        int Named=0,Total=0,ByName=-1,ByRole=-1;
        for(int I=0;I<P->Entries.Num();I++){
            const auto& E=P->Entries[I];
            if(E.Role!=Role)continue;
            if(E.SourcePath==M->GetPathName())return I;
            Total++;ByRole=I;
            if(E.Label.Equals(M->GetName(),ESearchCase::IgnoreCase)){Named++;ByName=I;}
        }
        return Named==1?ByName:(Role!=TEXT("Other") && Total==1?ByRole:-1);
    }
    static void Transfer(FVRLStyleEntry& E,UMaterialInstanceConstant* M,bool Save,bool Character,UMaterialInstanceConstant* Line=nullptr){
        const bool Hair=Save?Value(M,TEXT("HairEnabled"))>.5f:E.Scalars.FindRef(TEXT("HairEnabled"))>.5f && (Character || Value(M,TEXT("HairEnabled"))>.5f);
        if(Save){E.Label=M->GetName();E.SourcePath=M->GetPathName();}
        else M->Modify();
        auto Scalar=[&](UMaterialInstanceConstant* D,FName K){
            float V;
            if(!D->GetScalarParameterValue(FMaterialParameterInfo(K),V))return;
            if(Save)E.Scalars.Add(K,V);
            else if(auto* X=E.Scalars.Find(K))D->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(K),*X);
        };
        auto Color=[&](UMaterialInstanceConstant* D,FName K){
            FLinearColor V;
            if(!D->GetVectorParameterValue(FMaterialParameterInfo(K),V))return;
            if(Save)E.Colors.Add(K,V);
            else if(auto* X=E.Colors.Find(K))D->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(K),*X);
        };
        static const TCHAR* Params[]={
            TEXT("MaterialStyle"),TEXT("CelStrength"),TEXT("TextureSimplify"),TEXT("ColorSteps"),TEXT("ColorSaturation"),
            TEXT("AmbientStrength"),TEXT("SpecularStrength"),TEXT("SpecularPower"),TEXT("Threshold"),TEXT("Softness"),
            TEXT("RimStrength"),TEXT("RimPower"),TEXT("LineWidth"),TEXT("LineFeather"),TEXT("LineOpacity"),TEXT("RampPivot"),
            TEXT("RampStart"),TEXT("RampAssigned"),TEXT("RampStrength"),TEXT("FringeBlend"),TEXT("FringeProtection"),
            TEXT("BodyShading"),TEXT("BodySoftness"),TEXT("SkinAmount"),TEXT("SkinMode"),TEXT("ShadowOverride"),TEXT("ShadowSteps"),TEXT("Scatter"),TEXT("SkinWidth"),TEXT("Transmission"),
            TEXT("ClothEnabled"),TEXT("ClothGloss"),TEXT("ClothSheen"),TEXT("ClothRoughness"),TEXT("ClothStretch"),TEXT("ClothAngle"),
            TEXT("StylizedSpecular"),TEXT("SpecIntensity"),TEXT("SpecSize"),TEXT("SpecFeather"),
            TEXT("GlowEnabled"),TEXT("GlowPower"),TEXT("GlowContribution"),TEXT("MatCapEnabled"),TEXT("MatCapBlend"),TEXT("MatCapRotation"),TEXT("MatCapIntensity")};
        for(auto K:Params)Scalar(M,K);
        for(auto K:{TEXT("ShadowTint"),TEXT("CoolColor"),TEXT("WarmColor"),TEXT("LightGrade"),TEXT("DarkGrade"),TEXT("RimColor"),TEXT("LineColor"),
                TEXT("Warmth"),TEXT("ArtLight"),TEXT("ArtShadow"),TEXT("ClothTint"),TEXT("SpecTint"),TEXT("GlowColor"),TEXT("MatCapTint")})Color(M,K);
        if(Save || Character)Scalar(M,TEXT("HairEnabled"));
        if(Hair){
            for(auto K:{TEXT("HairStrength"),TEXT("HairWidth"),TEXT("HairSoftness"),TEXT("HairPosition"),TEXT("HairBreakup"),TEXT("HairSecondary"),
                TEXT("HairSecondaryOffset"),TEXT("HairRing"),TEXT("HairRingHeight"),TEXT("HairRingWidth"),TEXT("HairRingSoftness"),TEXT("HairRingFollow")})Scalar(M,K);
            for(auto K:{TEXT("HairColor"),TEXT("HairSecondaryColor"),TEXT("HairRingColor")})Color(M,K);
        }
        for(FName K:{FName(TEXT("RampMap")),FName(TEXT("MatCapMap"))}){
            UTexture* Map=nullptr;
            if(!M->GetTextureParameterValue(FMaterialParameterInfo(K),Map))continue;
            if(Save){if(Map && Map->IsAsset())E.Maps.Add(K,TSoftObjectPtr<UTexture>(Map));}
            else if(auto* Ref=E.Maps.Find(K))if(auto* Tex=Ref->LoadSynchronous())M->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(K),Tex);
        }
        if(Line && (Save || E.Scalars.Contains(TEXT("OutlineWidth")))){
            if(!Save)Line->Modify();
            Scalar(Line,TEXT("DeformationInfluence"));Scalar(Line,TEXT("OutlineMinWidth"));Scalar(Line,TEXT("OutlineMaxWidth"));Scalar(Line,TEXT("OutlineWidth"));Scalar(Line,TEXT("OutlineOpacity"));Color(Line,TEXT("OutlineColor"));
            if(!Save)Line->PostEditChange();
        }
        if(!Save)M->PostEditChange();
    }
    static FVRLStyleEntry Graphic(){
        FVRLStyleEntry E;
        E.Scalars={{TEXT("OutlineWidth"),1.25f},{TEXT("MaterialStyle"),0},{TEXT("CelStrength"),1},{TEXT("TextureSimplify"),.55f},
            {TEXT("ColorSteps"),6},{TEXT("ColorSaturation"),1.15f},{TEXT("Softness"),.015f},{TEXT("Threshold"),.35f},
            {TEXT("AmbientStrength"),.15f},{TEXT("SpecularStrength"),.12f},{TEXT("RimStrength"),.2f}};
        E.Colors.Add(TEXT("ShadowTint"),FLinearColor(.38f,.3f,.52f));
        return E;
    }
    // Restrict reflection to editable appearance fields declared on these two types.
    static void Settings(UObject* Obj,UClass* Type,TMap<FName,FString>& Fields,bool Save){
        if(!Obj)return;
        if(!Save)Obj->Modify();
        for(TFieldIterator<FProperty> It(Type,EFieldIterationFlags::None);It;++It){
            FProperty* P=*It;
            FName K=P->GetFName();
            if(!P->HasAnyPropertyFlags(CPF_Edit) || K==TEXT("DebugView") || K==TEXT("CharacterLayers") || K.ToString().StartsWith(TEXT("Key")))continue;
            auto* Struct=CastField<FStructProperty>(P);
            if(!CastField<FFloatProperty>(P) && !CastField<FIntProperty>(P) && !CastField<FBoolProperty>(P) && !CastField<FEnumProperty>(P)
                && !(Struct && Struct->Struct==TBaseStructure<FLinearColor>::Get()))continue;
            if(Save){
                FString Text;P->ExportText_InContainer(0,Text,Obj,nullptr,Obj,PPF_None);Fields.Add(K,Text);
            }else if(auto* Text=Fields.Find(K))P->ImportText_InContainer(**Text,Obj,Obj,PPF_None);
        }
    }
    static void Scene(UVRLCharacterPreset* Data,ADirectionalLight* Key,AVRLInnerOutline* FX,bool Save){
        if(Key && (Save || Data->HasLight)){
            auto* C=Key->FindComponentByClass<UDirectionalLightComponent>();if(!C)return;
            if(Save){
                Data->HasLight=true;Data->KeyRotation=C->GetComponentRotation();
                Data->KeyPower=C->Intensity;Data->KeyColor=C->LightColor;Data->KeyShadow=C->ShadowAmount;
            }else{
                Key->Modify();C->Modify();C->SetWorldRotation(Data->KeyRotation);
                C->Intensity=Data->KeyPower;C->LightColor=Data->KeyColor;C->ShadowAmount=Data->KeyShadow;C->MarkRenderStateDirty();
            }
            if(auto* Rig=Key->FindComponentByClass<UVRLLightingController>()){
                Settings(Rig,UVRLLightingController::StaticClass(),Data->Rig,Save);
                if(!Save)Rig->Refresh();
            }
        }
        if(FX && (Save || !Data->Effects.IsEmpty())){
            Settings(FX,AVRLInnerOutline::StaticClass(),Data->Effects,Save);
            if(!Save)FX->Refresh();
        }
    }
};

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLStylesTest,"VRL.Editor.Presets",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLStylesTest::RunTest(const FString&){
    auto* Template=LoadObject<UMaterialInstanceConstant>(nullptr,TEXT("/VRLStylized/Core/MI_VRLBodySkin.MI_VRLBodySkin"));
    if(!Template)return false;
    auto Make=[&](){
        auto* M=DuplicateObject<UMaterialInstanceConstant>(Template,GetTransientPackage(),MakeUniqueObjectName(GetTransientPackage(),Template->GetClass(),TEXT("PresetTest")));
        M->ClearFlags(RF_Public|RF_Standalone);M->SetFlags(RF_Transient);return M;
    };
    auto* A=Make();auto* B=Make();
    A->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("RimStrength")),.612f);
    A->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("HairEnabled")),1);
    B->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("HairEnabled")),0);
    B->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SocketAV")),.63f);
    FLinearColor Tint(.32f,.15f,.72f,.45f);
    B->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseTint")),Tint);
    auto* P=NewObject<UVRLCharacterPreset>();FVRLStyleEntry E;E.Role=TEXT("Hair");
    FVRLStyles::Transfer(E,A,true,true);P->Entries.Add(E);
    TestEqual(TEXT("Unique role"),FVRLStyles::Match(P,B,TEXT("Hair")),0);
    P->Entries.Add(E);
    TestEqual(TEXT("Ambiguous skipped"),FVRLStyles::Match(P,B,TEXT("Hair")),-1);
    P->Entries[1].Label=B->GetName();
    TestEqual(TEXT("Name match"),FVRLStyles::Match(P,B,TEXT("Hair")),1);
    TestEqual(TEXT("Exact path"),FVRLStyles::Match(P,A,TEXT("Hair")),0);
    FVRLStyles::Transfer(E,B,false,false);
    TestEqual(TEXT("Material keeps hair flag"),FVRLStyles::Value(B,TEXT("HairEnabled")),0.f);
    FVRLStyles::Transfer(E,B,false,true);
    TestEqual(TEXT("Character transfers hair"),FVRLStyles::Value(B,TEXT("HairEnabled")),1.f);
    TestEqual(TEXT("Rim"),FVRLStyles::Value(B,TEXT("RimStrength")),.612f);
    TestEqual(TEXT("Socket preserved"),FVRLStyles::Value(B,TEXT("SocketAV")),.63f);
    FLinearColor Out;
    TestTrue(TEXT("Base tint and alpha preserved"),B->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseTint")),Out) && Out==Tint);
    TestFalse(TEXT("No model maps"),E.Maps.Contains(TEXT("Albedo")) || E.Maps.Contains(TEXT("ProjectedSDF")));
    FVRLStyles::Settings(GetMutableDefault<AVRLInnerOutline>(),AVRLInnerOutline::StaticClass(),P->Effects,true);
    TestTrue(TEXT("Portable effects"),P->Effects.Contains(TEXT("GradeStrength")) && !P->Effects.Contains(TEXT("CharacterLayers")) && !P->Effects.Contains(TEXT("DebugView")));
    auto* Rig=NewObject<UVRLLightingController>();
    Rig->FillIntensity=.63f;
    FVRLStyles::Settings(Rig,UVRLLightingController::StaticClass(),P->Rig,true);
    Rig->FillIntensity=0;
    FVRLStyles::Settings(Rig,UVRLLightingController::StaticClass(),P->Rig,false);
    TestTrue(TEXT("Rig round trip"),FMath::IsNearlyEqual(Rig->FillIntensity,.63f) && !P->Rig.Contains(TEXT("OriginalPower")));
    return true;
}
#endif
