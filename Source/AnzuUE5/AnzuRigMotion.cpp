#include "AnzuRig.h"

namespace AnzuMotion
{
    float Ease(float T,float A,float B) { return FMath::SmoothStep(A,B,T); }
    bool Striding(FName N) { return N==TEXT("walk") || N==TEXT("run"); }
    bool Flying(FName N) { return N==TEXT("jump") || N==TEXT("flip"); }
    FQuat4f Bank(float Degrees) { return FQuat4f(FVector3f::ForwardVector,FMath::DegreesToRadians(Degrees)); }
}

void FAnzuRig::Locomotion(FVector Velocity,float Heading,bool bFalling,float FlipTime,float Dt)
{
    using namespace AnzuMotion;
    Move.Strike=INDEX_NONE;
    Move.bPaused=Dt<=0;
    if (Move.bPaused) { return; }
    const float Speed=Velocity.Size2D();
    const float Turn=Move.bReady?FMath::FindDeltaAngleDegrees(Move.Yaw,Heading)/Dt:0.f;
    const float Acceleration=Move.bReady?(Speed-Move.Speed)/Dt:0.f;
    auto Chase=[Dt](float& V,float Target,float Rate)
    {
        V=FMath::Lerp(V,Target,1.f-FMath::Exp(-Rate*Dt));
    };
    Chase(Move.Turn,FMath::Clamp(Turn/292.f,-1.f,1.f),13.f);
    Chase(Move.Drive,FMath::Clamp(Acceleration/2000.f,-1.f,1.f),14.f);
    const float Brake=!bFalling?Ease(-Acceleration,460,1800)*Ease(Move.Speed,40,265):0.f;
    Chase(Move.Brake,Brake,Brake>Move.Brake?23.f:9.f);
    const float PreviousLead=.82f*FMath::Lerp(.208f,.132f,Move.Run);
    const FVector3f Axis=Yielding && Speed>8.f
        ?FVector3f(FRotator(0,Heading,0).UnrotateVector(Velocity).GetSafeNormal2D())
        :FVector3f(-1.f,0.f,0.f);
    Move.StrideAxis=FMath::Lerp(Move.StrideAxis,Axis,1.f-FMath::Exp(-23.f*Dt));
    Chase(Move.Run,Ease(Speed,189,524),18.f);
    Chase(Move.Weight,Ease(Speed,10,154),Speed>Move.Speed?20.f:12.f);
    if (Move.Run<.0001f) { Move.Run=0; }
    Move.Distance=FMath::Lerp(118.f,252.f,Move.Run);
    if (!bFalling && Mounted<=0 && Speed>10)
    {
        const float Rate=FMath::Min(Speed/Move.Distance,2.55f);
        // Same alternating support windows as Footing(). Cross the leading
        // edge once even if a frame spans the first few ms of contact.
        const float Advance=Dt*Rate;
        const float Lead=.82f*FMath::Lerp(.208f,.132f,Move.Run);
        if (!Move.bAir && Advance<.5f && Speed>28.f)
        {
            for (int32 Side=0;Side<2;++Side)
            {
                const float Until=(Side?1.f:.5f)-PreviousLead-Move.Cycle;
                const float Ahead=Until>0.f?Until:Until+1.f;
                if (Ahead<=Advance+Lead-PreviousLead) Move.Strike=Side;
            }
        }
        Move.Cycle=FMath::Frac(Move.Cycle+Advance);
    }
    if (bFalling)
    {
        Move.AirTime=Move.bAir?Move.AirTime+Dt:0.f;
        Move.Impact=0;
        for (auto& Foot:Move.Feet) { Foot.bFixed=false; }
        FloorDelta[0]=FloorDelta[1]=0;
    }
    else if (Move.bAir)
    {
        Move.Impact=Ease(-Move.Vertical,65,640);
        Move.LandingTime=0.f;
        Move.Cycle=Move.Cycle>.25f && Move.Cycle<.75f?.46f:.96f;
    }
    Move.LandingTime+=Dt;
    Move.Compression=Move.Impact*Ease(Move.LandingTime,0,.089f)*(1-Ease(Move.LandingTime,.09f,.373f));
    Move.Speed=Speed;
    Move.Yaw=Heading;
    Move.Vertical=Velocity.Z;
    Move.bAir=bFalling;
    Move.Flip=FlipTime;
    Move.Tuck=Ease(FlipTime,.02f,.18f)*(1-Ease(FlipTime,.437f,.674f));
    Move.bReady=true;
}

