#include "AnzuRest.h"
#include "AnzuRig.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Math/RotationMatrix.h"

namespace AnzuPose
{
    float Ease(float T,float Start,float End) { return FMath::SmoothStep(Start,End,T); }
    FVector3f D(float X,float Y,float Z) { return FVector3f(Z,X,Y); }
    FQuat4f Euler(float X,float Y,float Z=0.f)
    {
        return FQuat4f(FVector3f::UpVector,FMath::DegreesToRadians(Y))
            *FQuat4f(FVector3f::RightVector,FMath::DegreesToRadians(X))
            *FQuat4f(FVector3f::ForwardVector,FMath::DegreesToRadians(Z));
    }
    FVector3f Arc(FVector3f From,FVector3f To,float U)
    {
        const FQuat4f Q=FQuat4f::FindBetweenVectors(From,To);
        return FQuat4f::Slerp(FQuat4f::Identity,Q,U).RotateVector(From);
    }
}

void FAnzuRig::SetMood(int32 Number)
{
    Expression=Number>=4 && Number<=9?FName(*FString::Printf(TEXT("mood%d"),Number)):NAME_None;
}

void FAnzuRig::LookAt(bool bEnable,FVector CameraWorld)
{
    bGaze=bEnable;
    Eye=CameraWorld;
}

FTransform FAnzuRig::JointWorld(int32 Index) const
{
    const auto& J=Joints[Index];
    return FTransform(FQuat(J.Rotation),FVector(J.Position))*Body->GetComponentTransform();
}

FVector FAnzuRig::Grip() const
{
    return FMath::Lerp(JointWorld(237).GetLocation(),JointWorld(244).GetLocation(),1.35)+Body->GetUpVector()*4.3;
}

FVector3f FAnzuRig::BodyPoint(FVector World) const
{
    return FVector3f(Body->GetComponentTransform().InverseTransformPosition(World));
}

void FAnzuRig::Rotate(int32 Id,FQuat4f Delta)
{
    const auto& Root=Joints[Id];
    Delta.Normalize();
    for (int32 I=Id;I<=Root.Last;++I)
    {
        auto& J=Joints[I];
        J.Rotation=(Delta*J.Rotation).GetNormalized();
        if (I!=Id) { J.Position=Root.Position+Delta.RotateVector(J.Position-Root.Position); }
    }
}

void FAnzuRig::Bend(int32 Id,float Pitch,float Yaw)
{
    if (FMath::Abs(Pitch)+FMath::Abs(Yaw)>.0001f) { Rotate(Id,AnzuPose::Euler(Pitch,Yaw)); }
}

void FAnzuRig::Aim(int32 Id,int32 Tip,FVector3f Direction,float Weight)
{
    if (Weight<=0.f || Direction.IsNearlyZero()) { return; }
    const FQuat4f Delta=FQuat4f::FindBetweenVectors(Joints[Tip].Position-Joints[Id].Position,Direction);
    Rotate(Id,FQuat4f::Slerp(FQuat4f::Identity,Delta,Weight));
}

void FAnzuRig::Reach(int32 Id,int32 Middle,int32 Tip,FVector3f Target,FVector3f Pole,float Weight)
{
    if (Weight<=0.f) { return; }
    const FVector3f A=Joints[Id].Position,B=Joints[Middle].Position,C=Joints[Tip].Position;
    const float L=(B-A).Size(),M=(C-B).Size();
    const FVector3f Axis=(Target-A).GetSafeNormal();
    const float Dist=FMath::Clamp((Target-A).Size(),FMath::Abs(L-M)+.1f,L+M-.1f);
    const float X=(Dist*Dist+L*L-M*M)/(2.f*Dist);
    const FVector3f Normal=FVector3f::VectorPlaneProject(Pole,Axis).GetSafeNormal();
    const FVector3f Elbow=A+Axis*X+Normal*FMath::Sqrt(FMath::Max(0.f,L*L-X*X));
    Aim(Id,Middle,Elbow-A,Weight);
    Aim(Middle,Tip,A+Axis*Dist-Joints[Middle].Position,Weight);
}

void FAnzuRig::Look(float Dt)
{
    auto& Head=Joints[128];
    FQuat4f Desired=FQuat4f::Identity;
    if (bGaze)
    {
        const FVector3f Local=Head.Rotation.UnrotateVector((BodyPoint(Eye)-Head.Position).GetSafeNormal());
        const float Yaw=FMath::RadiansToDegrees(FMath::Atan2(-Local.Y,-Local.X));
        const float Pitch=FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Local.Z,-1.f,1.f)));
        const float Weight=1.f-AnzuPose::Ease(FMath::Abs(Yaw),102,157);
        Desired=AnzuPose::Euler(FMath::Clamp(Pitch,-29.f,32.f)*Weight,FMath::Clamp(Yaw,-62.f,62.f)*Weight);
    }
    Gaze=FQuat4f::Slerp(Gaze,Desired,Dt>0.f?1.f-FMath::Exp(-11.f*Dt):1.f);
    Rotate(128,Head.Rotation*Gaze*Head.Rotation.Inverse());
}

void FAnzuRig::Throw(float Ready,float Windup,float Release)
{
    Hold=FMath::Clamp(Ready,0.f,1.f);
    Swing=FMath::Max(0.f,Windup)+FMath::Max(0.f,Release);
}

void FAnzuRig::Launch()
{
    using namespace AnzuPose;
    if (Toss>=0.f && Toss<.89f)
    {
        const float Draw=Ease(Toss,.16f,.32f),Flick=Ease(Toss,.31f,.46f);
        const float W=Ease(Toss,0,.19f)*(1-Ease(Toss,.55f,.89f));
        auto Path=[&](FVector3f First,FVector3f Low,FVector3f High)
        {
            return Arc(Arc(First,Low,Draw),High,Flick);
        };
        Bend(125,(-2+9*Draw-11*Flick)*W,(12*Draw-21*Flick)*W);
        Aim(233,235,Path(D(-.21f,-.94f,-.31f),D(-.47f,-.88f,.24f),D(-.42f,-.31f,-.95f)),W);
        Aim(235,237,Path(D(.46f,.72f,-.66f),D(.11f,-.58f,-.84f),D(.23f,.71f,-.78f)),W);
        Aim(237,244,Path(D(.23f,.37f,-.88f),D(.02f,-.55f,-.91f),D(.18f,.93f,-.32f)),W);
        return;
    }
    if (Swing>=.83f || (Swing<=0.f && Hold<=0.f)) { return; }
    const float Load=Ease(Swing,0,.25f),Lead=Ease(Swing,.255f,.345f);
    const float Snap=Ease(Swing,.31f,.4f),Finish=Ease(Swing,.4f,.58f);
    const float W=FMath::Max(Hold,Load)*(1.f-Ease(Swing,.56f,.83f));
    const float Twist=(31*Load-62*Ease(Swing,.24f,.428f))*W;
    const float Lean=(8*Load-23*Ease(Swing,.29f,.49f))*W;
    Bend(125,Lean,Twist);
    Bend(127,-Lean*.78f,-Twist*.86f);
    auto Path=[&](FVector3f First,FVector3f Back,FVector3f High,FVector3f Release,FVector3f Cross)
    {
        return Arc(Arc(Arc(Arc(First,Back,Load),High,Lead),Release,Snap),Cross,Finish);
    };
    Aim(233,235,Path(D(-.7f,-.46f,-.32f),D(-.62f,.05f,.89f),D(-.7f,.47f,-.56f),D(-.21f,.35f,-1),D(.32f,-.57f,-.78f)),W);
    Aim(235,237,Path(D(-.24f,.81f,-.53f),D(-.23f,.91f,.4f),D(-.19f,.98f,.08f),D(.18f,.18f,-1),D(.73f,-.57f,-.46f)),W);
    Aim(237,244,Path(D(-.32f,.17f,-1),D(-.47f,.36f,.82f),D(-.67f,.9f,.12f),D(.1f,.05f,-1),D(.73f,-.67f,-.21f)),W);
    Aim(212,214,Arc(D(.48f,-.35f,-1),D(.59f,-.59f,.61f),Lead),Load*W);
    Aim(214,216,Arc(D(-.32f,.15f,-1),D(.23f,-1,-.34f),Snap),Load*W);
}

