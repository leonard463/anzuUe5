#include "AnzuDrive.h"
#include "AnzuGameMode.h"
#include "AnzuRig.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

FVector FAnzuVehicle::PedalPoint(double Side) const
{
    return Hinge+FVector(15.4*Side*FMath::Cos(Pedal),12.25*Side,-15.4*Side*FMath::Sin(Pedal));
}

namespace AnzuEntryMotion
{
    struct FMark
    {
        double Time;
        FVector P;
    };

    static FVector Ease(double Time,std::initializer_list<FMark> Keys)
    {
        const auto* Begin=Keys.begin();
        const auto* End=Keys.end()-1;
        if (Time<=Begin->Time) { return Begin->P; }
        if (Time>=End->Time) { return End->P; }
        auto* A=Begin;
        while ((A+1)->Time<Time) { ++A; }
        auto* B=A+1;
        const double Span=B->Time-A->Time;
        const auto Tangent=[&](const FMark* K)
        {
            if (K==Begin || K==End) { return FVector::ZeroVector; }
            const FVector In=(K->P-(K-1)->P)/(K->Time-(K-1)->Time);
            const FVector Out=((K+1)->P-K->P)/((K+1)->Time-K->Time);
            FVector Slope=FVector::ZeroVector;
            for (int32 J=0;J<3;++J)
            {
                if (In[J]*Out[J]>0.) { Slope[J]=Span*2.*In[J]*Out[J]/(In[J]+Out[J]); }
            }
            return Slope;
        };
        return FMath::CubicInterp(A->P,Tangent(A),B->P,Tangent(B),(Time-A->Time)/Span);
    }

    static FVector SeatPath(const FAnzuVehicle& V,FVector From,double U)
    {
        const FVector S=V.Seat;
        if (V.Kind==EAnzuVehicle::Formula)
        {
            const double Y=From.Y<0.?-1.:1.;
            return Ease(U,{{0.,From},{.126,{-13.,111.*Y,82.}},{.21,{-13.,92.*Y,74.}},
                {.33,{-12.,74.*Y,94.}},{.439,{-9.,59.*Y,120.}},{.53,{-10.,42.*Y,127.}},
                {.659,{-11.,14.*Y,111.}},{.735,{-10.,4.*Y,92.}},{.827,{-9.,1.*Y,51.}},
                {.921,S+FVector(-1.,0.,-1.)},{1.,S}});
        }
        const double E=V.Size.Y*.5;
        const double C=V.Size.Z>155.?78.:V.Size.Z<135.?53.:65.;
        return Ease(U,{{0.,From},{.132,{V.Latch.X-14.,E+43.,78.}},{.301,{V.Latch.X-39.,E+58.,80.}},
            {.40,{S.X-16.,E+47.,78.}},{.51,{S.X+2.,E+21.,C+6.}},
            {.638,{S.X+6.,E-6.,C-6.}},{.77,S+FVector(2.,3.,2.)},{.867,S+FVector(-1.,0.,-1.4)},{1.,S}});
    }

