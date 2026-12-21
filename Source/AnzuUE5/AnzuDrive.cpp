#include "AnzuDrive.h"
#include "AnzuDistrict.h"
#include "AnzuGameMode.h"
#include "AnzuRig.h"
#include "AnzuMenu.h"
#include "AnzuEffects.h"
#include "AnzuGraphics.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

namespace AnzuHandling
{
    struct FSetup
    {
        double Max,Reverse,Pull,Brake,Drag,Steer,Response,Grip;
    };

    static FSetup Tune(const FAnzuVehicle& V)
    {
        switch (V.Kind)
        {
        case EAnzuVehicle::Formula: return {351.,31.,1520.,3290.,230.,.591,11.2,2130.};
        case EAnzuVehicle::Sports: return V.Model==TEXT("GTB")?FSetup{330.,34.,1020.,1530.,175.,.659,8.2,1230.}:
            FSetup{250.,34.,731.,1280.,162.,.659,7.7,1090.};
        case EAnzuVehicle::Bicycle: return {28.,5.,167.,384.,36.,.834,14.5,645.};
        case EAnzuVehicle::Chair: return {48.,23.,697.,1102.,126.,.574,12.,814.};
        default: return V.Model==TEXT("Kei")?FSetup{136.,24.,274.,766.,130.,.606,4.4,721.}:
            FSetup{178.,26.,362.,861.,135.,.606,4.9,802.};
        }
    }
}

bool AAnzuWalker::InVehicle() const
{
    return Map && Map->Fleet && Map->Fleet->Active();
}

void AAnzuWalker::TickVehicle(APlayerController* PC,float Dt)
{
    const auto FleetHandle=Map->Fleet;
    auto& Fleet=*FleetHandle;
    Menu->bCanInvite=false;
    if (Menu->Tick(PC,Dt) || !InVehicle())
    {
        Fleet.Quiet();
        return;
    }
    const auto Held=[&](FKey K){ return Menu->Held(PC,K); };
    const auto Press=[&](FKey K){ return Menu->Press(PC,K); };
    if (Press(EKeys::F2)) { TogglePhoto(); return; }
    if (bPhoto)
    {
        FVector2D Stick(int32(Held(EKeys::D)||Held(EKeys::Right))-int32(Held(EKeys::A)||Held(EKeys::Left)),
                        int32(Held(EKeys::W)||Held(EKeys::Up))-int32(Held(EKeys::S)||Held(EKeys::Down)));
        if (Stick.IsNearlyZero()) { Stick=Menu->Pad.Move; }
        const FVector Eye=View->GetComponentLocation();
        const bool Looking=bGaze;
        if (Press(EKeys::H)) { bHiddenUI=!bHiddenUI; }
        if (Press(EKeys::F3)) { Menu->ChooseQuality(AnzuGraphics::Next(Detail)); }
        Fly(PC,Stick,Held(EKeys::LeftShift)||Held(EKeys::RightShift),Dt);
        if (Fleet.Phase==EAnzuDriveState::Run && (Looking!=bGaze || (bGaze && !Eye.Equals(View->GetComponentLocation(),.01))))
        {
            Fleet.Driver(*this,1.,0.);
        }
        return;
    }
    FAnzuDriverInput Input;
    Input.Throttle=int32(Held(EKeys::W)||Held(EKeys::Up))-int32(Held(EKeys::S)||Held(EKeys::Down));
    Input.Turn=int32(Held(EKeys::D)||Held(EKeys::Right))-int32(Held(EKeys::A)||Held(EKeys::Left));
    if (Input.Throttle==0.) { Input.Throttle=Menu->Pad.Throttle; }
    if (Input.Turn==0.) { Input.Turn=Menu->Pad.Steer; }
    Input.bBrake=Held(EKeys::SpaceBar);
    Input.bBoost=Held(EKeys::LeftShift)||Held(EKeys::RightShift);
    Input.bView=Press(EKeys::V);
    Input.bAuto=Press(EKeys::B);
    Input.bExit=Press(EKeys::F);
    Input.bRecover=Press(EKeys::R);
    Input.bRecenter=Press(EKeys::RightMouseButton);
    Menu->MouseDelta(PC,Input.X,Input.Y);
    if (Press(EKeys::F3)) { Menu->ChooseQuality(AnzuGraphics::Next(Detail)); }
    if (Press(EKeys::H)) { bHiddenUI=!bHiddenUI; }
    Fleet.Update(*this,Input,Dt);
}