// Blend bone orientations, then restore each segment's authored length.
// Capture the current result again on interruption, including halfway through a fade.
void FAnzuRig::EasePose(FName Prior,float Dt)
{
    using namespace AnzuMotion;
    const bool bSameCycle=(Striding(Prior) && Striding(State)) || (Prior==TEXT("flip") && State==TEXT("jump"));
    if (bHavePose && Prior!=State && !bSameCycle)
    {
        SwitchLength=ActiveShot?.46f:State==TEXT("flip")?.097f:Flying(State)?.14f:Flying(Prior)?.154f:
            Striding(State)?.135f:Striding(Prior)?.215f:.18f;
        SwitchTime=0;
        FromOrigin=LastOrigin;
        FromGroove=LastGroove;
        for (auto& J:Joints) { J.FromRotation=J.LastRotation; }
    }
    const auto& G=Joints[Groove];
    const auto& Parent=Joints[G.Parent];
    LastGroove=Parent.Rotation.UnrotateVector(G.Position-Parent.Position);
    LastOrigin=Joints[0].Position;
    if (!Move.bPaused || (!Striding(State) && !Flying(State))) { SwitchTime+=Dt; }
    if (SwitchTime<SwitchLength)
    {
        const float A=Ease(SwitchTime,0,SwitchLength);
        LastOrigin=FMath::Lerp(FromOrigin,LastOrigin,A);
        LastGroove=FMath::Lerp(FromGroove,LastGroove,A);
        for (int32 I=0;I<Joints.Num();++I)
        {
            auto& J=Joints[I];
            J.Rotation=FQuat4f::Slerp(J.FromRotation,J.Rotation,A);
            J.Position=J.Parent<0?LastOrigin:
                Joints[J.Parent].Position+Joints[J.Parent].Rotation.RotateVector(I==Groove?LastGroove:J.Local);
        }
    }
    for (auto& J:Joints) { J.LastRotation=J.Rotation; }
    bHavePose=true;
}

void FAnzuRig::GroundPose(bool bStriding)
{
    using namespace AnzuMotion;
    const float Weight=bStriding?Move.Weight:0.f;
    const float Run=Move.Run;
    const float SwingPhase=2.f*UE_PI*Move.Cycle;
    const float Beat=FMath::Sin(SwingPhase)*Weight;
    const float Lean=Move.Turn*Weight*(4.5f+6.5f*Run);
    const float Flex=Move.Compression;
    const float Stop=Move.Brake;
    const float Forward=Weight*(1.65f+1.15f*Run)+Move.Drive*5.3f+Flex*12.f+Stop*2.4f;
    const float Roll=Lean-.92f*Beat;
    const float Twist=Beat*(2.1f+Run)+Move.Turn*Weight*5.f;
    const float Chest=FMath::Sin(BreezeTime*2.18f)*(.46f+.65f*Weight);
    const FVector3f Offset(-1.1f*Move.Drive+.9f*Stop,-.21f*Lean,
        -2.8f*Stop-.8f*Weight-.068f*FMath::Abs(Lean));
    for (auto& J:Joints) { J.Position+=Offset; }
    Rotate(125,Bank(Roll));
    Bend(125,-Forward+Chest,-Twist);
    Bend(126,-.21f*Forward-.34f*Chest,-.37f*Twist);
    Bend(127,.79f*Forward-.54f*Chest,Twist*1.05f);
    Rotate(127,Bank(-.63f*Roll));
    for (const int32 Arm:{212,233})
    {
        const float Side=Arm==212?1.f:-1.f;
        const float Sweep=-Side*Weight*FMath::Sin(SwingPhase-.33f);
        const float Elbow=Side*Weight*FMath::Sin(SwingPhase-.75f);
        Bend(Arm,(2.4f+4.1f*Run)*Sweep-6.f*Stop-15.f*Flex+.63f*Forward);
        Bend(Arm+2,(3.5f+4.f*Run)*Weight-Elbow*3.4f+5.f*Stop+9.f*Flex);
        Bend(Arm+4,Elbow*3.2f-3.7f*Flex,-2.6f*Side*Weight);
        Rotate(Arm,Bank(Side*(Weight+4.f*Stop+6.f*Flex)+.38f*Lean));
    }
}