void FAnzuRig::RelaxHand(int32 Arm,FVector3f Along,FVector3f Palm,float Curl)
{
    const int32 Wrist=Arm+4;
    const float Side=Arm==212?1.f:-1.f;
    Along.Normalize();
    Palm=FVector3f::VectorPlaneProject(Palm,Along).GetSafeNormal();
    const FVector3f Axis=Joints[Wrist+7].Rest-Joints[Wrist].Rest;
    const FVector3f Knuckles=(Joints[Wrist+4].Rest-Joints[Wrist+13].Rest)*(-Side);
    const auto Bind=FRotationMatrix44f::MakeFromXZ(Axis,FVector3f::CrossProduct(Axis,Knuckles)).ToQuat();
    const auto PoseQ=FRotationMatrix44f::MakeFromXZ(Along,Palm).ToQuat()*Bind.Inverse();
    Rotate(Wrist,PoseQ*Joints[Wrist].Rotation.Inverse());
    const FVector3f Thumb=FVector3f::CrossProduct(Palm,Along)*(-Side);
    for (int32 I=0;I<4;++I)
    {
        const int32 Id=Wrist+4+3*I;
        const FVector3f Direction=Along+Thumb*(.035f-.034f*I);
        Aim(Id,Id+1,Direction+Palm*Curl*(.58f+.14f*I),1.f);
        Aim(Id+1,Id+2,Direction+Palm*Curl*(1.24f+.24f*I),1.f);
    }
    Aim(Wrist+1,Wrist+2,Along+Thumb*.42f+Palm*.19f,1.f);
    Aim(Wrist+2,Wrist+3,Along+Thumb*.13f+Palm*.32f,1.f);
}

void FAnzuRig::CrouchPose(bool bMoving,bool bWideSkirt)
{
    const FVector3f Shift=bMoving?FVector3f(5.5f,0,-8.f):FVector3f(7.5f,0,-16.8f);
    for (auto& Joint:Joints) { Joint.Position+=Shift; }
    Bend(125,bMoving?-19.f:-26.f);
    Bend(126,bMoving?-6.f:-9.f);
    Bend(127,bMoving?16.f:12.f);

    for (const int32 Leg:{5,9})
    {
        const float Side=Leg==5?1.f:-1.f;
        const auto& Ankle=Joints[Leg+2];
        const FQuat4f Foot=Ankle.Rotation;
        FVector3f Goal=Ankle.Position-Shift;
        Goal.Y=Side*(bMoving?10.5f:11.f);
        const FVector3f Axis=(Goal-Joints[Leg].Position).GetSafeNormal();
        const FVector3f Front=FVector3f::CrossProduct(FVector3f::RightVector,Axis).GetSafeNormal();
        const FVector3f Inward=FVector3f::CrossProduct(Front,Axis)*Side;
        Reach(Leg,Leg+1,Leg+2,Goal,Front+Inward*(bMoving?.126f:.15f),1.f);
        const FVector3f Facing=Foot.RotateVector(FVector3f::ForwardVector);
        const float Heading=FMath::RadiansToDegrees(FMath::Atan2(Facing.Y,Facing.X));
        const float Yaw=FMath::FindDeltaAngleDegrees(Heading,-Side*(bMoving?4.f:7.f));
        Rotate(Leg+2,AnzuPose::Euler(0,Yaw)*Foot*Ankle.Rotation.Inverse());
    }

    const float SwingX=bMoving?2.1f*FMath::Sin(Move.Cycle*UE_TWO_PI):0.f;
    for (const int32 Arm:{212,233})
    {
        const float Side=Arm==212?1.f:-1.f;
        const float ReachOut=bWideSkirt?12.8f:8.35f;
        Aim(Arm,Arm+2,FVector3f(.85f+Side*SwingX,Side*ReachOut,-20.f),1.f);
        Aim(Arm+2,Arm+4,FVector3f(-6.25f+Side*SwingX,Side*(bWideSkirt?11.8f:5.5f),-17.6f),1.f);
        RelaxHand(Arm,{-.18f,bWideSkirt?Side*.16f:0.f,-1.f},{.12f,-Side,0.f},.19f);
    }
}

void FAnzuRig::Blessing()
{
    using namespace AnzuPose;
    // Forehead, sternum, left and right shoulder, then two palms at rest.
    const float T=PrayerTime;
    const float Join=Ease(T,1.08f,1.383f);
    const float Up=Ease(T,.04f,.337f)*(1.f-Ease(T,1.92f,2.296f));
    const float Bow=Ease(T,1.22f,1.56f)*(1.f-Ease(T,1.78f,2.14f));
    Bend(125,-4.f*Bow);
    Bend(127,-5.1f*Up-7.2f*Bow);
    const auto Chest=Joints[127].Position;
    for (const int Arm:{233,212})
    {
        const float Side=Arm==212?1.f:-1.f;
        const float Weight=Arm==233?Up:Ease(T,.77f,1.35f)*(1.f-Ease(T,1.92f,2.29f));
        if (Weight<.001f) continue;
        const auto Center=Chest+FVector3f(-22.3f,Side*1.61f,-10.1f);
        auto Wrist=Center;
        if (Arm==233)
        {
            Wrist=FMath::Lerp(Chest+FVector3f(-20.5f,-3.72f,10.3f),Chest+FVector3f(-18.4f,-1.43f,-18.6f),Ease(T,.35f,.62f));
            Wrist=FMath::Lerp(Wrist,Chest+FVector3f(-16.1f,7.3f,-10.4f),Ease(T,.64f,.832f));
            Wrist=FMath::Lerp(Wrist,Chest+FVector3f(-16.1f,-13.3f,-10.4f),Ease(T,.861f,1.066f));
            Wrist=FMath::Lerp(Wrist,Center,Join);
        }
        Reach(Arm,Arm+2,Arm+4,Wrist,FVector3f(.17f,Side*.61f,-1.f),Weight);
        const FVector3f Along=FMath::Lerp(FVector3f(.17f,-.08f,.986f),FVector3f(-.18f,0.f,.986f),Join);
        const auto Palm=FMath::Lerp(FVector3f(.873f,-Side*.38f,0),FVector3f(0,-Side,0),Join);
        // Interpolate from the sampled hand rotation, including individual digits.
        const int32 First=Arm+4;
        FQuat4f Saved[16];
        for (int32 I=0;I<16;++I) Saved[I]=Joints[First+I].Rotation;
        RelaxHand(Arm,Along,Palm,.116f-.087f*Join);
        for (int32 I=0;I<16;++I)
        {
            const FQuat4f Turn=Joints[First+I].Rotation;
            Rotate(First+I,FQuat4f::Slerp(Turn,Saved[I],1.f-Weight)*Turn.Inverse());
        }
    }
}