    static FVector StepIn(const FAnzuVehicle& V,FVector From,double U,double Side,FVector Rest)
    {
        const double Y=From.Y<0.?-1.:1.;
        const FVector Standing=From+FVector(3.,Side*8.,-74.);
        if (V.Kind==EAnzuVehicle::Formula)
        {
            const bool bInner=Side*Y<0.;
            if (bInner)
            {
                return Ease(U,{{0.,Standing},{.12,{2.,99.*Y,10.}},{.207,{6.,83.*Y,32.}},
                    {.28,{5.,71.*Y,51.}},{.334,{2.,57.*Y,68.}},{.419,{2.,57.*Y,68.}},
                    {.51,{10.,34.*Y,100.}},{.574,{11.,10.*Y,97.}},{.66,{12.,6.*Y,62.}},
                    {.727,{14.,6.*Y,34.}},{.791,{34.,6.*Y,25.}},{.907,Rest},{1.,Rest}});
            }
            return Ease(U,{{0.,Standing},{.133,{-12.,118.*Y,10.}},{.243,{-12.,106.*Y,9.}},
                {.34,{-18.,87.*Y,32.}},{.439,{-21.,61.*Y,63.}},{.513,{-19.,55.*Y,64.}},
                {.58,{-10.,47.*Y,78.}},{.645,{2.,31.*Y,98.}},{.716,{7.,8.*Y,92.}},
                {.793,{17.,6.*Y,43.}},{.832,{32.,6.*Y,26.}},{.945,Rest},{1.,Rest}});
        }
        const double E=V.Size.Y*.5;
        const double X=V.Seat.X;
        if (Side<0.)
        {
            return Ease(U,{{0.,Standing},{.182,{V.Latch.X-19.,E+37.,9.}},{.315,{V.Latch.X-31.,E+52.,9.}},
                {.405,{X+4.,E+25.,21.}},{.488,{X+19.,E+1.,38.}},
                {.586,{X+29.,V.Seat.Y+20.,Rest.Z+11.}},{.768,Rest},{1.,Rest}});
        }
        return Ease(U,{{0.,Standing},{.171,{V.Latch.X-3.,E+55.,10.}},{.31,{X-17.,E+62.,10.}},
            {.45,{X+26.,E+37.,10.}},{.594,{X+30.,E+33.,10.}},{.683,{X+34.,E+14.,31.}},
            {.759,{X+30.,E-7.,Rest.Z+14.}},{.862,Rest},{1.,Rest}});
    }

    static double ReachRail(const FAnzuDrive& Trip,double Side,FVector& Point,FVector& Along,FVector& Palm)
    {
        const auto& V=Trip.Car();
        const double U=Trip.Transfer;
        const double Y=V.Pose.InverseTransformPosition(Trip.Outside).Y<0.?-1.:1.;
        if (V.Kind==EAnzuVehicle::Formula)
        {
            const bool bInside=Y*Side<0.;
            const double Hold=FMath::SmoothStep(bInside?.14:.22,bInside?.28:.357,U);
            const double Loose=FMath::SmoothStep(bInside?.843:.869,bInside?.947:.989,U);
            const FVector Support=bInside?FVector(19.,26.5*Y,78.6):FVector(-18.,30.4*Y,68.);
            const FVector Rim(1.,Y*55.,58.);
            Point=FMath::Lerp(FMath::Lerp(Rim,Support,FMath::SmoothStep(.289,.47,U)),Point,Loose);
            Along=FMath::Lerp(FVector(.8,-.64*Y,0.),Along,Loose).GetSafeNormal();
            Palm=FMath::Lerp(-FVector::UpVector,Palm,Loose).GetSafeNormal();
            return Hold;
        }
        if (Side<0.) { return FMath::SmoothStep(.336,.593,U); }
        const FQuat Swing(FVector::UpVector,-Trip.Opening);
        const auto Leaf=[&](FVector Handle){return V.Hinge+Swing.RotateVector(Handle-V.Hinge);};
        const double Grip=FMath::SmoothStep(.013,.132,U);
        const double Inner=FMath::SmoothStep(.292,.621,U);
        const double AtWheel=FMath::SmoothStep(.906,.996,U);
        const FVector Pull=Leaf(V.Pull);
        const FVector Arm=V.Seat+FVector(20.,40.,26.);
        const FVector Handle=Ease(U,{{.255,Leaf(V.Latch)},{.373,FVector(V.Seat.X+4.,V.Size.Y*.5+70.,V.Latch.Z+8.)},
            {.569,Arm+FVector(3.,19.,6.)},{.776,Pull},{1.,Pull}});
        Point=FMath::Lerp(Handle,Point,AtWheel);
        Along=FMath::Lerp(Swing.RotateVector(FVector(.81,-.58,0.)),Along,AtWheel).GetSafeNormal();
        Palm=FMath::Lerp(FVector(0.,1.-Inner,-Inner-.15),Palm,AtWheel).GetSafeNormal();
        return Grip;
    }
}

