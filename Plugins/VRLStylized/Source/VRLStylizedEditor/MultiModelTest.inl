#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLMultiModelTest,"VRL.Editor.MultiModel",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLMultiModelTest::RunTest(const FString&)
{
    auto Find=[](TArray<FName> N,FName R){return UVRLFaceFrame::FindAnchor(N,R);};
    TestEqual(TEXT("Namespace"),Find({TEXT("mixamorig:Head")},TEXT("Head")),FName(TEXT("mixamorig:Head")));
    TestEqual(TEXT("VRM"),Find({TEXT("J_Adj_L_Eyelid"),TEXT("J_Bip_L_Eye")},TEXT("LeftEye")),FName(TEXT("J_Bip_L_Eye")));
    TestEqual(TEXT("Mirrored suffix"),Find({TEXT("eye.R")},TEXT("RightEye")),FName(TEXT("eye.R")));
    TestEqual(TEXT("MMD"),Find({TEXT("\u5de6\u76ee")},TEXT("LeftEye")),FName(TEXT("\u5de6\u76ee")));
    TestTrue(TEXT("Ambiguous rig"),Find({TEXT("a:head"),TEXT("b:head")},TEXT("Head")).IsNone());
    TestTrue(TEXT("Eyelids excluded"),Find({TEXT("eyelid_l"),TEXT("eye_ctrl_l")},TEXT("LeftEye")).IsNone());
    TestEqual(TEXT("Parameter separators"),FVRLBaseInput::Key(TEXT("Base_Color-Texture")),FString(TEXT("basecolortexture")));
    if(!FParse::Param(FCommandLine::Get(),TEXT("VRLTemplateTest")))return true;
    const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::EngineDir()/TEXT("../Templates/TemplateResources/High/Characters/Content/"));
    if(!FPaths::DirectoryExists(Dir) || FPaths::DirectoryExists(FPaths::ProjectContentDir()/TEXT("Characters"))){
        AddError(TEXT("Use the installed High Characters template and an unused /Game/Characters path."));return false;
    }
    FPackageName::RegisterMountPoint(TEXT("/Game/Characters/"),Dir);
    for(const TCHAR* Name:{TEXT("SKM_Manny_Simple"),TEXT("SKM_Quinn_Simple")}){
        const FString Object=FString::Printf(TEXT("/Game/Characters/Mannequins/Meshes/%s.%s"),Name,Name);
        auto* Asset=LoadObject<USkeletalMesh>(nullptr,*Object);
        if(!TestNotNull(Name,Asset))continue;
        auto* P=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        P->SetSkeletalMesh(Asset);
        auto Names=UVRLFaceFrame::AnchorNames(P);
        auto Head=UVRLFaceFrame::FindAnchor(Names,TEXT("Head"));
        TestFalse(TEXT("Head found"),Head.IsNone());
        int Converted=0;
        for(int I=0;I<P->GetNumMaterials();++I){
            auto* Src=P->GetMaterial(I);
            FVRLBaseInput Base;
            if(!Base.Read(Src) || !Base.Image)continue;
            FString Reason;
            auto* Copy=FVRLBatch::Convert(Src,true,false,Reason);
            if(!TestNotNull(Reason,Copy))continue;
            UTexture* Image=nullptr;
            TestTrue(TEXT("Albedo preserved"),Copy->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Albedo")),Image) && Image==Base.Image);
            TestTrue(TEXT("Source untouched"),P->GetMaterial(I)==Src);
            ++Converted;
        }
        AddInfo(FString::Printf(TEXT("VRLTemplate %s head=%s slots=%d converted=%d"),Name,*Head.ToString(),P->GetNumMaterials(),Converted));
        TestTrue(TEXT("Imported texture converted"),Converted>0);
    }
    FPackageName::UnRegisterMountPoint(TEXT("/Game/Characters/"),Dir);
    return true;
}
#endif