void FAnzuRig::Footing(float Dt,bool bShoeless)
{
    const ACharacter* Walker=Cast<ACharacter>(Body->GetOwner());
    if (!Walker) { return; }
    const auto* Motor=Walker->GetCharacterMovement();
    if (!Motor->IsMovingOnGround() || !Motor->CurrentFloor.IsWalkableFloor()) { return; }
    const auto& Basis=Body->GetComponentTransform();
    const double FeetZ=Basis.GetLocation().Z;
    const float Gap=FMath::Clamp(Motor->CurrentFloor.GetDistanceToFloor(),0.f,4.f);
    const float Bias=Gap+.17f;
    for (auto& J:Joints) { J.Position.Z-=Bias; }
    const bool bStride=State==TEXT("walk") || State==TEXT("run");
    const bool bLow=State==TEXT("crouch") || State==TEXT("crawl");
    if (!bStride) { for (auto& Step:Move.Feet) { Step.bFixed=false; } }
    if (!bStride && !bLow && State!=TEXT("idle") && State!=Expression) { return; }
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(AnzuFootContact),false,Walker);
    const float Blend=Dt<=0?1.f:1.f-FMath::Exp(-24.f*Dt);
    const float Compression=Move.Compression*10.3f;
    if (Compression>0) { for (auto& J:Joints) { J.Position.Z-=Compression; } }
    const float ContactZ=(bShoeless?10.1f:13.6f)-Bias;
    const bool bStanding=State==TEXT("idle") || State==Expression;
    const float SettleTime=SwitchLength>0.f?FMath::SmoothStep(0.f,SwitchLength,SwitchTime):1.f;
    const float Sway=bStanding?.5f*(Joints[7].Position.Y+Joints[11].Position.Y)*SettleTime:0.f;
    for (int32 I=0;I<2;++I)
    {
        const int32 Leg=I==0?5:9;
        auto& Ankle=Joints[Leg+2];
        FVector3f Target=Ankle.Position;
        Target.Y-=Sway;
        const float Side=I==0?1.f:-1.f;
        const float StrideWeight=bStride?Move.Weight:0.f;
        float Contact=0,Roll=0;
        if (bStride)
        {
            // Narrow the swing before capturing the world-space foot plant.
            const float MidY=.5f*(Joints[5].Position.Y+Joints[9].Position.Y);
            const float Room=FMath::Clamp(Side*(Target.Y-MidY)-4.9f,0.f,.58f);
            Target.Y-=Side*Room*StrideWeight;
            // Keep one horizontal anchor in world space through heel strike,
            // weight transfer and toe off. Authoring has left support at half-cycle.
            auto& Foot=Move.Feet[I];
            const float Phase=FMath::Frac(Move.Cycle+(I==0?0.f:.5f))-.5f;
            const float Half=FMath::Lerp(.208f,.132f,Move.Run);
            const float U=Phase/Half;
            const float AnkleTravel=Target.X-Joints[Leg].Position.X;
            const float SideStep=FMath::Clamp(-AnkleTravel*Move.StrideAxis.Y,-8.5f,8.5f);
            Target.X-=AnkleTravel*(1.f+Move.StrideAxis.X);
            Target.Y=MidY+Side*FMath::Max(3.7f,Side*(Target.Y+SideStep-MidY));
            Contact=(1.f-AnzuPose::Ease(FMath::Abs(U),.63f,1.f))*Move.Weight;
            if (Contact>0.f)
            {
                if (!Foot.bFixed)
                {
                    FVector3f Plant=Target;
                    Plant.X=-Move.StrideAxis.X*Phase*Move.Distance;
                    Foot.Anchor=Basis.TransformPosition(FVector(Plant));
                    Foot.bFixed=true;
                }
                const FVector3f Locked(Basis.InverseTransformPosition(Foot.Anchor));
                const FVector3f Delta(Locked.X-Target.X,Locked.Y-Target.Y,0);
                Target+=Delta.GetClampedToMaxSize(11.f)*Contact;
                Roll=6.f*(1.f-AnzuPose::Ease(U,-.95f,-.23f))-15.f*AnzuPose::Ease(U,.25f,.96f);
                Roll*=-Move.StrideAxis.X;
            }
            else { Foot.bFixed=false; }
        }
        FVector Center=Basis.TransformPosition(FVector(Target)+FVector(-4.,0,0));
        Center.Z=FeetZ-Gap;
        FHitResult Ground;
        const bool bHit=Walker->GetWorld()->LineTraceSingleByChannel(Ground,Center+FVector(0,0,24.),Center-FVector(0,0,25.),ECC_Visibility,Query)
            && Ground.ImpactNormal.Z>.62;
        const float Lift=bHit?float(Ground.ImpactPoint.Z-Center.Z):0.f;
        FloorDelta[I]=FMath::Lerp(FloorDelta[I],FMath::Clamp(Lift,-7.f,20.f),Blend);
        const float ToeHeight=Ankle.Position.Z-ContactZ;
        const float Planted=1.f-AnzuPose::Ease(ToeHeight,3.f,15.f);
        const float Press=FMath::Clamp(-ToeHeight,0.f,2.3f+Compression+3.f*Move.Brake);
        Target.Z+=Planted*(FloorDelta[I]+Press);
        const float Settle=FMath::Max(Contact,Move.Compression*(bStride?Planted:1.f));
        const float Rock=FMath::Max(0.f,-Roll*.172f);
        Target.Z=FMath::Lerp(Target.Z,ContactZ+FloorDelta[I]+Rock,Settle);
        if (!bStanding && !bStride && FVector3f::DistSquared(Target,Ankle.Position)<.01f && Contact<=0 && (!bHit || Ground.ImpactNormal.Z>.999)) { continue; }
        const FQuat4f Base=FQuat4f::Slerp(Ankle.Rotation,AnzuPose::Euler(Roll,0),Contact);
        // A small inward pole steers the knees. Reduce it on the high running swing.
        const float Knee=FMath::Lerp(.12f,FMath::Lerp(-.082f,-.048f,Move.Run),StrideWeight);
        FVector3f Pole=bLow?Joints[Leg+1].Position-Joints[Leg].Position:FVector3f(-1.f,Side*Knee,0);
        if (bStanding)
        {
            const FVector3f Hip=Joints[Leg].Position;
            const FVector3f Axis=(Ankle.Position-Hip).GetSafeNormal();
            const FVector3f BendAxis=FVector3f::VectorPlaneProject(Joints[Leg+1].Position-Hip,Axis);
            if (!BendAxis.IsNearlyZero()) { Pole=BendAxis; }
        }
        Reach(Leg,Leg+1,Leg+2,Target,Pole,1.f);
        FQuat4f Slope=FQuat4f::Identity;
        if (bHit)
        {
            const FVector3f N(Basis.InverseTransformVectorNoScale(Ground.ImpactNormal));
            Slope=FQuat4f::Slerp(FQuat4f::Identity,FQuat4f::FindBetweenNormals(FVector3f::UpVector,N),Planted*.68f);
        }
        // Correct the authored heading instead of adding yaw to an already turned foot.
        // Preserve heel roll, toe off and the final ground normal.
        const FVector3f Axis=Base.RotateVector(FVector3f(-1,0,0));
        const float Heading=FMath::RadiansToDegrees(FMath::Atan2(-Axis.Y,-Axis.X));
        const float ToeIn=Side*FMath::Lerp(5.5f,4.f,Move.Run);
        const float Yaw=FMath::Clamp(FMath::FindDeltaAngleDegrees(Heading,ToeIn),-14.f,14.f)*StrideWeight;
        Rotate(Leg+2,Slope*AnzuPose::Euler(0,Yaw)*Base*Ankle.Rotation.Inverse());
    }
}