void FAnzuDrive::Driver(AAnzuWalker& Walker,double Weight,double Dt)
{
    const auto& V=Car();
    const FTransform Chassis=V.Frame->GetComponentTransform();
    const bool bRace=V.Kind==EAnzuVehicle::Formula;
    const bool bBike=V.Kind==EAnzuVehicle::Bicycle;
    const double Cycle=bBike?FMath::Clamp(FMath::Abs(Speed)/410.,0.,1.):0.;
    const double Stand=bBike?Standing():0.;
    const double Stroke=FMath::Cos(V.Pedal);
    const FVector SaddleShift(11.4*Stand,Cycle*(.53+1.94*Stand)*Stroke,
        Cycle*.56*Stroke*Stroke+Stand*(4.85+5.10*Stroke*Stroke));
    const FVector Hip=Chassis.TransformPosition(V.Seat+SaddleShift);
    const FVector Root=Hip-Chassis.GetUnitAxis(EAxis::Z)*83.;
    FVector Origin=FMath::Lerp(Outside,Root,Weight);
    const double Arc=FMath::Sin(Weight*UE_DOUBLE_PI);
    const FQuat Face=Chassis.GetRotation()*FQuat(FVector::UpVector,UE_DOUBLE_PI);
    FQuat Rotation=FQuat::Slerp(FRotator(0.,OutsideHeading,0.).Quaternion(),Face,FMath::SmoothStep(0.,.83,Weight));
    if (V.IsCar() && Transfer<1.)
    {
        const FVector Start=Chassis.InverseTransformPosition(Outside)+FVector(0.,0.,83.);
        const FVector Position=AnzuEntryMotion::SeatPath(V,Start,Transfer);
        Origin=Chassis.TransformPosition(Position-FVector(0.,0.,83.));
        const double Turn=FMath::SmoothStep(.0,.182,Transfer)*(1.-FMath::SmoothStep(.32,.72,Transfer));
        const FQuat Entry=Face*FQuat(FVector::UpVector,-FMath::Sign(Start.Y)*(bRace?.92:1.34)*Turn);
        Rotation=FQuat::Slerp(FRotator(0.,OutsideHeading,0.).Quaternion(),Entry,FMath::SmoothStep(.0,.16,Transfer));
    }
    else { Origin.Z+=Arc*(bBike?13.:6.); }
    Walker.SetActorLocation(FMath::Lerp(Outside,V.Pose.GetLocation(),Weight)+FVector(0,0,73.5),false,nullptr,ETeleportType::TeleportPhysics);
    Walker.Figure->SetWorldLocationAndRotation(Origin,Rotation);
    auto& Rig=*Walker.Rig;
    Rig.Driver=this;
    Rig.bDriverView=!Walker.bPhoto && View==EAnzuView::Cockpit;
    Rig.LookAt(Walker.bPhoto && Walker.bGaze && Phase==EAnzuDriveState::Run,Walker.View->GetComponentLocation());
    Rig.ViewScale(View==EAnzuView::Chase?390.f:0.f,Walker.bPhoto || View!=EAnzuView::Chase);
    Rig.DriveBlend=Weight;
    Rig.Pose(TEXT("idle"),Dt,Walker.bUniform,Walker.bNoShoes);
    Rig.Driver=nullptr;
}