bool FAnzuDrive::Board(AAnzuWalker& Walker)
{
    if (Active()) { return false; }
    Selected=Find(Walker);
    if (Selected==INDEX_NONE) { return false; }
    auto& V=Car();
    Outside=Walker.Feet();
    OutsideHeading=Walker.Heading;
    GasPress=BrakePress=0.;
    Transfer=0.;
    OnFoot=Walker.View->GetComponentTransform();
    WalkingFOV=Walker.View->FieldOfView;
    Phase=EAnzuDriveState::Board;
    Age=Speed=Lock=Tilt=Nitro=Sprint=Pedaling=Opening=Gaze=Pitch=BlockedTime=Lateral=YawImpulse=Rebound=0.;
    Playback=FPlayback();
    NextRefresh=0.;
    Energy=1.;
    DoorLimit=DoorSpace(Walker);
    bAuto=bStopping=bObstructed=bCooling=false;
    View=EAnzuView::Chase;
    Walker.GetCharacterMovement()->StopMovementImmediately();
    Walker.GetCharacterMovement()->DisableMovement();
    Walker.ConsumeMovementInputVector();
    Walker.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (V.IsCar() && DoorPath(Walker))
    {
        Phase=EAnzuDriveState::Approach;
    }
    else { Walker.View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform); }
    Walker.Rig->LookAt(false,Walker.View->GetComponentLocation());
    Walker.Rig->Equipped=Walker.Rig->Carried=0;
    Walker.Rig->PrayerTime=-1.f;
    Walker.Rig->React(0,-1.f);
    Walker.Rig->Saddle(FTransform::Identity,0,0);
    Walker.Rig->Locomotion(FVector::ZeroVector,Walker.Heading,false,-1.f,0.f);
    Walker.CarryGear(0.f);
    Walker.OrbitYaw=Walker.OrbitPitch=0.f;
    Walker.bLook=false;
    V.Place(0,0,0);
    return true;
}

bool FAnzuDrive::Approach(AAnzuWalker& Walker,bool bCancel,double Step)
{
    if (bCancel)
    {
        Outside=Walker.Feet();
        OutsideHeading=Walker.Heading;
        Finish(Walker);
        return true;
    }
    double Remaining=Step*327.;
    FVector Point=Walker.Feet();
    FVector Along=FVector::ZeroVector;
    while (Path.IsValidIndex(Waypoint) && Remaining>0.)
    {
        const FVector D=Path[Waypoint]-Point;
        const double Dist=D.Size();
        if (Dist>.01) { Along=D/Dist; }
        if (Dist<=Remaining)
        {
            Point=Path[Waypoint++];
            Remaining-=Dist;
        }
        else
        {
            Point+=Along*Remaining;
            Remaining=0.;
        }
    }
    Walker.SetActorLocation(Point+FVector(0.,0.,Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),false,nullptr,ETeleportType::TeleportPhysics);
    if (Path.IsValidIndex(Waypoint))
    {
        Walker.Heading=FMath::FixedTurn(Walker.Heading,float(Along.Rotation().Yaw+180.),float(Step*693.));
        Walker.UpdateView();
        Walker.Rig->Locomotion(Along*327.,Walker.Heading,false,-1.f,Step);
        Walker.Rig->Pose(TEXT("walk"),Step,Walker.bUniform,Walker.bNoShoes);
        if (Walker.Rig->HeelStrike()!=INDEX_NONE) { Walker.SoundStep(327.f); }
        return true;
    }
    Outside=Point;
    OnFoot=Walker.View->GetComponentTransform();
    OutsideHeading=Walker.Heading;
    Walker.Rig->Locomotion(FVector::ZeroVector,Walker.Heading,false,-1.f,Step);
    Walker.View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    Phase=EAnzuDriveState::Board;
    Age=0.;
    return false;
}