void FAnzuRig::Clamber()
{
    using namespace AnzuPose;
    const float Brace=Ease(Rim,0,.23f)*(1-Ease(Rim,.58f,.92f));
    Bend(125,-31*Brace,-9*FMath::Sin(PI*Rim));
    Bend(127,18*Brace);
    auto Direction=[&](FVector3f World)
    {
        return FVector3f(Body->GetComponentTransform().InverseTransformVectorNoScale(FVector(World)));
    };
    for (float Side:{-1.f,1.f})
    {
        const bool bRight=Side>0;
        const int32 Arm=bRight?233:212,Leg=bRight?9:5;
        const float Hand=Ease(Rim,0,.19f)*(1-Ease(Rim,bRight?.415f:.52f,bRight?.63f:.74f));
        Reach(Arm,Arm+2,Arm+4,BodyPoint(FVector(16143.,Side*31.4,2073.7)),Direction(D(Side,-.7f,-.48f)),Hand);
        Aim(Arm+4,Arm+11,Direction(D(-Side*.55f,-.35f,-.75f)),Hand);
        const float StrideAlpha=bRight?Ease(Rim,.05f,.5f):Ease(Rim,.43f,.93f);
        const double Y=(bRight?1958.:1939.)+StrideAlpha*(bRight?44.5:63.5)+FMath::Sin(PI*StrideAlpha)*24.;
        const double Z=FMath::Lerp(16130.,bRight?16184.:16212.,StrideAlpha);
        const float W=Ease(Rim,0,.15f)*(1-Ease(Rim,bRight?.74f:.89f,1));
        Reach(Leg,Leg+1,Leg+2,BodyPoint(FVector(Z,Side*11.3,Y)),Direction(D(Side*.29f,0,1)),W);
        Aim(Leg+2,Leg+3,Direction(D(0,-.44f,-1)),W*StrideAlpha);
    }
}

void FAnzuRig::Respond()
{
    using namespace AnzuPose;
    if (!Touch || TouchTime<0 || TouchTime>=1.5f) { return; }
    const float Side=Touch<0?-1.f:1.f;
    const int32 Arm=Touch<0?233:212;
    const float W=Ease(TouchTime,0,.34f)*(1-Ease(TouchTime,.94f,1.5f));
    const float Beat=FMath::Sin(PI*TouchTime*2.7f);
    switch (FMath::Abs(Touch))
    {
    case 1:
        Bend(127,(-10.f+6.f*Beat)*W,5.f*Side*W);
        Rotate(128,Euler(0,0,Side*(6.f+2.f*Beat)*W));
        Bend(125,-4.f*W);
        break;
    case 2:
        Bend(127,5.f*W,17.f*Side*W);
        Rotate(128,Euler(0,0,Side*8.f*W));
        Reach(Arm,Arm+2,Arm+4,Joints[128].Position+D(Side*10,1,-8),D(Side,-.9f,.34f),W);
        Aim(Arm+4,Arm+11,D(-Side*.23f,1,-.28f),W);
        break;
    case 3:
        Bend(127,-5*W,-Side*16*W);
        Aim(Arm,Arm+2,D(Side,.15f,-.6f),W);
        Aim(Arm+2,Arm+4,D(.15f*Side,.94f,-.39f),W);
        Aim(Arm+4,Arm+11,D(.53f*Side*FMath::Sin(TouchTime*16),1,-.12f),W);
        break;
    case 4:
    {
        const float Brush=Ease(TouchTime,.34f,1.13f)*2.f;
        const float Tap=FMath::Square(FMath::Sin(PI*Brush));
        Bend(125,-39*W,-Side*7*W);
        Bend(126,-11*W);
        Bend(127,-13*W);
        const FVector3f Knee=Joints[Touch<0?10:6].Position;
        const FVector3f Palm=Knee+D(Side*(6+3*Tap),9+3*(1-Tap),-6-10*(1-Tap));
        Reach(Arm,Arm+2,Arm+4,Palm,D(Side,.1f,-.8f),W);
        Aim(Arm+4,Arm+11,D(.16f*Side,-1,.21f),W);
        const int32 Other=Touch<0?212:233;
        Aim(Other,Other+2,D(-Side*.83f,-.51f,.39f),W*.8f);
        break;
    }
    default: break;
    }
}

void FAnzuRig::ActionsAfterSample(float Dt)
{
    if (Driver) { AtWheel(); return; }
    if (Furniture) { Furniture->Pose(*this); }
    else if (Rim>0.f) { Clamber(); }
    else if (Mounted>0) { Straddle(); }
    else { Launch(); Respond(); }
    if (bGaze || !Gaze.Equals(FQuat4f::Identity,.0001f)) { Look(Dt); }
    if (Furniture && Furniture->WineAge>=0.f) Furniture->Drink(*this);
}

