#include "AnzuPair.h"
#include "AnzuGameMode.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "AnzuRig.h"
#include "AnzuRest.h"
#include "AnzuDistrict.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

struct FAnzuPair
{
    enum class EStage { Arrive, Pose, Leave };
    EStage Stage=EStage::Arrive;
    FAnzuRig Partner;
    FTransform Frame,WalkView,FromView,SoloView,ResetView,Home,FromAnzu,FromAnri,Portrait;
    float SoloZoom=42.f,FromZoom=42.f,Travel=232.f,Age=0.f,StepZ=0.f;
    int32 Shot=0;
    bool bExit=false,bCross=false;
    double Side=1.;

    FVector At(double X,double Y,double Z=0.) const
    {
        return Frame.TransformPosition(FVector(X,Y,Z));
    }

    FVector Focus() const { return At(0,0,AnzuPair::Shots[Shot].Focus); }
    void Start(EStage Next,UCameraComponent* Camera,float Zoom,USceneComponent* First,USceneComponent* Second)
    {
        Stage=Next;
        Age=0;
        FromZoom=Zoom;
        FromView=Camera->GetComponentTransform();
        FromAnzu=First->GetComponentTransform();
        FromAnri=Second->GetComponentTransform();
        const FVector Delta=Frame.InverseTransformVector(FromAnri.GetLocation()-FromAnzu.GetLocation());
        bCross=Next==EStage::Pose && Delta.Y*AnzuPair::Shots[Shot].HalfSpacing< -1.;
    }

    void Layout(AAnzuWalker* Owner,FVector Origin,float Yaw)
    {
        auto* World=Owner->GetWorld();
        const FCollisionQueryParams Test(SCENE_QUERY_STAT(AnzuPairPlace),false,Owner);
        FHitResult Ground;
        if (World->LineTraceSingleByChannel(Ground,Origin+FVector(0,0,22),Origin-FVector(0,0,220),ECC_Visibility,Test)
            && Ground.ImpactNormal.Z>.6) Origin.Z=Ground.ImpactPoint.Z;
        const FVector Aim=Origin+FVector(0,0,82);
        const auto Lens=FCollisionShape::MakeSphere(7.f);
        const auto Space=FCollisionShape::MakeCapsule(17.f,55.f);
        auto SetFrame=[&](float Azimuth,float Pitch,float Radius)
        {
            Frame=FTransform(FRotator(0,Azimuth,0),Origin);
            const FRotator Angle(-Pitch,Azimuth,0);
            WalkView=FTransform(Angle,Aim-Angle.Vector()*Radius);
            Travel=FVector::Dist2D(Aim,WalkView.GetLocation())+18.f;
        };
        for (float Turn:{0.f,34.f,-34.f,74.f,-74.f,117.f,-117.f,180.f})
        {
            for (float Tilt:{34.f,47.f,59.f})
            {
                SetFrame(Yaw+Turn,Tilt,Tilt<40.f?306.f:246.f);
                const FVector End=At(-Travel,0);
                if (World->SweepTestByChannel(Aim,WalkView.GetLocation(),FQuat::Identity,ECC_Camera,Lens,Test)) continue;
                if (World->SweepTestByChannel(Aim,End+FVector(0,0,82),FQuat::Identity,ECC_Pawn,Space,Test)) continue;
                if (World->SweepTestByChannel(At(0,-34,80),At(0,34,80),FQuat::Identity,ECC_Pawn,Space,Test)) continue;
                if (World->LineTraceSingleByChannel(Ground,End+FVector(0,0,44),End-FVector(0,0,55),ECC_Visibility,Test)
                    && Ground.ImpactNormal.Z>.65) return;
            }
        }
        SetFrame(Yaw,61.f,226.f);
    }

    void Compose(AAnzuWalker* Owner,float Aspect)
    {
        const auto& Setup=AnzuPair::Shots[Shot];
        const FVector Aim=Focus();
        const float Width=Shot==AnzuPair::Jacks?148.f:Shot==AnzuPair::Sanwei?95.f:Shot==AnzuPair::Ride?56.f:65.f;
        const float Distance=FMath::Max(Setup.Distance,Width/(.348f*FMath::Max(.35f,Aspect)));
        const FCollisionQueryParams Test(SCENE_QUERY_STAT(AnzuPairLens),false,Owner);
        const auto Lens=FCollisionShape::MakeSphere(6.f);
        Portrait=WalkView;
        for (const float Tilt:{Shot==AnzuPair::Heart?15.f:7.f,23.f,38.f,52.f})
        {
            const FRotator Rot(-Tilt,Frame.Rotator().Yaw,0);
            const FVector Eye=Aim-Rot.Vector()*Distance;
            if (Owner->GetWorld()->SweepTestByChannel(Aim,Eye,FQuat::Identity,ECC_Camera,Lens,Test)) continue;
            Portrait=FTransform(Rot,Eye);
            break;
        }
    }
};