void FAnzuDrive::Finish(AAnzuWalker& Walker)
{
    if (!Active()) { return; }
    if (Walker.bPhoto) { Walker.SwitchPhoto(false); }
    Quiet();
    Headlights(false);
    if (Instruments.IsValid()) { Instruments->DestroyComponent(); }
    Instruments.Reset();
    auto& V=Car();
    V.Place(0.,0.,0.);
    if (V.Steering.IsValid()) { V.Steering->SetVisibility(true); }
    if (V.Jet.IsValid()) { V.Jet->SetVisibility(false); }
    Walker.Rig->Driver=nullptr;
    Walker.Rig->bDriverView=false;
    Walker.Figure->SetVisibility(true);
    Walker.SetActorLocation(Outside+FVector(0,0,74.),false,nullptr,ETeleportType::TeleportPhysics);
    Walker.Figure->SetRelativeLocation({0.,0.,-73.5});
    Walker.Heading=OutsideHeading;
    Walker.Yaw=FRotator::NormalizeAxis(Walker.Heading+180.f);
    Walker.Pitch=-11.f;
    Walker.View->AttachToComponent(Walker.Boom,FAttachmentTransformRules::SnapToTargetNotIncludingScale,USpringArmComponent::SocketName);
    Walker.View->SetFieldOfView(84.f);
    Walker.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Walker.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Phase=EAnzuDriveState::Walk;
    Selected=INDEX_NONE;
    Walker.UpdateView();
    Walker.PlayPose(1.f/60.f,false);
    Walker.CarryGear(0.f);
}

double FAnzuDrive::BoostEffect() const
{
    return Nitro*FMath::SmoothStep(47.,811.,Speed);
}

int32 FAnzuDrive::Gear() const
{
    if (Speed< -3.) { return -1; }
    if (!Car().IsCar()) { return 1; }
    const double Step=Car().Kind==EAnzuVehicle::Formula?42.:Car().Kind==EAnzuVehicle::Family?32.:39.;
    return FMath::Clamp(1+FMath::FloorToInt(FMath::Max(0.,Speed*.036-19.)/Step),1,8);
}

double FAnzuDrive::Revs() const
{
    const double Step=Car().Kind==EAnzuVehicle::Formula?42.:Car().Kind==EAnzuVehicle::Family?32.:39.;
    return FMath::Clamp((FMath::Abs(Speed)*.036)/(Step*FMath::Max(1,Gear())+19.),.04,1.);
}

