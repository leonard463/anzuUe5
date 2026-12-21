struct FPortraitCase { const TCHAR* Id; int32 Weather; float YawOffset,EV; int32 Mode=0; };
static const FPortraitCase Cases[]={
 {TEXT("01_front"),0,0,12.9f},{TEXT("02_side"),0,86,12.9f},{TEXT("03_back"),0,177,12.9f},
 {TEXT("04_sunset"),2,175,10.6f},{TEXT("05_grove"),0,141,11.5f},{TEXT("06_chapel"),0,126,10.15f},
 {TEXT("07_night"),3,143,5.7f},{TEXT("08_motion"),0,0,12.9f},{TEXT("09_close"),0,124,12.9f},
 {TEXT("10_rain"),4,147,10.55f},{TEXT("11_ground"),0,53,12.9f},{TEXT("12_anzu"),0,154,12.9f},
 {TEXT("13_office"),0,170,12.9f},
 {TEXT("A_reference"),0,157,12.9f},{TEXT("B_hairHidden"),0,157,12.9f,1},{TEXT("C_noContact"),0,157,12.9f,2},
 {TEXT("D_noAO"),0,157,12.9f,3},{TEXT("E_noGI"),0,157,12.9f,4},{TEXT("F_noGrade"),0,157,12.9f,5},
 {TEXT("G_noTone"),0,157,12.9f,6},{TEXT("H_noKeyShadow"),0,157,12.9f,7},{TEXT("I_auto"),0,157,12.9f,8},
 {TEXT("J_flatNormals"),0,157,12.9f,9},{TEXT("K_noShortAO"),0,157,12.9f,10},
 {TEXT("L_key"),0,0,12.9f},{TEXT("M_keyHairHidden"),0,0,12.9f,1},
 {TEXT("N_autoSunset"),2,175,10.6f,8},{TEXT("O_autoNight"),3,143,5.7f,8},{TEXT("P_autoChapel"),0,126,10.15f,8},
 {TEXT("Q_autoRain"),4,147,10.55f,8},{TEXT("R_autoDay"),0,0,12.9f,8},
 {TEXT("S_neck"),0,144,12.9f},{TEXT("T_profile"),0,144,12.9f},{TEXT("U_low"),0,144,12.9f},
 {TEXT("V_freeze"),0,177,12.9f,11},{TEXT("W_still"),0,177,12.9f},{TEXT("X_noAA"),0,177,12.9f,12},
 {TEXT("Y_fan"),0,143,12.9f},{TEXT("Z_flower"),0,114,12.9f},
 {TEXT("Qmenu"),0,110,12.9f},{TEXT("Y_anzu"),0,135,12.9f},{TEXT("Z_office"),0,24,12.9f},
 {TEXT("U_turn"),0,156,12.9f},{TEXT("U_turn2"),0,32,12.9f}
};
static int32 FrameNo=0,TestId=0,Until=UE_ARRAY_COUNT(Cases),Warm=34;
static FString Output;
static FRHIGPUFrameTimeHistory::FState GPU;
static TArray<double> GpuTimes;
if (Output.IsEmpty())
{
    FParse::Value(FCommandLine::Get(),TEXT("AnzuOutput="),Output);
    FParse::Value(FCommandLine::Get(),TEXT("AnimeStart="),TestId);
    FParse::Value(FCommandLine::Get(),TEXT("AnimeEnd="),Until);
    FParse::Value(FCommandLine::Get(),TEXT("AnimeWarm="),Warm);
    TestId=FMath::Max(0,TestId);
    Until=FMath::Min(Until,int32(UE_ARRAY_COUNT(Cases)));
    Menu->TestOpen(TEXT("Walk"));
    GetCharacterMovement()->DisableMovement();
    View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    Figure->SetVisibility(true);
    Rig->ViewScale(60,true);
    FAssetCompilingManager::Get().FinishAllCompilation();
}
if (TestId>=Until) { UE_LOG(LogTemp,Display,TEXT("Portrait sequence complete")); FPlatformMisc::RequestExit(false); return; }
const auto& Test=Cases[TestId];
const FString CaseName=Test.Id;
const bool bChapel=TestId==5 || CaseName.StartsWith(TEXT("P_")),bMoving=TestId==7;
const bool bNeck=(TestId>=31 && TestId<=33) || TestId>=42;
const bool bGesture=TestId==37 || TestId==38 || TestId==40 || TestId==41;
const bool bMenu=TestId==39;
const bool bSeries=bMoving || bGesture;
const FName Dance=TestId==37 || TestId==40?TEXT("noseFan"):TEXT("flowerHands");
const int32 Settle=Test.Mode==8?FMath::Max(182,Warm):Test.Weather==3?136:Warm+(TestId==0?38:0);
const int32 Snapshot=Settle+32;
const int32 EndAt=Snapshot+(bSeries?96:TestId==35?8:0);
auto& PP=View->PostProcessSettings;
if (FrameNo==0)
{
    bAnri=TestId!=11 && TestId!=40;
    Rig->LookAt(false,FVector::ZeroVector);
    Menu->TestOpen(bMenu?TEXT("Expression"):TEXT("Walk"));
    Menu->bStanding=true;
    bUniform=TestId!=12 && !bNeck && TestId!=41;
    if ((bSeries || bMenu) && Menu->Action)
    {
        Menu->Action(Dance);
        checkf(Motion==Dance,TEXT("Dance selection did not reach the rig"));
        Menu->Motion=Motion;
    }
    else if (!Motion.IsNone())
    {
        Menu->Action(TEXT("idle"));
        check(Motion.IsNone());
    }
    Rig->SetAnri(bAnri);
    Lighting=Test.Weather;
    Sky();
    auto& RenderFlags=GetWorld()->GetGameViewport()->EngineShowFlags;
    RenderFlags.SetAntiAliasing(Test.Mode!=12);
    RenderFlags.SetContactShadows(Test.Mode!=2);
    RenderFlags.SetAmbientOcclusion(Test.Mode!=3);
    RenderFlags.SetLumenGlobalIllumination(Test.Mode!=4);
    RenderFlags.SetColorGrading(Test.Mode!=5);
    RenderFlags.SetTonemapper(Test.Mode!=6);
    RenderFlags.SetLumenShortRangeAmbientOcclusion(Test.Mode!=10);
    if (Test.Mode==7) Sun->SetCastShadows(false);
    PP.bOverride_AutoExposureMethod=Test.Mode!=8;
    PP.AutoExposureMethod=Test.Mode==8?AEM_Histogram:AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure=Test.Mode!=8;
    PP.AutoExposureApplyPhysicalCameraExposure=false;
    if (Test.Mode!=8) PP.AutoExposureBias=-Test.EV;
    GpuTimes.Reset();
}
const float Phase=bMoving?FMath::Clamp((FrameNo-Snapshot)/96.f,0.f,1.f):0.f;
const float YawNow=Sun->GetComponentRotation().Yaw+Test.YawOffset+Phase*360.f;
const FVector Stage=bChapel?FVector(-7360,-1680,146):TestId==4?FVector(-2960,-2485,-86):Test.YawOffset==0?FVector(329,-1005,-84):FVector(204,-816,-84);
const FVector Foot=Stage+FVector(0,bMoving?7.*FMath::Sin(Phase*PI*6):0.,bMoving?1.9*FMath::Square(FMath::Sin(Phase*PI*6)):0.);
SetActorLocation(Foot+FVector(0,0,74.5));
Figure->SetWorldLocationAndRotation(Foot,FRotator(0,YawNow,0));
if (TestId>=42) Rig->LookAt(true,Foot+FRotator(0,YawNow+228,0).Vector()*190.+FVector(0,0,212));
if (FrameNo==0) Rig->Pose(TEXT("pose0"),1.f/30.f,bUniform,false);
if (bSeries || FrameNo<19) Rig->Pose(bSeries?Motion:FName(TEXT("idle")),1.f/30.f,bUniform,false);
const FTransform H=Rig->JointWorld(128);
const FVector Ahead=H.TransformVectorNoScale(FVector(-1,0,0));
const FVector Focus=H.TransformPosition(FVector(-8,0,5.6));
const bool bWide=TestId==10;
const FVector Aim=bNeck?H.TransformPosition(FVector(-2,0,-2)):bGesture?Focus+FVector(0,0,-13):bWide?Foot+FVector(0,0,71):Focus+FVector(0,0,TestId==8?0:bMoving?-22:-1);
const float Distance=bNeck?44.f:bGesture?147.f:bWide?355.f:TestId==8?54.f:bMoving?212.f:101.f;
const FVector CamPos=Aim+Ahead.RotateAngleAxis(bMoving?65.*FMath::Sin(2*PI*Phase):TestId==32?72.:TestId==42?-44.:TestId==43?37.:TestId==40?-33.:TestId==41?38.:3.,FVector::UpVector)*Distance+FVector(0,0,bWide?52.:TestId==33 || TestId>=42?-23.:bNeck?-6.:1.);
View->SetWorldLocationAndRotation(CamPos,(Aim-CamPos).Rotation());
View->SetFieldOfView(bWide?56:TestId==8?43:48);
DrawRain(1.f/30.f);
if (FrameNo==20)
{
    for (int32 I=0;I<Figure->GetNumSections();++I)
    {
        auto* Mat=Figure->GetMaterial(I);
        if (!Mat || !Figure->IsMeshSectionVisible(I)) continue;
        const FString Slot=Mat->GetName();
        if (FParse::Param(FCommandLine::Get(),TEXT("AnimeLegacy")) && !bSeries && Test.Mode!=11)
        {
            FProcMeshSection Still=*Figure->GetProcMeshSection(I);
            for (auto& V:Still.ProcVertexBuffer)
            {
                V.UV2.Y=0.;
                V.UV3=FVector2D::ZeroVector;
            }
            Figure->SetProcMeshSection(I,Still);
        }
        if (TestId==0) UE_LOG(LogTemp,Display,TEXT("Portrait slot %d %s"),I,*Slot);
        if (Test.Mode==1 && Slot.Contains(TEXT("Hair"))) Figure->SetMeshSectionVisible(I,false);
        if (Test.Mode==9 && (Slot.Contains(TEXT("0273")) || Slot.Contains(TEXT("AnimeFace"))))
        {
            FProcMeshSection Copy=*Figure->GetProcMeshSection(I);
            for (auto& V:Copy.ProcVertexBuffer) V.Normal=Figure->GetComponentTransform().InverseTransformVectorNoScale(Ahead);
            Figure->SetProcMeshSection(I,Copy);
        }
    }
}
uint64 Ticks=0;
while (GPU.PopFrameCycles(Ticks)!=FRHIGPUFrameTimeHistory::EResult::Empty)
    if (Ticks && FrameNo>=Settle && FrameNo<EndAt) GpuTimes.Add(FPlatformTime::ToMilliseconds64(Ticks));
if (FrameNo==Snapshot || (FrameNo>Snapshot && FrameNo<=EndAt && (TestId==35 || (FrameNo-Snapshot)%8==0)))
{
    FString Label=CaseName;
    if (FrameNo>Snapshot) Label+=FString::Printf(TEXT("_%03d"),FrameNo-Snapshot);
    UE_LOG(LogTemp,Display,TEXT("Portrait %s cam %s aim %s sun %.0f dot %.3f"),*Label,*CamPos.ToString(),*Aim.ToString(),Sun->Intensity,FVector::DotProduct(Ahead,-Sun->GetForwardVector()));
    FScreenshotRequest::RequestScreenshot(Output/(Label+TEXT(".png")),bMenu,false);
}
if (++FrameNo>EndAt+3 && !FScreenshotRequest::IsScreenshotRequested())
{
    GpuTimes.Sort();
    const int32 Count=GpuTimes.Num();
    if (Count) UE_LOG(LogTemp,Display,TEXT("PortraitGPU %s %d %.4f %.4f"),*CaseName,Count,GpuTimes[Count/2],GpuTimes[Count*95/100]);
    ++TestId;
    FrameNo=0;
}