void FAnzuRig::AirPose()
{
    using namespace AnzuMotion;
    const float V=Move.Vertical;
    const float Falling=1.f-Ease(V,-463,53),Apex=1.f-Ease(FMath::Abs(V),0,386);
    const float Launch=Ease(V,120,493),Tuck=Move.Tuck;
    const float Run=Move.Run;
    if (bAnri)
    {
        const float Lift=1.f-Falling;
        const float Turn=Move.Tuck;
        const float ReachUp=FMath::Max(Apex,Launch);
        Bend(125,-6.f*Launch-3.5f*Falling+4.f*Turn,8.f*Lift-14.f*Turn);
        Bend(126,2.f*Lift,-5.f*Lift);
        Bend(127,3.f*Launch-3.f*Falling,8.f*Turn);
        Rotate(125,Bank(-4.f*Lift+5.5f*Turn+Move.Turn*2.f));
        for (const int32 Leg:{5,9})
        {
            const bool Left=Leg==5;
            const float Side=Left?1.f:-1.f;
            const int32 Arm=Left?212:233;
            const FVector3f Push=Left?FVector3f(-12.f-5.f*Run,1.4f,-58.f+7.f*Apex):
                FVector3f(28.f+3.f*Run,-4.2f,-47.f+5.f*Apex);
            const FVector3f Spin=Left?FVector3f(1.f,1.4f,-66.f):FVector3f(19.f,-3.2f,-39.f);
            const FVector3f Land(4.f*Side,Side*1.1f,-69.6f);
            const FVector3f Step=FMath::Lerp(FMath::Lerp(Push,Land,Falling),Spin,Turn);
            Reach(Leg,Leg+1,Leg+2,Joints[Leg].Position+Step,FVector3f(-1.f,-Side*.075f,0),1.f);
            Aim(Leg+2,Leg+3,FVector3f(-1,-Side*.085f,-.83f-(Left?.54f:1.06f)*Lift-.4f*Turn),1.f);
            const FVector3f Open(-.12f,.86f*Side,-.91f+.75f*ReachUp+Side*.21f);
            const FVector3f Sweep=Left?FVector3f(-.21f,.82f,.59f):FVector3f(-.39f,-.64f,.81f);
            const FVector3f Fore(-.72f,Side*.38f,-.75f+1.42f*ReachUp);
            const FVector3f Arc=Left?FVector3f(-.58f,-.52f,.73f):FVector3f(-.32f,.51f,.92f);
            Aim(Arm,Arm+2,FMath::Lerp(Open,Sweep,Turn),.97f);
            Aim(Arm+2,Arm+4,FMath::Lerp(Fore,Arc,Turn),.97f);
            Aim(Arm+4,Arm+11,FMath::Lerp(Fore,FVector3f(-.47f,-Side*.9f,.35f),Turn),.8f);
        }
        return;
    }
    const float AirLean=-4.6f*Launch-3.2f*Run-5.5f*Falling-5.f*(1-Ease(Move.AirTime,0,.24f));
    Bend(125,AirLean-21.f*Tuck,4.8f*(Launch-Falling)*(1.f-Tuck));
    Bend(126,-11.f*Tuck);
    Bend(127,-14.f*Tuck-AirLean*.5f-3.6f*Falling);
    Rotate(125,Bank(2.45f*Move.Turn*(1.f-Tuck)));
    for (const int32 Leg:{5,9})
    {
        const bool bLeft=Leg==5;
        const float Side=bLeft?1.f:-1.f;
        const int32 Arm=bLeft?212:233;
        const FVector3f Hip=Joints[Leg].Position;
        const float Trailing=bLeft?16.f+3.f*Run:-10.f;
        const float FreeLength=bLeft?56.f-6.f*Run:51.f+5.f*Launch;
        const float Fan=FMath::Lerp(5.8f,1.45f,Falling);
        const FVector3f Open(FMath::Lerp(Trailing,Side*6.f,Falling),Side*Fan,
            -FMath::Lerp(FreeLength-5.2f*Apex,69.8f,Falling));
        const FVector3f Fold(7.f+Side*2.f,Side*6.1f,-29.f-Side*2.f);
        const float Inward=FMath::Lerp(FMath::Lerp(.22f,.095f,Falling),.179f,Tuck);
        const FVector3f KneePole(-1.f,-Side*Inward,0);
        Reach(Leg,Leg+1,Leg+2,Hip+FMath::Lerp(Open,Fold,Tuck),KneePole,1.f);
        const float Toe=FMath::Lerp(1.47f+.26f*Side,.82f,Falling)+Tuck*.22f;
        Aim(Leg+2,Leg+3,FVector3f(-1,-Side*(.11f+.104f*(1.f-Falling)+.035f*Tuck),-Toe),1.f);
        const FVector3f RiseArm=bLeft?FVector3f(-.37f,.43f,.94f):FVector3f(-.62f,-.63f,.25f);
        const FVector3f Balance(.16f*Side,Side*(.91f-.36f*Falling),-.25f-.58f*Falling);
        const float Spread=1.f-Ease(V,8,373);
        Aim(Arm,Arm+2,FMath::Lerp(RiseArm,Balance,Spread),.71f+.23f*Spread);
        Aim(Arm+2,Arm+4,FMath::Lerp(FVector3f(-.75f,.22f*Side,.85f),
            FVector3f(-.34f,Side*.55f,-.38f-.58f*Falling),Spread),.65f+.28f*Spread);
        if (Tuck>0.f)
        {
            const FVector3f Knee=Joints[Leg+1].Position;
            const FVector3f Palm=Knee+FVector3f(1.f,Side*8.1f,3.4f);
            Reach(Arm,Arm+2,Arm+4,Palm,FVector3f(.25f,Side*.82f,-.66f),Tuck);
            Aim(Arm+4,Arm+11,FVector3f(.31f,-Side*.21f,-.88f),Tuck);
        }
    }
}

void FAnzuRig::Somersault()
{
    // The exported flip has a tucked stance but no root spin. Forward is local -X.
    if (Move.Flip<=0.f || Move.Flip>=.68f) { return; }
    const float P=Move.Flip/.68f;
    const float Phase=FMath::Lerp(P,AnzuMotion::Ease(P,0,1),.84f);
    const FQuat4f Roll(bAnri?FVector3f::UpVector:FVector3f::RightVector,-2.f*UE_PI*Phase);
    const FVector3f Center=bAnri?Joints[4].Position:FVector3f(-7.f*Move.Tuck,0,83.f-6.5f*Move.Tuck);
    for (auto& J:Joints)
    {
        J.Position=Center+Roll.RotateVector(J.Position-Center);
        J.Rotation=Roll*J.Rotation;
    }
}