void FAnzuRest::SeatLeg(FAnzuRig& Rig,int32 Leg,FVector3f Goal,FQuat4f Rotation,float Blend)
{
    const auto& J=Rig.Joints;
    const float Side=Leg==5?1.f:-1.f;
    const float Center=.5f*(J[5].Position.Y+J[9].Position.Y);
    Goal.Y=FMath::Lerp(Goal.Y,Center+Side*9.45f,Blend);
    const FVector3f Hip=J[Leg].Position;
    const FVector3f Axis=(Goal-Hip).GetSafeNormal();
    const float L=(J[Leg+1].Position-Hip).Size();
    const float M=(J[Leg+2].Position-J[Leg+1].Position).Size();
    const float D=FMath::Clamp((Goal-Hip).Size(),FMath::Abs(L-M)+.1f,L+M-.1f);
    const float Along=(D*D+L*L-M*M)/(2.f*D);
    const float Radius=FMath::Sqrt(FMath::Max(0.f,L*L-Along*Along));
    const FVector3f Lateral=FVector3f::VectorPlaneProject(FVector3f::RightVector,Axis);
    const FVector3f Front=FVector3f::CrossProduct(FVector3f::RightVector,Axis).GetSafeNormal();
    const float Offset=Center+Side*4.08f-(Hip.Y+Axis.Y*Along);
    const float Inset=FMath::Clamp(Offset/FMath::Max(.01f,Radius*Lateral.Size()),-.86f,.86f);
    const FVector3f Together=Front*FMath::Sqrt(1.f-Inset*Inset)+Lateral.GetSafeNormal()*Inset;
    const FVector3f Pole=FMath::Lerp(FVector3f(-1.f,Side*.063f,.21f),Together,Blend);
    Rig.Reach(Leg,Leg+1,Leg+2,Goal,Pole,1.f);
    const FVector3f Forward=Rotation.GetForwardVector();
    const float Yaw=FMath::RadiansToDegrees(FMath::Atan2(Forward.Y,Forward.X));
    const float Turn=FMath::FindDeltaAngleDegrees(Yaw,-Side*4.f)*Blend;
    Rig.Rotate(Leg+2,AnzuPose::Euler(0,Turn)*Rotation*J[Leg+2].Rotation.Inverse());
}

void FAnzuRest::Support(FAnzuRig& Rig)
{
    using namespace AnzuPose;
    auto& J=Rig.Joints;
    const float Lower=Ease(Phase,.292f,.867f);
    const bool bStretch=Action==TEXT("lie") && !bCompact;
    const float LiftFeet=bStretch?Ease(Phase,.847f,1.118f):0.f;
    const float Uncurl=bStretch?Ease(Phase,1.08f,1.615f):0.f;
    const float Extend=Action==TEXT("lie")?Ease(Phase,.865f,bCompact?1.57f:1.41f):0.f;
    const float Up=LiftFeet*(1-Uncurl);
    const float Floor=FloorZ-Figure->GetComponentLocation().Z;
    const float Top=SurfaceZ-Figure->GetComponentLocation().Z;
    const FVector3f Hip=(J[5].Position+J[9].Position)*.5f;
    const float SeatHeight=Top+9.3f+3.2f*Up+(bMattress?4.4f:2.f)*Uncurl;
    const float Stand=Floor+(bBare?80.25f:83.75f);
    const float Rise=FMath::Max(0.f,SeatHeight-Stand+5.f);
    const float Weight=FMath::Sin(UE_PI*Lower);
    const float Desired=FMath::Lerp(Stand,SeatHeight,Lower)+Weight*(Rise*.48f-1.25f);
    const float Shift=FMath::Lerp(2.f,-Hip.X,Lower);
    const FVector3f Offset(Shift*Lower,-Hip.Y*Lower,Desired-Hip.Z);
    for (auto& Joint:J) Joint.Position+=Offset;
    const float Stride=FMath::Sin(UE_PI*Ease(Phase,0,.29f));
    const float Cycle=UE_PI*2.f*PathTime*1.87f;
    const float Sole=bBare?10.5f:13.95f;
    if (bMattress)
    {
        Rig.Bend(125,-6.2f*Uncurl);
        Rig.Bend(127,-4.3f*Uncurl);
    }
    else if (bStretch)
    {
        // Stay clear of the back cushion until the shoulders turn along the seat.
        Rig.Bend(125,-14.f*Up);
    }
    for (int Leg:{5,9})
    {
        const int Foot=Leg+2;
        const float Side=Leg==5?1.f:-1.f;
        const auto& Thigh=J[Leg];
        const auto& Ankle=J[Foot];
        const float Step=FMath::Sin(Cycle)*Side;
        FVector3f Goal=Ankle.Position;
        const float Sit=Ease(Phase,.49f,.83f);
        const float Kick=FMath::Clamp(Thigh.Position.X-Goal.X-36.f,-4.5f,13.f);
        const float Plant=1.f-Sit;
        Goal.X=FMath::Lerp(Thigh.Position.X-3.f-36.f*Lower+9.f*Stride*Step,Thigh.Position.X-40.5f-Kick,Sit);
        Goal.Y=FMath::Lerp(Goal.Y,Thigh.Position.Y+Side*1.8f,Lower);
        FQuat4f Rotation=FQuat4f::Slerp(FQuat4f::Identity,Ankle.Rotation,Sit);
        if (bStretch)
        {
            Goal.X=FMath::Lerp(Goal.X,Thigh.Position.X-FMath::Lerp(43.f,67.5f,Uncurl),LiftFeet);
            Goal.Y+=Side*2.3f*Up;
            Rotation=FQuat4f::Slerp(Rotation,Euler(61.f,Side*3.f),Up);
        }
        const FVector3f Toe=Rotation.RotateVector(FVector3f(-16.8f,0,-Sole));
        const FVector3f Heel=Rotation.RotateVector(FVector3f(5.3f,0,-Sole));
        const float Pad=FMath::Max3(-Toe.Z,-Heel.Z,6.6f);
        const float StepZ=FMath::Max(0.f,Side*FMath::Cos(Cycle))*Stride*4.4f;
        const float Limit=Floor+Pad+.32f;
        Goal.Z=FMath::Lerp(FMath::Max(Limit,Goal.Z),Limit+StepZ,Plant);
        if (bStretch)
        {
            const float Above=Top+FMath::Max(Pad+1.f,8.f)+Up*8.5f;
            Goal.Z=FMath::Lerp(Goal.Z,Above,LiftFeet);
        }
        if (Extend>0.f)
        {
            // Match the actual upper/lower leg span. The usual two-link
            // solver deliberately keeps 1 mm of slack and cannot fully extend.
            const float Span=(J[Leg+1].Position-Thigh.Position).Size()+
                             (Ankle.Position-J[Leg+1].Position).Size();
            const float FootPitch=bCompact?30.f:(bBare?72.f:68.f);
            const FQuat4f Resting=Euler(FootPitch,-Side*6.f,Side*3.5f);
            const float RearHeel=-Resting.RotateVector({5.3f,0,-Sole}).Z;
            const float Surface=bCompact?Floor:Top;
            const float Height=Surface+FMath::Max(RearHeel+.45f,bBare?7.3f:8.f);
            const float DZ=FMath::Clamp(Height-Thigh.Position.Z,-Span*.946f,Span*.54f);
            const float DY=Side*(bCompact?2.4f:1.5f);
            const float DX=-FMath::Sqrt(FMath::Max(0.f,Span*Span-DZ*DZ-DY*DY));
            const FVector3f Straight(DX,DY,DZ);
            const FVector3f Direction=FMath::Lerp(Goal-Thigh.Position,Straight,Extend);
            const float Settle=Ease(Extend,.34f,1.f);
            if (Settle<1.f)
                Rig.Reach(Leg,Leg+1,Foot,Thigh.Position+Direction,{-1.f,Side*.043f,1.f},1.f);
            Rig.Aim(Leg,Leg+1,Direction,Settle);
            Rig.Aim(Leg+1,Foot,Direction,Settle);
            Rotation=FQuat4f::Slerp(Rotation,Resting,Extend);
            Rig.Rotate(Foot,Rotation*J[Foot].Rotation.Inverse());
        }
        else if (!bStretch)
        {
            SeatLeg(Rig,Leg,Goal,Rotation,Sit);
        }
        else
        {
            Rig.Reach(Leg,Leg+1,Foot,Goal,FVector3f(-1.f,Side*.063f,.21f+LiftFeet),1.f);
            Rig.Rotate(Foot,Rotation*J[Foot].Rotation.Inverse());
        }
    }
}

