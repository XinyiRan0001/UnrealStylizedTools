
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRLDeformTest,"VRL.Editor.DeformationOutline",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRLDeformTest::RunTest(const FString&){
    FVRLEdgeStrain D;
    TArray<FVector3f> P={{0,0,0},{1,0,0},{0,1,0},{0,0,0}};
    D.Init(P,{0,1,2,0,0,0});
    D.Evaluate(P,4,1);
    TestTrue(TEXT("Neutral and isolated"),D.Values[0]==0 && D.Values[3]==0);
    P[1].X=P[2].Y=2;D.Evaluate(P,1,1);
    TestTrue(TEXT("Stretch"),FMath::IsNearlyEqual(D.Values[0],FMath::Loge(2.f)));
    P[1].X=P[2].Y=.5;D.Evaluate(P,1,.5);
    TestTrue(TEXT("Smoothing"),FMath::IsNearlyZero(D.Values[0]));
    D.Evaluate(P,4,1);TestEqual(TEXT("Clamp compression"),D.Values[0],-1.f);
    auto* Mat=LoadObject<UMaterial>(nullptr,TEXT("/VRLStylized/Core/M_VRLOutline.M_VRLOutline"));
    float V=0;
    if(!Mat || !TestTrue(TEXT("Upgraded outline"),Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("DeformationInfluence")),V) && V==0))return false;
    UWorld* World=GEditor->GetEditorWorldContext().World();
    int Count=0,Checked=0;
    for(TActorIterator<ASkeletalMeshActor> It(World);It;++It){
        auto* Source=It->GetSkeletalMeshComponent();
        if(!Source->GetSkeletalMeshAsset())continue;
        auto* M=NewObject<USkeletalMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetSkeletalMesh(Source->GetSkeletalMeshAsset());
        M->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        M->RegisterComponentWithWorld(World);M->RefreshBoneTransforms();
        auto* S=NewObject<UVRLDeformationOutline>(GetTransientPackage(),NAME_None,RF_Transient);
        ++Checked;
        if(S->Sample(M,.2f,true)){
            ++Count;TestTrue(TEXT("CPD enabled"),M->GetCustomPrimitiveData().Data[30]==8173.f);
            S->Release();
            TestTrue(TEXT("Clean release"),M->GetCustomPrimitiveData().Data[30]==0);
        }else AddInfo(TEXT("VRLStrain skipped: ")+S->Status);
        M->UnregisterComponent();
    }
    AddInfo(FString::Printf(TEXT("VRLStrain %d of %d skeletal meshes sampled"),Count,Checked));
    if(Checked)TestTrue(TEXT("Character sample"),Count>0);
    return true;
}
#endif
