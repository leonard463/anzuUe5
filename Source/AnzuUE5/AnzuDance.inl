if (bFan)
{
    const float Mirror=Shot==AnzuPair::Sanwei && bAnri?-1.f:1.f;
    const float DanceCount=FMath::Fmod(Time,2.f)*2.f;
    const float Beat=2.f*UE_PI*DanceCount;
    const float Rock=FMath::Sin(.5f*Beat+.21f);
    const float Sink=.5f-.5f*FMath::Cos(Beat+.31f);
    const float Accent=.5f-.5f*FMath::Cos(.25f*Beat-.48f);
    const float Stroke=Beat+.43f*(1.f-FMath::Cos(Beat));
    const float Out=.5f-.5f*FMath::Cos(Stroke);
    const float Up=FMath::Sin(Stroke);
    const FVector3f DanceOffset(1.1f+1.9f*Sink,Mirror*6.8f*Rock,-5.2f-(5.2f+1.8f*Accent)*Sink);
    for (auto& Joint:Joints) Joint.Position+=DanceOffset;
    for (int32 Leg:{5,9})
    {
        const float Side=Leg==5?1.f:-1.f;
        const float Heel=FMath::Square(FMath::Max(0.f,-Mirror*Side*Rock));
        const FQuat4f Flat=Joints[Leg+2].Rotation;
        FVector3f Goal=Joints[Leg+2].Position-DanceOffset;
        Goal.Y=20.f*Side;
        Goal.Z+=1.55f*Heel;
        Reach(Leg,Leg+1,Leg+2,Goal,{-1.f,.65f*Side,0.f},1.f);
        const FQuat4f Foot=FQuat4f(FVector3f::UpVector,-Side*.16f)*FQuat4f(FVector3f::RightVector,-.15f*Heel);
        Rotate(Leg+2,Foot*Flat*Joints[Leg+2].Rotation.Inverse());
    }
    const float Lean=Mirror*FMath::Sin(.5f*Beat-.45f);
    Rotate(125,FQuat4f(FVector3f::ForwardVector,.088f*Lean));
    Bend(125,-3.5f-5.2f*Sink,Mirror*(4.5f-10.f*Out));
    Bend(126,1.7f+1.6f*Up,Mirror*6.2f*FMath::Cos(.5f*Beat));
    Rotate(128,FQuat4f(FVector3f::ForwardVector,-.158f*Lean));
    Bend(128,3.7f+3.4f*Sink-2.f*Up,Mirror*(4.6f*Out-3.4f*Rock));

    const auto& Head=Joints[128];
    const FQuat4f Facing=Head.Rotation;
    Look(Dt);
    const float TurnAngle=Facing.AngularDistance(Head.Rotation);
    if (TurnAngle>.4f)
    {
        const FQuat4f Limited=FQuat4f::Slerp(Facing,Head.Rotation,.4f/TurnAngle);
        Rotate(128,Limited*Head.Rotation.Inverse());
    }
    const auto HeadAxis=[&Head](float X,float Y,float Z)
    {
        return Head.Rotation.RotateVector({X,Y,Z});
    };
    constexpr int32 CoverArm=212;
    const int32 CoverWrist=CoverArm+4;
    const FVector3f Cover=Head.Position+HeadAxis(-13.86f,6.55f,-.65f);
    Reach(CoverArm,CoverArm+2,CoverWrist,Cover,{.16f,.67f,-1.f},1.f);
    RelaxHand(CoverArm,HeadAxis(.055f,-.81f,.59f),HeadAxis(1.f,0.f,-.12f),.68f);
    Reach(CoverWrist+4,CoverWrist+5,CoverWrist+6,Head.Position+HeadAxis(-11.8f,-1.65f,4.95f),HeadAxis(-1.f,0.f,.18f),1.f);
    Reach(CoverWrist+1,CoverWrist+2,CoverWrist+3,Head.Position+HeadAxis(-11.42f,3.13f,4.56f),HeadAxis(.15f,.75f,.32f),1.f);

    constexpr int32 FreeArm=233;
    const FVector3f Shoulder=Joints[FreeArm].Position;
    const FVector3f Elbow=Joints[FreeArm+2].Position;
    const float ArmLength=(Elbow-Shoulder).Size()+(Joints[FreeArm+4].Position-Elbow).Size();
    const float SweepPhase=Beat-.10f*FMath::Sin(2.f*Beat);
    const float Sweep=-FMath::Cos(SweepPhase);
    const float Flick=-FMath::Cos(SweepPhase-.42f);
    const float ArmYaw=.06f+.16f*Sweep;
    const FVector3f ArmAxis=FVector3f(-FMath::Cos(ArmYaw),-FMath::Sin(ArmYaw),-.075f).GetSafeNormal();
    const FVector3f FanWrist=Shoulder+ArmAxis*(ArmLength-.18f);
    Reach(FreeArm,FreeArm+2,FreeArm+4,FanWrist,{0.f,-.35f,-1.f},1.f);
    const float HandYaw=ArmYaw+.32f*Flick;
    const FVector3f Fingers(-FMath::Cos(HandYaw),-FMath::Sin(HandYaw),0.f);
    const FVector3f Palm(Fingers.Y,-Fingers.X,0.f);
    RelaxHand(FreeArm,Fingers,Palm,.035f);
}
else
{
    const float Beat=FMath::Fmod(Time,1.92f)*(2.f*UE_PI/1.92f);
    const float Wave=FMath::Sin(Beat*2.f);
    const float TorsoRoll=FMath::Sin(Beat*2.f-.48f);
    const float Pulse=.5f-.5f*FMath::Cos(Beat*4.f);
    const FVector3f DanceOffset(0.f,3.6f*Wave,-1.3f-3.f*Pulse);
    for (auto& Joint:Joints) Joint.Position+=DanceOffset;
    for (int32 Leg:{5,9})
    {
        const float Side=Leg==5?1.f:-1.f;
        const float Heel=FMath::Square(FMath::Max(0.f,-Side*Wave));
        const FQuat4f Flat=Joints[Leg+2].Rotation;
        const auto Goal=Joints[Leg+2].Position-DanceOffset+FVector3f(0,Side*2.2f,.94f*Heel);
        Reach(Leg,Leg+1,Leg+2,Goal,FVector3f(-1,.25f*Side,0),1.f);
        Rotate(Leg+2,FQuat4f(FVector3f::RightVector,-.12f*Heel)*Flat*Joints[Leg+2].Rotation.Inverse());
    }
    Rotate(125,FQuat4f(FVector3f::ForwardVector,.073f*TorsoRoll));
    Rotate(126,FQuat4f(FVector3f::UpVector,.145f*FMath::Cos(Beat*2.f)));
    Rotate(128,FQuat4f(FVector3f::ForwardVector,-.161f*TorsoRoll));
    Rotate(128,FQuat4f(FVector3f::UpVector,-.096f*Wave));
    Bend(128,2.6f*FMath::Cos(Beat*4.f-.48f));
    const float Spin=Beat*3.f+.33f*FMath::Sin(Beat*2.f);
    const float C=FMath::Cos(Spin),S=FMath::Sin(Spin);
    const FVector3f Hub=Joints[126].Position+FVector3f(-29.6f+2.3f*Pulse,12.f*TorsoRoll,13.5f+6.7f*FMath::Sin(Beat));
    for (int32 Arm:{212,233})
    {
        const float Side=Arm==212?1.f:-1.f;
        const auto Wrist=Hub+FVector3f(3.7f*C,1.68f,3.7f*S)*Side;
        Reach(Arm,Arm+2,Arm+4,Wrist,FVector3f(.25f,Side,-.58f),1.f);
        const FVector3f Along=FVector3f(-.94f+.36f*C*Side,-.19f*Side+.69f*C,.97f*S*Side+.19f).GetSafeNormal();
        const float Twist=Side*(1.56f*S+.27f*C);
        const FVector3f Roll=FVector3f(.12f,FMath::Sin(Twist),-FMath::Cos(Twist));
        RelaxHand(Arm,Along,Roll,.165f);
        const int32 W=Arm+4;
        const auto Pinch=(Joints[W+3].Position+Joints[W+6].Position)*.5f+Along*.38f;
        Aim(W+4,W+5,Pinch-Joints[W+4].Position,1.f);
        Aim(W+5,W+6,Pinch-Joints[W+5].Position,1.f);
        Aim(W+1,W+2,Pinch-Joints[W+1].Position,1.f);
        Aim(W+2,W+3,Pinch-Joints[W+2].Position,1.f);
    }
}
for (int32 Arm:{212,233})
{
    const auto Hand=Joints[Arm+4].Rotation;
    const auto& Lower=Joints[Arm+2];
    const auto Axis=(Joints[Arm+4].Position-Lower.Position).GetSafeNormal();
    const float Turn=(Hand*Lower.Rotation.Inverse()).GetTwistAngle(Axis);
    const float Soft=FMath::Sin(Turn)*.52f;
    Rotate(Arm+3,FQuat4f(Axis,Soft));
    Rotate(Arm+4,Hand*Joints[Arm+4].Rotation.Inverse());
}