void FAnzuRest::ReclineHands(FAnzuRig& Rig,bool bUniform)
{
    using namespace AnzuPose;
    const float Brace=bCompact?Ease(Phase,.82f,1.17f):Ease(Phase,.47f,.83f);
    if (Brace<=0.f) return;
    const auto& J=Rig.Joints;
    const auto& Head=J[128];
    const auto& Chest=J[126];
    const FVector3f Pelvis=(J[5].Position+J[9].Position)*.5f;
    const float Top=SurfaceZ-Figure->GetComponentLocation().Z;
    const float Tuck=Ease(Phase,.847f,1.118f)*(1.f-Ease(Phase,1.256f,1.69f));
    const float ChestDepth=bUniform?13.55f:Rig.bAnri?13.2f:13.92f;

    for (int32 Arm:{212,233})
    {
        const bool bBrow=Arm==233;
        const float Side=bBrow?-1.f:1.f;
        const int32 Wrist=Arm+4,Middle=Wrist+7;
        const auto& Anchor=bBrow?Head:Chest;
        const float StartLift=(bCompact?.87f:1.06f)+(bBrow?.09f:0.f);
        const float Settle=Ease(Phase,StartLift,bBrow?1.695f:1.615f);
        const FVector3f StartPoint=bCompact?J[Wrist].Position:FVector3f(Pelvis.X+11.f+7.f*Tuck,Side*19.5f,Top+5.8f);
        const FVector3f Contact=bBrow?FVector3f(Rig.bAnri?-13.83f:-13.58f,-7.15f,145.65f):
            FVector3f(-ChestDepth,10.55f,111.45f);
        const FVector3f Target=Anchor.Position+Anchor.Rotation.RotateVector(Contact-Anchor.Rest);
        const FVector3f Sweep=J[Arm].Position+Chest.Rotation.RotateVector(bBrow?
            FVector3f(-24.f,-18.f,1.5f):FVector3f(-18.f,10.5f,-18.f));
        const float ArcWeight=3.35f*Settle*(1.f-Settle);
        const FVector3f Goal=FMath::Lerp(FMath::Lerp(StartPoint,Target,Settle),Sweep,ArcWeight);
        const FVector3f RestPole=Chest.Rotation.RotateVector(bBrow?
            FVector3f(.22f,-1.f,.17f):FVector3f(.32f,.89f,-1.f));
        const FVector3f Pole=FMath::Lerp(FVector3f(.83f,Side*.54f,.38f),RestPole,Ease(Phase,StartLift-.14f,StartLift+.27f));
        Rig.Reach(Arm,Arm+2,Wrist,Goal,Pole,Brace);
        if (!bCompact)
            Rig.Aim(Wrist,Middle,FVector3f(-.86f,Side*.34f,-.24f),Brace*(1.f-Settle));
        if (Settle<=0.f) continue;

        const FVector3f Along=Anchor.Rotation.RotateVector(bBrow?
            FVector3f(-.145f,.94f,.32f):FVector3f(-.32f,-.89f,.32f)).GetSafeNormal();
        const FVector3f Normal=Anchor.Rotation.GetForwardVector()*Side;
        const FVector3f Palm=FVector3f::VectorPlaneProject(Normal,Along).GetSafeNormal();
        const FVector3f Spread=FVector3f::CrossProduct(Palm,Along)*(-Side);
        const FVector3f BindAlong=J[Middle].Rest-J[Wrist].Rest;
        const FVector3f BindAcross=(J[Wrist+4].Rest-J[Wrist+13].Rest)*(-Side);
        const auto Bind=FRotationMatrix44f::MakeFromXZ(BindAlong,FVector3f::CrossProduct(BindAlong,BindAcross)).ToQuat();
        const auto Resting=FRotationMatrix44f::MakeFromXZ(Along,Palm).ToQuat()*Bind.Inverse();
        const float Relax=Ease(Settle,.12f,.97f);
        const FQuat4f Turn=Resting*J[Wrist].Rotation.Inverse();
        Rig.Rotate(Wrist,FQuat4f::Slerp(FQuat4f::Identity,Turn,Relax));
        for (int32 I=0;I<4;++I)
        {
            const int32 Finger=Wrist+4+3*I;
            const FVector3f Direction=Along+Spread*((1.5f-I)*(bBrow?.095f:.058f));
            Rig.Aim(Finger,Finger+1,Direction+Palm*(.15f+.044f*I),Relax);
            Rig.Aim(Finger+1,Finger+2,Direction+Palm*(.32f+.061f*I),Relax);
        }
        Rig.Aim(Wrist+1,Wrist+2,Along+Spread*.43f+Palm*.18f,Relax);
        Rig.Aim(Wrist+2,Wrist+3,Along+Spread*.12f+Palm*.29f,Relax);
    }
}