void FAnzuDrive::StepPhysics(AAnzuWalker& Walker,FAnzuDriverInput& Input,double Step)
{
    auto& V=Car();
    const auto T=AnzuHandling::Tune(V);
    const bool bChair=V.Kind==EAnzuVehicle::Chair;
    const bool bBike=V.Kind==EAnzuVehicle::Bicycle;
    const bool bFormula=V.Kind==EAnzuVehicle::Formula;
    if (Input.bRecover)
    {
        bObstructed=!Recover(Walker);
        return;
    }
    const bool Handbrake=V.IsCar() && Input.bBrake && !Input.bExit && !bStopping;
    if (Input.bExit) { bStopping=true; bAuto=false; }
    if (Input.bAuto && V.IsCar() && !bStopping)
    {
        bAuto=!bAuto && Route();
        bObstructed=!bAuto && Path.IsEmpty();
        BlockedTime=0.;
    }
    else if (bAuto && (Input.bBrake || Input.Turn!=0. || Input.Throttle!=0.)) { bAuto=false; }
    if (!bAuto && View==EAnzuView::Passenger) { View=EAnzuView::Chase; }
    if (Input.bView)
    {
        View=View==EAnzuView::Chase?EAnzuView::Cockpit:
            View==EAnzuView::Cockpit && bAuto?EAnzuView::Passenger:EAnzuView::Chase;
        Gaze=Pitch=0.;
    }
    if (bAuto && !Navigate(Input))
    {
        bAuto=false;
        Input.bBrake=true;
        bObstructed=true;
        View=EAnzuView::Chase;
    }
    if (bStopping)
    {
        Input.Throttle=Input.Turn=0.;
        Input.bBrake=true;
    }
    if (V.IsCar())
    {
        const bool Braking=Input.bBrake || Input.Throttle*Speed<0.;
        GasPress=FMath::FInterpTo(GasPress,Braking?0.:FMath::Abs(Input.Throttle),Step,11.);
        BrakePress=FMath::FInterpTo(BrakePress,Braking?1.:0.,Step,15.);
    }
    const bool bBurst=bChair && Input.bBoost && !bCooling && !Input.bBrake && Input.Throttle>=0.;
    if (bBurst)
    {
        Input.Throttle=1.;
        Energy=FMath::Max(0.,Energy-Step*.313);
        if (Energy<=0.) { bCooling=true; }
    }
    else
    {
        Energy=FMath::Min(1.,Energy+Step*.19);
        if (Energy>.39) { bCooling=false; }
    }
    Nitro=FMath::FInterpConstantTo(Nitro,bBurst?1.:0.,Step,bBurst?5.:3.3);
    if (bBike)
    {
        const bool Push=Input.bBoost && !Input.bBrake && !bStopping && Input.Throttle>=0. && Speed>=-1.;
        if (Push) { Input.Throttle=1.; }
        Sprint=FMath::FInterpConstantTo(Sprint,Push?1.:0.,Step,Push?2.52:3.12);
        const bool Driving=Input.Throttle>0. && !Input.bBrake;
        Pedaling=FMath::FInterpConstantTo(Pedaling,Driving?1.:0.,Step,Driving?12.:5.);
    }
    const double Effort=bBike?Standing():0.;
    const double Top=(T.Max+Nitro*99.+16.*Effort)/.036;
    const int32 Count=FMath::Clamp(FMath::CeilToInt(FMath::Max(Step*89.,Step*(FMath::Abs(Speed)+FMath::Abs(Lateral))/38.)),1,44);
    const double D=Step/Count;
    for (int32 I=0;I<Count;++I)
    {
        const double U=FMath::Abs(Speed);
        Rebound=FMath::Max(0.,Rebound-D);
        const bool bOppose=Input.Throttle*Speed<0.;
        const double Downhill=-981.*V.Pose.GetUnitAxis(EAxis::X).Z;
        if (Rebound>0. && !Input.bBrake)
        {
            Speed*=FMath::Exp(-D*2.3);
        }
        else if (Input.bBrake || bOppose || Input.Throttle==0.)
        {
            const double Coast=T.Drag+(V.IsCar()?.000015:.0000098)*U*U;
            const double Loss=Input.bBrake?T.Brake:bOppose?FMath::Lerp(Coast,T.Brake,FMath::Abs(Input.Throttle)):Coast;
            Speed=FMath::FInterpConstantTo(Speed,0.,D,Loss);
        }
        else
        {
            const double Target=Input.Throttle>0.?Top:-T.Reverse/.036;
            double Force=T.Pull*(1.-.78*FMath::Pow(FMath::Min(1.,U/Top),1.24));
            if (Input.Throttle<0.) { Force*=.49; }
            else if (bBike) { Force*=1.+Effort*(.78-.17*FMath::Cos(2.*V.Pedal)); }
            Speed=FMath::FInterpConstantTo(Speed,Target,D,(Force+Nitro*1645.)*FMath::Abs(Input.Throttle));
        }
        if (!Input.bBrake && !bOppose && (U>41. || Input.Throttle!=0.))
        {
            Speed+=Downhill*D*FMath::Clamp(U/125.,0.,1.);
        }
        if (Speed>Top && !bBike) { Speed=FMath::Max(Top,Speed-D*736.); }
        // Keep tight turns at walking pace. At speed the fork follows the
        // attainable curve, so short steering taps do not leave excess lock.
        const double SprintSpeed=bBike?FMath::SmoothStep(625.,1222.,U):0.;
        const double Traction=T.Grip+(bFormula?FMath::Min(2660.,.000056*U*U):0.)-SprintSpeed*116.;
        const double Soft=1.+FMath::Square(U/(bFormula?3340.:bBike?845.:2150.));
        const double Limit=bBike?FMath::Min(T.Steer/Soft,FMath::Atan(Traction*V.WheelBase()/FMath::Max(1.,U*U))):T.Steer/Soft;
        const double Desired=Input.Turn*Limit;
        const double Response=bBike?T.Response-3.5*SprintSpeed:T.Response;
        Lock=FMath::Lerp(Lock,Desired,1.-FMath::Exp(-Response*D));
        double Rate=Speed*FMath::Tan(Lock)/V.WheelBase();
        if (bChair) { Rate=Input.Turn*(2.48-.00019*U); }
        const double MaxTurn=Traction/FMath::Max(1.,U);
        Rate=FMath::Clamp(Rate,-MaxTurn,MaxTurn);
        const double Rock=Effort*FMath::SmoothStep(60.,375.,U)*.047*FMath::Cos(V.Pedal);
        Tilt=FMath::Lerp(Tilt,bBike?FMath::Clamp(Rate*Speed*.00076+Rock,-.475,.475):0.,1.-FMath::Exp(-D*11.));
        YawImpulse=FMath::FInterpConstantTo(YawImpulse,0.,D,2.9);
        if (Handbrake && Rebound<=0. && Speed>320. && Input.Turn*Lock>0.)
        {
            // The rear axle slides outward while the front tyres still turn in.
            const double Load=FMath::SmoothStep(320.,980.,Speed)*FMath::Clamp(Rate/MaxTurn,-1.,1.);
            const double Slip=bFormula?.052:V.Kind==EAnzuVehicle::Sports?.112:.087;
            const double Slide=-Load*FMath::Min(215.,Slip*Speed);
            Lateral=FMath::Lerp(Lateral,Slide,1.-FMath::Exp(-8.5*D));
            Rate+=FMath::Clamp(-Lateral/V.WheelBase()*.39,-.23,.23);
        }
        else
        {
            Lateral=FMath::FInterpConstantTo(Lateral,0.,D,Traction*(Rebound>0.?.22:.83));
        }
        Rate+=YawImpulse;
        if (U+FMath::Abs(Speed)+FMath::Abs(Lateral)>.001 || FMath::Abs(Rate)>.001)
        {
            if (!Advance(Walker,Speed*D,FMath::RadiansToDegrees(Rate*D),D))
            {
                Deflect(D);
                bObstructed=true;
                BlockedTime+=D;
                if (BlockedTime>.7) { bAuto=false; }
                continue;
            }
            if (Rebound<=0. || U>185.)
            {
                bObstructed=false;
                BlockedTime=FMath::Max(0.,BlockedTime-2.*D);
            }
        }
    }
    if (bStopping && FMath::Abs(Speed)+FMath::Abs(Lateral)<.5)
    {
        bStopping=false;
        Speed=0.;
        if (GetExit(Walker,Outside))
        {
            const double Side=V.Pose.InverseTransformPosition(Outside).Y<0.?-1.:1.;
            OutsideHeading=V.Pose.Rotator().Yaw+180.f-88.f*Side;
            LeaveView=Walker.View->GetComponentTransform();
            LeaveFOV=Walker.View->FieldOfView;
            Age=Lock=Gaze=Pitch=Tilt=Nitro=Sprint=Pedaling=0.;
            Phase=EAnzuDriveState::Leave;
            View=EAnzuView::Chase;
            DoorLimit=DoorSpace(Walker);
        }
        else { bObstructed=true; }
    }
}