void FAnzuRig::AtWheel()
{
    const FAnzuVehicle& V=Driver->Car();
    const auto Chassis=V.Frame->GetComponentTransform();
    const bool bBike=V.Kind==EAnzuVehicle::Bicycle;
    const bool bRace=V.Kind==EAnzuVehicle::Formula;
    const bool bChair=V.Kind==EAnzuVehicle::Chair;
    const float W=DriveBlend;
    const double U=Driver->Transfer;
    const bool bEntry=V.IsCar() && U<1.;
    const FVector Start=Chassis.InverseTransformPosition(Driver->Outside)+FVector(0.,0.,83.);
    const FVector3f Centre=(Joints[5].Position+Joints[9].Position)*.5f;
    const FVector3f Offset=(FVector3f(0,0,83.f)-Centre)*W;
    for (auto& Joint:Joints) { Joint.Position+=Offset; }
    const float Pace=FMath::Clamp(float(FMath::Abs(Driver->Speed)/660.),0.f,1.f);
    const float Stand=bBike?float(Driver->Standing()):0.f;
    const float Lean=bRace?27.f:bBike?-18.f-7.f*Pace-11.f*Stand:V.Kind==EAnzuVehicle::Sports?9.f:bChair?-3.f:4.f;
    const double Duck=bRace?FMath::SmoothStep(.076,.321,U)*(1.-FMath::SmoothStep(.701,.933,U)):
        FMath::SmoothStep(.246,.536,U)*(1.-FMath::SmoothStep(.61,.82,U));
    const double SeatEase=bEntry?FMath::SmoothStep(.672,.939,U):W;
    const double Bow=bEntry?Duck*(bRace?39.:V.Size.Z<135.?36.:27.)+11.*FMath::Sin(UE_DOUBLE_PI*U):14.f*FMath::Sin(UE_PI*W);
    Bend(125,SeatEase*Lean-Bow);
    if (bEntry)
    {
        Rotate(126,FQuat4f(FVector3f::ForwardVector,FMath::Sign(Start.Y)*Duck*(bRace?-.21f:-.33f)));
    }
    if (bBike)
    {
        const float DriveSide=W*Pace*FMath::Cos(V.Pedal);
        Bend(126,-W*(3.f+Stand*1.9f),DriveSide*(1.4f+3.2f*Stand));
        Rotate(126,FQuat4f(FVector3f::ForwardVector,.057f*Stand*DriveSide));
    }
    Bend(127,-SeatEase*Lean*.79f+Bow*.39f,W*Driver->Lock*13.f);
    if (bGaze || !Gaze.Equals(FQuat4f::Identity,.0001f)) { Look(0.f); }
    const auto Local=[&](FVector P){return BodyPoint(Chassis.TransformPosition(P));};
    for (int32 I=0;I<2;++I)
    {
        const float Side=I?1.f:-1.f;
        const int32 Arm=I?233:212,Leg=I?9:5;
        FVector GripPoint=V.Handle(Side,Driver->Lock);
        FVector Foot=V.Seat;
        const float Seated=.41f+Side*(.105f*FMath::Sin(V.Pedal)-.12f*FMath::Cos(V.Pedal));
        const float Stroke=Side*FMath::Sin(V.Pedal);
        const float Angle=.53f+.35f*Stroke-.084f*Side*FMath::Cos(V.Pedal);
        const float Ankle=bBike?FMath::Lerp(Seated,FMath::Tan(Angle),Stand):0.f;
        FVector Forward(1.,0.,0.),Palm(0.,-Side,0.);
        if (bBike)
        {
            Forward=FVector(.82,.75*Side,0.).GetSafeNormal();
            Palm=-FVector::UpVector;
            const double ReachX=12.9*FMath::Cos(Angle)-6.*FMath::Sin(Angle);
            const double Rise=12.9*FMath::Sin(Angle)+6.*FMath::Cos(Angle);
            Foot=V.PedalPoint(Side)+FMath::Lerp(FVector(-7.5,0.,6.4+7.5*Seated),FVector(-ReachX,0.,Rise),double(Stand));
        }
        else if (bChair)
        {
            if (!I) { Palm=-FVector::UpVector; }
            Foot+=FVector(42.,10.7*Side,-34.);
        }
        else
        {
            Forward=FVector(1.,0.,-V.Tilt).GetSafeNormal();
            // The right sole rolls against the throttle, the left against the brake.
            const double Pressure=I?Driver->GasPress:Driver->BrakePress;
            const FVector2D Sole=FMath::Lerp(ShoeRest,ShoePressed,Pressure);
            Foot=V.Accelerator;
            Foot.Y=V.Seat.Y+Side*(Foot.Y-V.Seat.Y);
            Foot.X-=Sole.X;
            Foot.Z+=Sole.Y-(bRace?10.2:13.5);
        }
        if (!bChair)
        {
            const auto Turn=V.Controls(Driver->Lock);
            Forward=Turn.TransformVectorNoScale(Forward);
            Palm=Turn.TransformVectorNoScale(Palm);
        }
        const float HandW=bEntry?AnzuEntryMotion::ReachRail(*Driver,Side,GripPoint,Forward,Palm):W;
        const float FootW=bEntry?FMath::SmoothStep(.01,.147,U):W;
        if (bEntry) { Foot=AnzuEntryMotion::StepIn(V,Start,U,Side,Foot); }
        const FVector3f CentreGrip=Local(GripPoint);
        const FVector3f Along=(Local(GripPoint+Forward)-CentreGrip).GetSafeNormal();
        const FVector3f Inward=(Local(GripPoint+Palm)-CentreGrip).GetSafeNormal();
        const FVector3f Goal=CentreGrip-Along*4.55f-Inward*(bRace?2.48f:2.63f);
        const FVector3f Pole=bRace?FVector3f(.48f,Side*.162f,-1.08f):FVector3f(.33f,-Side*.78f,-1.08f);
        const int32 Wrist=Arm+4;
        Reach(Arm,Arm+2,Wrist,Goal,Pole,HandW);
        const float Settle=bEntry?FMath::SmoothStep(.886,.999,U):FMath::SmoothStep(.91f,1.f,W);
        const FVector3f Residual=Goal-Joints[Wrist].Position;
        const FVector3f Error=FMath::Lerp(Residual.GetClampedToMaxSize(3.2f)*HandW,Residual,Settle);
        if (!Error.IsNearlyZero())
        {
            for (int32 J=Arm;J<=Joints[Arm].Last;++J)
            {
                Joints[J].Position+=Error*FMath::Min(1.f,.3f+.175f*(J-Arm));
            }
        }
        if (HandW>.01f)
        {
            const auto Old=Joints[Wrist].Rotation;
            RelaxHand(Arm,Along,Inward,1.f);
            for (int32 D=0;D<4;++D)
            {
                const int32 K=Wrist+4+D*3;
                Aim(K,K+1,Along*.26f+Inward,1.f);
                Aim(K+1,K+2,-Along+Inward*.64f,1.f);
            }
            const FVector3f Thumb=FVector3f::CrossProduct(Inward,Along)*Side;
            Aim(Wrist+1,Wrist+2,Inward*.92f+Along*.44f+Thumb*.41f,1.f);
            Aim(Wrist+2,Wrist+3,Inward*.36f+Along-Thumb*.16f,1.f);
            Rotate(Wrist,FQuat4f::Slerp(FQuat4f::Identity,Old*Joints[Wrist].Rotation.Inverse(),1.f-HandW));
        }
        const FVector3f Target=Local(Foot);
        FVector3f Knee(-.95f,-Side*.19f,1.16f);
        if (bBike || bChair)
        {
            const FVector3f ToPedal=Target-Joints[Leg].Position;
            Knee=FVector3f(ToPedal.Z,0.f,-ToPedal.X).GetSafeNormal();
        }
        if (bEntry)
        {
            const float Turn=FMath::SmoothStep(.34,.74,U);
            const FVector3f PoleEntry(-.91f,-Side*.16f,.53f);
            Knee=FMath::Lerp(PoleEntry,Knee,Turn);
        }
        Reach(Leg,Leg+1,Leg+2,Target,Knee,FootW);
        Aim(Leg+2,Leg+3,FVector3f(-1.f,-Side*(bBike?.018f:.057f),bBike?-Ankle:-.21f),FootW);
        if (V.IsCar())
        {
            const float Plant=FMath::SmoothStep(bRace?.775:.57,bRace?.93:.84,U);
            const FQuat4f SolePose(FVector3f::RightVector,float(FAnzuDrive::ShoePitch(I?Driver->GasPress:Driver->BrakePress)));
            Rotate(Leg+2,FQuat4f::Slerp(FQuat4f::Identity,SolePose*Joints[Leg+2].Rotation.Inverse(),Plant));
        }
    }
}