void FAnzuRest::Pose(FAnzuRig& Rig)
{
    if (bSeatMotion) Support(Rig);
    else if (Action==TEXT("shower"))
    {
        using namespace AnzuPose;
        auto& J=Rig.Joints;
        const float Lift=Ease(Phase,.31f,.915f);
        const float Rub=Ease(Age,.94f,1.86f)*Lift;
        const float Sway=FMath::Sin(1.45f*Age);
        const float ArcPhase=Age*4.14f+.48f*Sway;
        Rig.Bend(125,3.f*Lift,3.6f*Sway*Rub);
        Rig.Bend(127,9.f*Lift+Rub*2.4f*FMath::Sin(2.15f*Age),-4.1f*Sway*Rub);
        Rig.Bend(128,4.5f*Lift);
        for (const int32 Arm:{212,233})
        {
            const float Sign=Arm==212?1.f:-1.f;
            const float Travel=Ease(Phase,.25f+(Sign<0?.083f:0.f),.907f);
            const float Out=FMath::Sin(Travel*UE_PI);
            const float Sweep=Sign*Rub*FMath::Sin(ArcPhase);
            const float Roll=Sign*Rub*FMath::Cos(ArcPhase);
            const int32 Wrist=Arm+4;
            const FVector3f Head=J[128].Position;
            const FVector3f Target=Head+FVector3f(5.6f+2.1f*Roll-21.f*Out,
                Sign*(16.8f+9.7f*Out+.8f*Roll),7.2f+3.55f*Sweep-9.f*Out);
            Rig.Reach(Arm,Arm+2,Wrist,Target,FVector3f(-1.f,.68f*Sign,.03f+.16f*Roll),Travel);
            const FVector3f Along=FVector3f(.76f,-.48f*Sign,.53f+.12f*Roll).GetSafeNormal();
            const FVector3f In=FVector3f(-.48f,-Sign,-.22f);
            const FVector3f BindAlong=J[Wrist+7].Rest-J[Wrist].Rest;
            const FVector3f Span=(J[Wrist+4].Rest-J[Wrist+13].Rest)*(-Sign);
            const auto Bind=FRotationMatrix44f::MakeFromXZ(BindAlong,FVector3f::CrossProduct(BindAlong,Span)).ToQuat();
            const auto Palm=FRotationMatrix44f::MakeFromXZ(Along,In).ToQuat()*Bind.Inverse();
            Rig.Rotate(Wrist,FQuat4f::Slerp(FQuat4f::Identity,Palm*J[Wrist].Rotation.Inverse(),Travel));
            for (int32 K=0;K<4;++K)
            {
                const int32 Finger=Wrist+4+K*3;
                const FVector3f D0=Along+FVector3f(0,0,(1.5f-K)*.14f);
                Rig.Aim(Finger,Finger+1,D0+In*.16f,Travel);
                Rig.Aim(Finger+1,Finger+2,D0+In*.49f,Travel);
            }
        }
    }
    else if (Action==TEXT("bath"))
    {
        // Rest the heels inside the deep end instead of hanging the shins through the porcelain.
        for (int32 Leg:{5,9})
        {
            const float Side=Leg==5?1.f:-1.f;
            const FVector3f Neck=Rig.Joints[127].Position;
            Rig.Reach(Leg,Leg+1,Leg+2,Neck+FVector3f(-63.f,Side*10.2f,-45.f),
                FVector3f(-.15f,Side*.09f,1.f),1.f);
            Rig.Aim(Leg+2,Leg+3,FVector3f(-1.f,Side*.12f,.38f),1.f);
        }
    }
    else if (Action==TEXT("sit") || Action==TEXT("wc"))
    {
        const float W=Action==TEXT("wc")?AnzuPose::Ease(Phase,1.65f,2.29f):AnzuPose::Ease(Phase,.38f,.82f);
        if (W>0.f)
        {
            for (const int32 Leg:{5,9})
            {
                const auto& Foot=Rig.Joints[Leg+2];
                SeatLeg(Rig,Leg,Foot.Position,Foot.Rotation,W);
            }
        }
    }
    if (Action==TEXT("mirror"))
    {
        const float Side=FMath::Sin(FMath::DegreesToRadians(MirrorAngle))*AnzuPose::Ease(Phase,.05f,.7f);
        Rig.Bend(126,0.f,-Side*12.f);
        Rig.Bend(127,2.f*FMath::Abs(Side),-Side*27.f);
        // Relax the arm on the side facing the glass and rest the other hand at the waist.
        const int32 Arm=Side>=0?212:233;
        const float Sign=Side>=0?1.f:-1.f;
        Rig.Reach(Arm,Arm+2,Arm+4,Rig.Joints[125].Position+AnzuPose::D(14.7f*Sign,4.f,1.f),
            AnzuPose::D(Sign,-.34f,.57f),.94f*FMath::Abs(Side));
    }
    if (MirrorDancing()) MirrorPose(Rig);
    if (Action==TEXT("wc")) { Lift(Rig); }
    if (Action==TEXT("bath"))
    {
        auto Root=Figure->GetComponentLocation();
        Root+=Place-Rig.JointWorld(127).GetLocation();
        Figure->SetWorldLocation(Root);
    }
    if (bCompact)
    {
        const float Recline=AnzuPose::Ease(Phase,.80f,1.62f);
        Rig.Bend(125,10.f*Recline);
        Rig.Bend(126,5.f*Recline);
        Rig.Bend(127,-8.f*Recline,9.f*Recline);

    }
    if (Action==TEXT("sit") && bRail && Rig.bAnri)
    {
        const float W=AnzuPose::Ease(Phase,.32f,.835f);
        Rig.Bend(125,5.f*W);
        Rig.Bend(127,-4.f*W);
        const float Radius=bCape?256.f:3457.f;
        const float RailX=FMath::Sqrt(Radius*Radius-22.f*22.f)-Radius;
        for (int32 Arm:{212,233})
        {
            auto& Bones=Rig.Joints;
            const float Side=Arm==212?1.f:-1.f;
            const int32 Wrist=Arm+4,Index=Wrist+4,Middle=Wrist+7,Little=Wrist+13;
            const FVector3f Forward=FVector3f(-.71f,.35f*Side,-.61f).GetSafeNormal();
            const FVector3f Knuckle(RailX-2.1f,Side*22.f,75.45f);
            const FVector3f Goal=Knuckle-Forward*(Bones[Middle].Rest-Bones[Wrist].Rest).Size();
            const FVector3f Clavicle=Bones[Arm].Position-Bones[Arm-1].Position;
            const float Span=(Bones[Arm].Position-Bones[Arm+2].Position).Size()+
                             (Bones[Arm+2].Position-Bones[Wrist].Position).Size();
            const float Lower=FMath::Clamp((Goal-Bones[Arm].Position).Size()-Span+1.05f,0.f,2.7f);
            Rig.Aim(Arm-1,Arm,Clavicle-FVector3f(0,0,Lower),W);
            Rig.Reach(Arm,Arm+2,Wrist,Goal,FVector3f(.86f,.51f*Side,.06f),W);
            Rig.Aim(Wrist,Middle,Forward,W);
            const FVector3f Along=(Bones[Middle].Position-Bones[Wrist].Position).GetSafeNormal();
            const FVector3f Across=(Bones[Index].Position-Bones[Little].Position)*(-Side);
            const FVector3f From=FVector3f::CrossProduct(Along,Across).GetSafeNormal();
            const FVector3f To=FVector3f::VectorPlaneProject(-FVector3f::UpVector,Along).GetSafeNormal();
            const float Roll=FMath::Atan2(Along.Dot(FVector3f::CrossProduct(From,To)),From.Dot(To));
            Rig.Rotate(Wrist,FQuat4f(Along,Roll*W));
            for (int32 Finger=Index;Finger<=Little;Finger+=3)
            {
                const float Splay=(float(Finger-Middle)/3.f-.5f)*.09f;
                Rig.Aim(Finger,Finger+1,FVector3f(-.85f,Side*(.29f+Splay),-.5f),W);
                Rig.Aim(Finger+1,Finger+2,FVector3f(-.26f,Side*(.13f+Splay),-1.f),W);
            }
            Rig.Aim(Wrist+1,Wrist+2,FVector3f(-.77f,-Side*.53f,-.39f),W);
        }
    }
    if (Working()) HomePose(Rig);
    if (ToyAge>=0 && Action==TEXT("sit") && !Rig.bAnri) { Cradle(Rig); }

}