void FAnzuDrive::Headlights(bool bEnabled)
{
    if (!bEnabled)
    {
        for (auto& Beam:Beams)
        {
            if (Beam.IsValid()) { Beam->DestroyComponent(); Beam.Reset(); }
        }
        return;
    }
    const auto& V=Car();
    const bool Formula=V.Kind==EAnzuVehicle::Formula;
    const bool Bike=V.Kind==EAnzuVehicle::Bicycle;
    for (int32 I=0;I<(Bike?1:2);++I)
    {
        if (Beams[I].IsValid()) { continue; }
        const double Side=Bike?0.:I?1.:-1.;
        auto* Light=NewObject<USpotLightComponent>(V.Frame->GetOwner());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetupAttachment(V.Frame.Get());
        Light->SetRelativeLocation({Bike?74.:V.Size.X*.5+1.,Side*(Formula?22.:V.Size.Y*.338),
            Bike?77.:Formula?38.:FMath::Clamp(V.Size.Z*.45,52.,80.)});
        Light->SetRelativeRotation(FRotator(Bike?-8.:-4.1,Side*4.8,0.));
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(Bike?460.f:4800.f);
        Light->SetAttenuationRadius(Bike?1660.f:4300.f);
        Light->SetInnerConeAngle(Bike?10.f:8.f);
        Light->SetOuterConeAngle(Bike?28.f:21.f);
        Light->SetLightColor(FLinearColor(1.f,.949f,.868f));
        Light->SetVolumetricScatteringIntensity(.1f);
        Light->RegisterComponent();
        Beams[I]=Light;
    }
}