void AAnzuWalker::TogglePhoto()
{
    if (Pair) LeavePair(true);
    else SwitchPhoto(!bPhoto);
}

FTransform AAnzuWalker::GuestHead() const
{
    if (!Pair || !Guest || !Guest->IsVisible()) return FTransform::Identity;
    Pair->Partner.ClearStaleMotion();
    return Pair->Partner.JointWorld(128);
}

FVector AAnzuWalker::PairFocus() const
{
    return Pair?Pair->Focus():Feet()+FVector(0,0,92);
}

void AAnzuWalker::SelectPair(int32 Shot)
{
    if (!bPhoto || bScopeMode || bAnri || bSwitchPending || (Pair && Pair->Stage==FAnzuPair::EStage::Leave)) return;
    if (!Shot) { LeavePair(false); return; }
    int32 W,H;
    CastChecked<APlayerController>(GetController())->GetViewportSize(W,H);
    if (!Pair)
    {
        Pair=MakeShared<FAnzuPair>();
        auto& Both=*Pair;
        Both.Home=Figure->GetRelativeTransform();
        Both.ResetView=PhotoStart;
        Both.SoloView=View->GetComponentTransform();
        Both.SoloZoom=Zoom;
        Both.Layout(this,Feet(),View->GetComponentRotation().Yaw);
        Both.Side=Shot==AnzuPair::Wave?-1.:1.;
        Guest=NewObject<UProceduralMeshComponent>(this);
        AddInstanceComponent(Guest);
        Guest->SetupAttachment(GetRootComponent());
        Guest->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Guest->SetVisibility(false);
        Guest->RegisterComponent();
        Guest->SetWorldLocationAndRotation(Both.At(-Both.Travel,0),Both.Frame.GetRotation());
        Both.Partner.Initialize(Guest,Map,Scene);
        Both.Partner.SetAnri(true);
        Media->Say(TEXT("anri_lineUp"));
        Both.Start(FAnzuPair::EStage::Arrive,View,Zoom,Figure,Guest);
        Rest->SuspendProps(true);
        if (bRiding) Mount->SetVisibility(false,true);
    }
    auto& Both=*Pair;
    Both.Shot=Menu->PairPose=Shot;
    Both.Compose(this,float(W)/FMath::Max(1,H));
    if (Both.Stage==FAnzuPair::EStage::Pose)
        Both.Start(FAnzuPair::EStage::Pose,View,Zoom,Figure,Guest);
}

void AAnzuWalker::LeavePair(bool bExit)
{
    if (!Pair) return;
    auto& Both=*Pair;
    Both.bExit|=bExit;
    if (Both.Stage==FAnzuPair::EStage::Leave) return;
    const bool bArriving=Both.Stage==FAnzuPair::EStage::Arrive;
    if (bArriving && !Guest->IsVisible())
    {
        ClearPair();
        if (bExit) SwitchPhoto(false);
        return;
    }
    Both.Side=Both.Frame.InverseTransformPosition(Guest->GetComponentLocation()).Y<0?-1.:1.;
    Both.Start(FAnzuPair::EStage::Leave,View,Zoom,Figure,Guest);
}

void AAnzuWalker::ClearPair()
{
    if (!Pair) return;
    if (Guest)
    {
        Guest->DestroyComponent();
        Guest=nullptr;
    }
    Figure->SetRelativeTransform(Pair->Home);
    PhotoStart=Pair->ResetView;
    View->SetWorldTransform(Pair->SoloView);
    Zoom=Pair->SoloZoom;
    if (Rest) Rest->SuspendProps(false);
    if (bRiding) Mount->SetVisibility(true,true);
    if (Menu) Menu->PairPose=0;
    Pair.Reset();

}