void FAnzuRest::Lift(FAnzuRig& Rig)
{
    using namespace AnzuPose;
    const float Reach=Ease(Phase,.415f,.659f)*(1-Ease(Phase,1.241f,1.445f));
    if (Reach<=0.f) { return; }
    const float Open=Ease(Phase,.67f,1.24f),Weight=Reach*(1-.39f*Open);
    auto& Bones=Rig.Joints;
    const auto Left=Bones[7],Right=Bones[11];
    for (auto& J:Bones) { J.Position.Z-=(23.6f-15.6f*Open)*Reach; }
    Rig.Bend(125,-39*Weight,-6*Reach);
    Rig.Bend(126,-9*Weight);
    Rig.Bend(127,15*Weight);
    const FVector3f Target=Rig.BodyPoint(Lid->GetComponentTransform().TransformPosition(FVector(36.6,8.9,2.2)));
    const FVector3f Delta=Target-Bones[233].Position;
    const float Finger=(Bones[237].Position-Bones[244].Position).Size();
    const float Span=(Bones[233].Position-Bones[235].Position).Size()+(Bones[235].Position-Bones[237].Position).Size()+Finger;
    const FVector3f Correction=Delta.GetSafeNormal()*(Reach*FMath::Max(0.f,Delta.Size()-Span+.9f));
    for (auto& J:Bones) { J.Position+=Correction; }
    const float Planted=Ease(Reach,0,.1f);
    Rig.Reach(5,6,7,Left.Position,D(.12f,0,-1),Planted);
    Rig.Reach(9,10,11,Right.Position,D(-.12f,0,-1),Planted);
    Rig.Rotate(7,Left.Rotation*Bones[7].Rotation.Inverse());
    Rig.Rotate(11,Right.Rotation*Bones[11].Rotation.Inverse());
    const FVector3f Aim=(Target-Bones[233].Position).GetSafeNormal();
    Rig.Reach(233,235,237,Target-Aim*Finger,D(-1,-.47f,0),Reach);
    Rig.Aim(237,244,Target-Bones[237].Position,Reach);
    Rig.Reach(212,214,216,Bones[6].Position+D(0,11.1f,0),D(.55f,0,1),Reach);
}

void FAnzuRest::Cradle(FAnzuRig& Rig)
{
    using namespace AnzuPose;
    const float Grip=Ease(ToyReach,0,.47f),Size=Ease(ToyReach,.49f,.99f),LiftAmount=Ease(ToyReach,.55f,1.47f);
    const float Sway=FMath::Sin(ToyAge*2.56f)*LiftAmount;
    const float Height=100.8f+(Chair.IsValid()?8.8f:0.f)+11.2f*Size+4.8f*LiftAmount+1.5f*LiftAmount*FMath::Sin(ToyAge*4.46f);
    const auto Center=D(3.2f*Sway,Height,-21.1f-8.9f*LiftAmount+2.9f*(1-Grip));
    const FQuat4f Orientation=Euler(-8*LiftAmount,11*Sway,-5*Sway);
    Toy->SetVisibility(Size>0.f,true);
    if (Size>0.f)
    {
        const FTransform InHand{FQuat(Orientation),FVector(Center),FVector(double(Size))};
        Toy->SetWorldTransform(InHand*Figure->GetComponentTransform());
    }
    Rig.Bend(125,-4*Grip);
    Rig.Bend(127,(-18+9*LiftAmount)*Grip);
    auto& J=Rig.Joints;
    for (int32 Arm:{212,233})
    {
        const float Side=Arm==212?1.f:-1.f;
        const FVector3f Finger=J[Arm+11].Position-J[Arm+4].Position;
        const FVector3f Across=J[Arm+8].Position-J[Arm+17].Position;
        const auto Palm=FRotationMatrix44f::MakeFromXZ(Finger,Across).ToQuat();
        const auto Aim=Orientation*FRotationMatrix44f::MakeFromXZ(D(Side*FMath::Lerp(.12f,-.14f,Size),.32f,-1),FVector3f::UpVector).ToQuat();
        const FQuat4f Turn=Aim*Palm.Inverse();
        const FVector3f Contact=Center+Orientation.RotateVector(D(Side*FMath::Lerp(3.9f,8.9f,Size*Size),-4.5f*Size,-.4f));
        const FVector3f Wrist=Contact-Turn.RotateVector(Finger)*.88f;
        const FQuat4f Before=J[Arm+4].Rotation;
        Rig.Reach(Arm,Arm+2,Arm+4,Wrist,D(Side,-.74f,.23f),Grip);
        Rig.Rotate(Arm+4,FQuat4f::Slerp(Before,Turn*Before,Grip)*J[Arm+4].Rotation.Inverse());
        auto Curl=[&](int32 A,int32 B,FVector3f V){ Rig.Aim(Arm+A,Arm+B,Orientation.RotateVector(V),Grip); };
        Curl(5,7,D(-Side*.16f,.94f,-.12f));
        for (int32 I=8;I<=17;I+=3)
        {
            const float Slope=(14-I)*.022f;
            Curl(I,I+1,D(-Side*FMath::Lerp(.12f,.75f,Size),Slope,-1));
            Curl(I+1,I+2,D(-Side*FMath::Lerp(.21f,1.05f,Size),Slope,-.51f));
        }
    }
}



FVector FAnzuRig::RiderHips(const FTransform& Ride)
{
    return Ride.TransformPosition(FVector(-16.9,0.,101.45))+Ride.GetUnitAxis(EAxis::Z)*8.4;
}

void FAnzuRig::Saddle(const FTransform& Support,float Board,float Dash)
{
    PigBody=Support;
    Mounted=Board;
    Sprint=Dash;
}

void FAnzuRig::Straddle()
{
    const auto& Ride=PigBody;
    const FVector3f Hip=(Joints[5].Position+Joints[9].Position)*.5f;
    const FVector3f Seat=BodyPoint(RiderHips(Ride));
    const FVector3f Correction=(Seat-Hip)*Mounted;
    for (auto& J:Joints) J.Position+=Correction;
    const float Curl=Mounted*(9.f+11.f*Sprint);
    Bend(125,-Curl);
    Bend(127,Curl*.73f);
    for (int32 I=0;I<2;++I)
    {
        const int32 Leg=I==0?5:9,Arm=I==0?212:233;
        const float Side=I?1.f:-1.f;
        auto Direction=[&](FVector V)
        {
            return FVector3f(Body->GetComponentQuat().UnrotateVector(Ride.TransformVectorNoScale(V)));
        };
        Reach(Leg,Leg+1,Leg+2,BodyPoint(Ride.TransformPosition(FVector(24.,Side*54.5,40.))),Direction({1.54,Side*.85,.22}),Mounted);
        Reach(Arm,Arm+2,Arm+4,BodyPoint(Ride.TransformPosition(FVector(26.,Side*45.,137.))),Direction({-.21,Side,-.68}),Mounted);
        Aim(Leg+2,Leg+3,AnzuPose::D(-Side*.075f,-.38f,-1),Mounted);
        Aim(Arm+4,Arm+11,AnzuPose::D(Side*.15f,-.34f,-1),Mounted);
    }
}
