// Editor-only close views of the actual F interactions, without changing
// game saves, interactivity or the normal follow camera.
if (FParse::Param(FCommandLine::Get(),TEXT("AnzuPull")))
{
    Menu->TestOpen(TEXT("Walk"));
    if (Map->ReviewPullSide(Dt)) FPlatformMisc::RequestExit(false);
    else Walk(PC,Dt);
    return;
}
struct FHomeView
{
    const TCHAR* Name;
    int32 Stop;
    FVector Eye,Subject; // house X, depth, height
    float FOV;
};
static const FHomeView Views[]={
    {TEXT("Smile"),41,{}, {},40},
    {TEXT("Pan"),64,{-13.744,4.999,1.77},{-13.937,3.477,1.19},67},
    {TEXT("Toss"),89,{-13.075,4.898,1.743},{-14.038,3.415,1.142},65},
    {TEXT("Plate"),201,{-13.421,4.949,1.707},{-14.211,3.934,1.079},69},
    {TEXT("HomeMotion"),235,{-13.804,4.225,1.612},{-14.341,4.095,.95},62},
    {TEXT("Writing"),88,{-.968,4.649,5.834},{-.348,3.036,5.31},62},
    {TEXT("Exercise"),114,{-.675,4.048,5.621},{-.48,3.096,5.175},58},
    {TEXT("Mirror"),50,{7.856,1.42,1.245},{9.36,1.021,1.04},86},
    {TEXT("Point"),60,{6.724,.408,1.47},{9.322,1.03,1.046},65},
    {TEXT("Balance"),111,{10.223,1.363,1.162},{8.975,1.01,.983},104},
    {TEXT("Gather"),257,{10.223,1.363,1.162},{8.975,1.01,.983},104},
    {TEXT("Open"),274,{10.223,1.363,1.162},{8.975,1.01,.983},104},
    {TEXT("Closing"),285,{10.223,1.363,1.162},{8.975,1.01,.983},104},
    {TEXT("Side"),330,{7.25,1.02,1.49},{9.36,1.02,.97},64},
    {TEXT("Left"),382,{7.25,1.02,1.49},{9.36,1.02,.97},64},
    {TEXT("Lie"),63,{.73,9.74,5.75},{-.7,9.74,5.23},91}
};
static int32 PoseIndex=0,PoseFrame=-1;
static FString PoseDir;
if (PoseIndex>=int32(UE_ARRAY_COUNT(Views)))
{
    FPlatformMisc::RequestExit(false);
    return;
}
auto WorldAt=[](FVector V){return FVector(-7086.25+112*V.X,-30900.-112*V.Y,-645.+100*V.Z);};
const auto& C=Views[PoseIndex];
const bool bFace=!PoseIndex,bStudy=PoseIndex==5 || PoseIndex==6,bLie=PoseIndex==UE_ARRAY_COUNT(Views)-1,bMirror=PoseIndex>=7 && !bLie;
const bool bStart=PoseIndex==0 || PoseIndex==1 || PoseIndex==5 || PoseIndex==7 || bLie;
if (PoseDir.IsEmpty())
{
    FParse::Value(FCommandLine::Get(),TEXT("AnzuOutput="),PoseDir);
    View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    GetCharacterMovement()->DisableMovement();
    Menu->TestOpen(TEXT("Walk"));
    Figure->SetVisibility(true);
    Rig->ViewScale(64,true);
}
if (PoseFrame<0 && bStart)
{
    Rest->EndForTravel();
    Rig->SetAnri(bStudy);
    Rig->SetMood(bFace?9:0);
    Rest->SetResident(bStudy);
    Menu->Weather=Lighting=bMirror?3:0;
    Sky();
    Heading=bMirror?180.f:0.f;
    const FVector Foot=WorldAt(bLie?FVector(.155,9.77,4.32):bStudy?FVector(.813,3.62,4.362):bMirror?FVector(8.111,1.09,.033):
                            bFace?FVector(7.544,10.046,.027):FVector(-13.118,3.632,.034));
    SetActorLocation(Foot+FVector(0,0,73.5));
    Figure->SetWorldLocationAndRotation(Foot,FRotator(0,Heading,0));
    Rig->Pose(TEXT("idle"),.05f,true,false);
    if (!bFace)
    {
        Rest->Use(bLie?TEXT("Y"):TEXT("F"),Foot,Heading);
        UE_LOG(LogTemp,Display,TEXT("Home review %s - %s"),C.Name,*Rest->Activity().ToString());
    }
    PoseFrame=0;
}
if (PoseFrame<C.Stop)
{
    if (bMirror && (PoseFrame==307 || PoseFrame==333 || PoseFrame==359)) Rest->TurnAtMirror();
    if (!bFace) Rest->Tick(.05f,false,!bMirror,false,*Rig,Heading);
    else Rig->Pose(TEXT("idle"),.05f,true,false);
}
FVector Camera=WorldAt(C.Eye),Aim=WorldAt(C.Subject);
if (bFace)
{
    auto Head=Rig->JointWorld(128);
    Aim=Head.TransformPosition(FVector(-8.,0,5.6));
    Camera=Aim+Head.TransformVectorNoScale(FVector(-46.,-5.,1.));
}
View->SetWorldLocationAndRotation(Camera,(Aim-Camera).Rotation());
View->SetFieldOfView(C.FOV);
if (bMirror) Map->ReflectRoom(Camera,(Aim-Camera).Rotation(),C.FOV,.05f);
if (PoseFrame==C.Stop+18) FScreenshotRequest::RequestScreenshot(PoseDir/(FString(C.Name)+TEXT(".png")),false,false);
if (++PoseFrame>C.Stop+23 && !FScreenshotRequest::IsScreenshotRequested())
{
    PoseFrame=C.Stop;
    ++PoseIndex;
    if (PoseIndex==1 || PoseIndex==5 || PoseIndex==7 || PoseIndex==UE_ARRAY_COUNT(Views)-1) PoseFrame=-1;
}