void AAnzuWalker::TickPair(APlayerController* PC,FVector2D Input,bool bRun,float Dt)
{
    using EStage=FAnzuPair::EStage;
    auto& Both=*Pair;
    Dt=FMath::Min(Dt,.055f);
    Both.Age+=Dt;
    const float T=Both.Age;
    const auto& Setup=AnzuPair::Shots[Both.Shot];
    const float YawBase=Both.Frame.Rotator().Yaw;
    const FVector Forward=Both.Frame.GetRotation().GetForwardVector();
    const bool bPosing=Both.Stage==EStage::Pose;
    const bool bLeaving=Both.Stage==EStage::Leave;
    const float Blend=FMath::SmoothStep(0.f,bPosing?.54f:.51f,T);
    bool bArrived=false,bGone=false;
    auto FrameCamera=[&](const FTransform& Target)
    {
        FTransform Now;
        Now.Blend(Both.FromView,Target,Blend);
        View->SetWorldTransform(Now);
        Zoom=FMath::Lerp(Both.FromZoom,42.f,Blend);
        int32 W,H;
        PC->GetViewportSize(W,H);
        View->SetFieldOfView(2.f*FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(.5f*Zoom))*float(W)/FMath::Max(1,H))));
    };
    auto Place=[&](USceneComponent* PlacementComponent,const FTransform& Start,FVector End,float HeadingDelta,double Arc)
    {
        FTransform Result;
        Result.Blend(Start,FTransform(FRotator(0,YawBase+HeadingDelta,0),End),Blend);
        Result.AddToTranslation(Forward*(Arc*FMath::Sin(Blend*UE_PI)));
        PlacementComponent->SetWorldTransform(Result);
    };
    if (bPosing)
    {
        const double X=Both.Shot==AnzuPair::Wave?-15.:Both.Shot==AnzuPair::Ride?11.:0.;
        const double OtherX=Both.Shot==AnzuPair::Wave?9.:0.;
        const double Bypass=Both.bCross?35.:0.;
        Place(Figure,Both.FromAnzu,Both.At(X,-Setup.HalfSpacing),0,-Bypass);
        Place(Guest,Both.FromAnri,Both.At(OtherX,Setup.HalfSpacing),0,Bypass);
        PhotoStart=Both.Portrait;
        if (Blend<1.f) FrameCamera(Both.Portrait);
        else
        {
            if (T-Dt<.54f) FrameCamera(Both.Portrait);
            Fly(PC,Input,bRun,Dt);
        }
        Rig->LookAt(bGaze,View->GetComponentLocation());
        Both.Partner.LookAt(bGaze,View->GetComponentLocation());
        const FName Base=Both.Shot==AnzuPair::Sanwei?TEXT("noseFan"):Both.Shot==AnzuPair::Jacks?TEXT("pose10"):
            Both.Shot<=AnzuPair::Heart?TEXT("sit"):TEXT("idle");
        const float Phase=FMath::Max(0.f,T-.48f);
        Rig->Pose(Base,Dt,bUniform,bNoShoes,Both.Shot,Phase);
        Both.Partner.Pose(Base,Dt,bAnriUniform,bOtherNoShoes,Both.Shot,Phase);
        return;
    }
    FrameCamera(Both.WalkView);
    Place(Figure,Both.FromAnzu,Both.At(0,-Both.Side*32.),0,0);
    Rig->LookAt(false,View->GetComponentLocation());
    Rig->Pose(TEXT("idle"),Dt,bUniform,bNoShoes,AnzuPair::Waiting,T);
    Both.Partner.LookAt(false,View->GetComponentLocation());
    const float Duration=Both.Travel/169.f+.12f;
    const float ClockTime=FMath::Clamp(T-.52f,0.f,Duration);
    const float WalkTime=bLeaving?ClockTime:Duration-ClockTime;
    const float Speed=Both.Travel/(Duration-.12f);
    const float Rate=Speed*FMath::Min(WalkTime/.24f,1.f);
    const float Offset=WalkTime<.24f?WalkTime*Rate*.5f:(WalkTime-.12f)*Speed;
    const float Turn=FMath::SmoothStep(.04f,.40f,WalkTime);
    const float U=Offset/Both.Travel;
    FVector Point=Both.At(-Offset,Both.Side*32.*(1.-U*U));
    FHitResult Floor;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(AnzuGuestStep),false,this);
    if (GetWorld()->LineTraceSingleByChannel(Floor,Point+FVector(0,0,44),Point-FVector(0,0,56),ECC_Visibility,Query)
        && Floor.ImpactNormal.Z>.62)
        Both.StepZ=FMath::FInterpTo(Both.StepZ,float(Floor.ImpactPoint.Z-Point.Z),Dt,21.f);
    Point.Z+=Both.StepZ*FMath::SmoothStep(0.f,22.f,Offset);
    const float HeadingDelta=bLeaving?0.f:float(179.*Both.Side)*Turn;
    if (bLeaving && T<.52f)
    {
        Place(Guest,Both.FromAnri,Point,0,0);
        Both.Partner.Pose(TEXT("idle"),Dt,bAnriUniform,bOtherNoShoes,AnzuPair::Waiting,T);
    }
    else
    {
        Guest->SetVisibility(true);
        const FRotator Direction(0,YawBase+HeadingDelta,0);
        Guest->SetWorldLocationAndRotation(Point,Direction);
        Both.Partner.Locomotion(Forward*(bLeaving?-Rate:Rate),Direction.Yaw,false,-1.f,Dt);
        Both.Partner.Pose(Rate>10.f?TEXT("walk"):TEXT("idle"),Dt,bAnriUniform,bOtherNoShoes);
        bGone=bLeaving && ClockTime>=Duration;
        bArrived=!bLeaving && ClockTime>=Duration;
    }
    if (bArrived) Both.Start(EStage::Pose,View,Zoom,Figure,Guest);
    if (bGone)
    {
        const bool bExit=Both.bExit;
        ClearPair();
        if (bExit) SwitchPhoto(false);
        PlayPose(Dt,bLowPosture);
    }
}