void FAnzuDrive::Camera(AAnzuWalker& Walker,const FAnzuDriverInput& Input,double Weight,double Dt)
{
    const auto& V=Car();
    const bool bRace=V.Kind==EAnzuVehicle::Formula;
    const bool bCabin=View==EAnzuView::Cockpit;
    Walker.Figure->SetVisibility(true);
    const FTransform& Chassis=V.Pose;
    if (Input.bRecenter) { Gaze=Pitch=0.; }
    else
    {
        Gaze=FRotator::NormalizeAxis(Gaze+Input.X*.165);
        Pitch=FMath::Clamp(Pitch+Input.Y*.155,bCabin?-70.:-55.,73.);
    }
    FVector Eye,Target;
    const double Rush=FMath::Clamp(FMath::Abs(Speed)/5520.,0.,1.);
    double Angle=82.+Rush*9.+BoostEffect()*19.;
    if (bCabin)
    {
        const bool bBike=V.Kind==EAnzuVehicle::Bicycle;
        const double Height=bRace?54.5:bBike?52.:V.Kind==EAnzuVehicle::Sports?57.:V.HasDoor()?59.:50.;
        const double Ahead=bRace?-14.:bBike?12.:V.Kind==EAnzuVehicle::Sports?-2.:V.HasDoor()?1.:7.;
        const FTransform DriverFrame=V.Frame->GetComponentTransform();
        const double Stand=bBike?Standing():0.;
        const FVector Lift(8.5*Stand,Stand*.44*FMath::Cos(V.Pedal),Stand*(5.3+.52*FMath::Cos(2.*V.Pedal)));
        // Lean forward with a downward glance, keeping the collar below the near plane.
        const double LookDown=FMath::SmoothStep(9.,61.,-Pitch);
        const double Lean=LookDown*(bBike?15.:bRace?12.:8.5);
        Eye=DriverFrame.TransformPosition(V.Seat+FVector(Ahead+Lean,0.,Height-LookDown*2.5)+Lift);
        const double Depression=bRace?13.5:bBike?30.+10.*Stand:V.HasDoor()?14.:32.;
        const FRotator Rotation(FMath::Clamp(Pitch-Depression,bBike?-82.:-80.,75.),Gaze,0.);
        Target=Eye+DriverFrame.TransformVectorNoScale(Rotation.Vector())*200.;
        Angle=bBike?111.:V.IsCar()?103.:107.+BoostEffect()*7.;
    }
    else if (View==EAnzuView::Passenger)
    {
        const FVector Local=V.HasDoor()?FVector(V.Seat.X+38.,-V.Seat.Y-3.,V.Seat.Z+53.):FVector(68.,-103.,168.);
        Eye=Chassis.TransformPosition(Local);
        const FVector Focus=Chassis.TransformPosition(V.Seat+FVector(bRace?-7.:9.,0.,42.));
        FRotator Sight=(Focus-Eye).Rotation();
        Sight.Yaw+=Gaze;
        Sight.Pitch=FMath::Clamp(Sight.Pitch+Pitch,-85.,85.);
        Target=Eye+Sight.Vector()*100.;
        Angle=bRace?56.:81.;
    }
    else
    {
        const double Boarding=1.-FMath::SmoothStep(.67,1.,Transfer);
        const double Side=Chassis.InverseTransformPosition(Outside).Y<0.?-1.:1.;
        const double Yaw=Chassis.Rotator().Yaw+Gaze-Boarding*Side*(bRace?74.:69.);
        const double Range=V.IsCar()?V.Size.X*.51+383.+Rush*81.:V.Size.X*.46+298.+BoostEffect()*64.;
        Target=Chassis.TransformPosition({V.IsCar()?47.:12.,0.,V.IsCar()?V.Size.Z*.64:V.Seat.Z+19.+Standing()*5.});
        const FVector Focus=Walker.Figure->GetComponentLocation()+Chassis.GetUnitAxis(EAxis::Z)*(bRace?92.:104.);
        Target=FMath::Lerp(Target,Focus,Boarding*(V.IsCar()?.81:.36));
        Eye=Target-FRotator(Pitch-(V.IsCar()?15.:13.)-Boarding*(bRace?4.5:1.2)+.24*Chassis.Rotator().Pitch,Yaw,0.).Vector()*
            FMath::Lerp(Range,bRace?351.:319.,Boarding);
        FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuChase),false,&Walker);
        Q.AddIgnoredComponent(V.Shell.Get());
        FHitResult Hit;
        FVector Safe=Eye;
        bool bClipped=false;
        const FBox SightLine(Target.ComponentMin(Eye)-FVector(22.),Target.ComponentMax(Eye)+FVector(22.));
        for (const auto& Hedge:CameraHedges)
        {
            if (!Hedge.Intersect(SightLine)) { continue; }
            FVector Touch,Normal;
            float Time=0.f;
            if (FMath::LineExtentBoxIntersection(Hedge,Target,Safe,FVector(22.),Touch,Normal,Time))
            {
                Safe=FMath::Lerp(Target,Safe,FMath::Max(0.f,Time-.026f));
                bClipped=true;
            }
        }
        if (Walker.GetWorld()->SweepSingleByChannel(Hit,Target,Safe,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(13.),Q))
        {
            Safe=Hit.Location;
            bClipped=true;
        }
        if (bClipped)
        {
            if (FVector::Dist(Target,Safe)<V.Size.X*.58)
            {
                const FVector Raised=Target+FVector(0,0,Range*.76);
                FHitResult Roof;
                Eye=Walker.GetWorld()->SweepSingleByChannel(Roof,Target,Raised,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(12.),Q)?Safe:Raised-FRotator(0,Yaw,0).Vector()*41.;
            }
            else { Eye=Safe; }
        }
        Angle-=Boarding*13.;
    }
    auto Rotation=(Target-Eye).Rotation();
    if (bCabin) { Rotation.Roll=Chassis.Rotator().Roll+FMath::RadiansToDegrees(Tilt)*.76; }
    if (Phase==EAnzuDriveState::Board || Phase==EAnzuDriveState::Leave)
    {
        const bool Leaving=Phase==EAnzuDriveState::Leave;
        const bool BeginExit=Leaving && Transfer>.815;
        const double Ease=BeginExit?FMath::SmoothStep(.815,1.,Transfer):1.-FMath::SmoothStep(0.,.244,Transfer);
        if (Ease>0.)
        {
            FTransform Endpoint=BeginExit?LeaveView:OnFoot;
            float EndAngle=BeginExit?LeaveFOV:WalkingFOV;
            if (Leaving && !BeginExit)
            {
                const FVector Root=Outside+FVector(0.,0.,107.);
                const FRotator R(-11.,OutsideHeading+180.,0.);
                FVector Goal=Root-R.Vector()*Walker.Range;
                FHitResult Hit;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuStepOut),false,&Walker);
                if (Walker.GetWorld()->SweepSingleByChannel(Hit,Root,Goal,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(7.),Q))
                {
                    Goal=Hit.Location;
                }
                Endpoint=FTransform(R,Goal);
                EndAngle=84.f;
            }
            Eye=FMath::Lerp(Eye,Endpoint.GetLocation(),Ease);
            Rotation=FQuat::Slerp(Rotation.Quaternion(),Endpoint.GetRotation(),Ease).Rotator();
            Angle=FMath::Lerp(Angle,double(EndAngle),Ease);
        }
    }
    Walker.View->SetWorldLocationAndRotation(Eye,Rotation);
    Walker.View->SetFieldOfView(Angle);
}