void FAnzuDrive::Update(AAnzuWalker& Walker,FAnzuDriverInput Input,float Dt)
{
    if (!Active()) { return; }
    auto& V=Car();
    const bool bFormula=V.Kind==EAnzuVehicle::Formula;
    const double Duration=V.HasDoor()?2.48:bFormula?3.16:.91;
    const double Step=FMath::Clamp(double(Dt),.00001,.135);
    if (Phase==EAnzuDriveState::Approach && Approach(Walker,Input.bExit,Step)) { return; }
    Age+=Step;
    double Weight=Transfer=1.;
    if (Phase==EAnzuDriveState::Run)
    {
        StepPhysics(Walker,Input,Step);
    }
    if (Phase!=EAnzuDriveState::Run)
    {
        const double T01=FMath::Clamp(Age/Duration,0.,1.);
        const double U=Phase==EAnzuDriveState::Board?T01:1.-T01;
        Transfer=U;
        Weight=V.IsCar()?FMath::SmoothStep(.01,.982,U):FMath::SmoothStep(.095,.91,U);
        Opening=DoorLimit*FMath::SmoothStep(.135,.358,U)*(1.-FMath::SmoothStep(.751,.949,U));
        if (T01>=1.)
        {
            if (Phase==EAnzuDriveState::Leave) { Finish(Walker); return; }
            Phase=EAnzuDriveState::Run;
            Age=NextRefresh=0.;
        }
    }
    V.Place(Lock,Opening,Tilt);
    if (bFormula && V.Steering.IsValid())
    {
        const double Couple=FMath::SmoothStep(.826,.948,Transfer);
        if (Transfer<1.)
        {
            V.Steering->SetRelativeLocation(V.Steering->GetRelativeLocation()+FVector(-5.,0.,12.)*(1.-Couple));
        }
        V.Steering->SetVisibility(Transfer>=.826);
    }
    if (V.Jet.IsValid())
    {
        const double Effect=BoostEffect();
        V.Jet->SetVisibility(Effect>.01);
        V.Jet->SetRelativeScale3D({FMath::Max(.008,Effect*(.96+.19*FMath::Sin(Age*52.))),1.,1.});
    }
    Headlights(Walker.bNight && V.Kind!=EAnzuVehicle::Chair && (Phase==EAnzuDriveState::Run || Transfer>.94));
    Driver(Walker,Weight,Step);
    Camera(Walker,Input,Weight,Step);
    if (Phase==EAnzuDriveState::Run || (Phase==EAnzuDriveState::Board && Weight>.962))
    {
        if (V.IsCar()) { Dashboard(); }
    }
    Audio(Walker,FMath::Abs(Input.Throttle));
}
