#include "AnzuRest.h"
#include "AnzuRig.h"

namespace AnzuFitting
{
    // Mirror-facing stage coordinates in centimetres. The feet are independent
    // of the moving hip. Lift on the travelling leg and settle on the beat.
    enum class EMark : uint8 { Ready, Star, Frame, Push, Point, Wing, Cross, Bow, Gather, ReachUp, Open, Salute, Land };
    struct FBeat { float Time; EMark Mark; };
    static constexpr FBeat Phrase[]={
        {0.f,EMark::Ready},{.35f,EMark::Star},{.84f,EMark::Point},{1.29f,EMark::Bow},
        {1.72f,EMark::Frame},{2.14f,EMark::Push},{2.57f,EMark::Star},{3.01f,EMark::Point},
        {3.45f,EMark::Wing},{3.91f,EMark::Ready},{4.34f,EMark::Push},{4.78f,EMark::Star},
        {5.23f,EMark::Point},{5.66f,EMark::Point},{6.11f,EMark::Cross},{6.55f,EMark::Point},
        {6.98f,EMark::Wing},{7.42f,EMark::Frame},{7.86f,EMark::Cross},{8.31f,EMark::Frame},
        {8.75f,EMark::Push},{9.18f,EMark::Gather},{9.62f,EMark::Wing},{10.04f,EMark::Frame},
        {10.45f,EMark::Gather},{10.90f,EMark::Point},{11.31f,EMark::ReachUp},
        {11.72f,EMark::Open},{12.10f,EMark::Salute},{12.36f,EMark::Salute},
        {12.71f,EMark::Land},{13.f,EMark::Ready}
    };
    struct FStance
    {
        FVector3f Hip;                  // shift and drop from standing
        FVector3f Feet[2];              // floor targets, Z is the heel lift
        FVector3f Hands[2];             // shoulder-relative wrist targets
        FVector3f Chest;                // pitch, yaw, roll
    };
    static const FStance Marks[]={
        {{ 0, 0, 0},{{0,9,0},{0,-9,0}},{{-6,12,-41},{-6,-12,-41}},{-2,0,0}},
        {{-3,-9,-1},{{-21,5,30},{-2,-11,0}},{{-7,27,34},{-7,-27,34}},{4,6,-4}},
        {{ 2, 4,-9},{{-6,9,0},{4,-8,0}},{{-14,12,13},{-14,-12,13}},{-6,-9,5}},
        {{ 0,11,-10},{{-23,28,0},{17,-22,0}},{{-23,32,5},{-15,-30,5}},{-5,-14,8}},
        {{-2,-4,-6},{{-4,32,0},{2,-32,0}},{{1,10,-25},{-5,-9,43}},{5,9,-7}},
        {{ 0, 8,-1},{{0,9,0},{-27,-9,16}},{{-4,42,-4},{-8,-28,30}},{5,9,-9}},
        {{-4, 0,-7},{{-9,12,0},{6,-12,0}},{{-20,-10,-9},{-26,7,-14}},{-11,8,2}},
        {{ 6,-3,-14},{{-6,11,0},{3,-11,0}},{{-16,9,7},{-16,-9,7}},{-16,0,1}},
        // The closing beats keep one foot planted through the arm fan.
        {{-2, 1,-5},{{-3,12,0},{2,-10,0}},{{-23,-3,-4},{-24,4,-11}},{-7,0,0}},
        {{-2,-5,-3},{{-3,25,0},{2,-19,0}},{{-9,25,32},{-8,-24,34}},{3,4,-3}},
        {{ 0,-6,-2},{{-7,22,3},{2,-19,0}},{{-8,41,3},{-6,-36,16}},{1,-6,-7}},
        {{ 0,-9,-1},{{-4,21,4},{2,-16,0}},{{-5,31,29},{-16,-7,13}},{3,-7,-6}},
        {{-1,-2,-3},{{-6,12,0},{2,-11,0}},{{-7,29,-26},{-6,-26,-29}},{-3,0,-1}}
    };

    static FQuat4f Rotation(FVector3f Angles)
    {
        return FQuat4f(FVector3f::UpVector,FMath::DegreesToRadians(Angles.Y))*
               FQuat4f(FVector3f::RightVector,FMath::DegreesToRadians(Angles.X))*
               FQuat4f(FVector3f::ForwardVector,FMath::DegreesToRadians(Angles.Z));
    }
}

void FAnzuRest::MirrorPose(FAnzuRig& Rig)
{
    using namespace AnzuFitting;
    const float Time=FMath::Clamp(HomeAge-1.4f,0.f,13.f);
    int32 I=0;
    while (I+2<int32(UE_ARRAY_COUNT(Phrase)) && Time>Phrase[I+1].Time) ++I;
    const auto& From=Phrase[I];
    const auto& To=Phrase[I+1];
    const FStance& A=Marks[int32(From.Mark)];
    const FStance& B=Marks[int32(To.Mark)];
    const float W=FMath::SmoothStep(0.f,1.f,MirrorBlend);
    const float F=(Time-From.Time)/(To.Time-From.Time);
    const bool bFinal=Time>=8.75f;
    const float Mix=bFinal?FMath::SmoothStep(0.f,1.f,F):FMath::SmoothStep(.05f,.868f,F);
    const float Pulse=From.Mark==To.Mark?0.f:FMath::Square(FMath::Sin(UE_PI*Mix));
    auto Mark=[&](EMark T){ return FMath::Lerp(From.Mark==T?1.f:0.f,To.Mark==T?1.f:0.f,Mix); };
    auto& J=Rig.Joints;
    const FVector3f Standing=(-J[5].Position-J[9].Position)*.5f+FVector3f(-2,0,bBare?80.1f:83.55f);
    const FVector3f Hip=FMath::Lerp(A.Hip,B.Hip,Mix);
    const FVector3f Offset=(Standing+Hip-FVector3f(0,0,(bFinal?.98f:2.15f)*Pulse))*W;
    for (auto& Joint:J) Joint.Position+=Offset;

    float Flex[2]={};
    for (int32 K=0;K<2;++K)
    {
        const int32 Leg=K?9:5;
        const float Side=K?-1.f:1.f;
        const float Swing=FMath::Clamp((A.Feet[K]-B.Feet[K]).Size()/24.f,0.f,1.f);
        const float Delay=K==(I&1)?.0f:.119f;
        const float Step=FMath::SmoothStep(Delay,.744f+Delay,F);
        const float Lift=FMath::Square(FMath::Sin(UE_PI*Step))*Swing;
        FVector3f Goal=FMath::Lerp(A.Feet[K],B.Feet[K],Step);
        const float BareHeight=bBare?10.56f:13.97f;
        const float Tilt=(K==0?-19.f*Mark(EMark::Star)-17.f*Mark(EMark::Salute):15.f*Mark(EMark::Wing))-5.f*Lift;
        const FQuat4f Ankle=Rotation({Tilt,-Side*(6.f+12.f*Mark(EMark::Point)),0});
        Goal.Z+=FMath::Max(-Ankle.RotateVector({-16.8f,0,-BareHeight}).Z,
                             -Ankle.RotateVector({5.3f,0,-BareHeight}).Z)+5.3f*Lift;
        Rig.Reach(Leg,Leg+1,Leg+2,Goal,{-1.f,Side*(.226f+.294f*Mark(EMark::Point)),.14f},W);
        Rig.Rotate(Leg+2,FQuat4f::Slerp(FQuat4f::Identity,Ankle*J[Leg+2].Rotation.Inverse(),W));
        const FVector3f Thigh=J[Leg+1].Position-J[Leg].Position;
        Flex[K]=W*FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(-Thigh.X,-Thigh.Z)),0.f,62.f);
    }
    // Swing the independent front pleats and petticoat before cloth contact.
    const float Peak=FMath::Max(Flex[0],Flex[1]);
    Rig.Bend(13,.62f*Peak); Rig.Bend(85,.45f*Peak);
    for (int32 K=0;K<2;++K)
    {
        Rig.Bend(K?80:19,.83f*Flex[K]);
        Rig.Bend(K?75:24,.66f*Flex[K]);
        Rig.Bend(K?70:29,.41f*Flex[K]);
        Rig.Bend(K?65:34,.21f*Flex[K]);
        Rig.Bend(K?91:89,.77f*Flex[K]);
        Rig.Bend(K?95:93,.63f*Flex[K]);
        Rig.Bend(K?99:97,.39f*Flex[K]);
    }
    const FVector3f Chest=FMath::Lerp(A.Chest,B.Chest,Mix)*W;
    Rig.Rotate(125,Rotation(Chest*.69f));
    Rig.Rotate(126,Rotation(Chest*.31f));
    Rig.Rotate(127,Rotation({3.8f*Mark(EMark::Star)*W-Chest.X*.45f,-Chest.Y*.66f,Chest.Z*-.39f+3.f*Mark(EMark::Salute)*W}));
    for (int32 K=0;K<2;++K)
    {
        const int32 Arm=K?233:212;
        const float Side=K?-1.f:1.f;
        const float Point=Mark(EMark::Point);
        const float PalmOut=Mark(EMark::Push)+Mark(EMark::Frame)+Mark(EMark::Bow)+(K?Mark(EMark::Salute):0.f);
        const float Cross=Mark(EMark::Cross)+Mark(EMark::Gather);
        const float ArmMix=bFinal?FMath::SmoothStep(K?.045f:0.f,K?1.f:.935f,F):Mix;
        const FVector3f Aim=FMath::Lerp(A.Hands[K],B.Hands[K],ArmMix);
        const float Swing=FMath::Min(1.f,(A.Hands[K]-B.Hands[K]).Size()/37.f);
        const float Fan=To.Mark==EMark::Land || To.Mark==EMark::ReachUp?1.f:0.f;
        const FVector3f Arc=bFinal?FVector3f(-9.f,Side*(5.f+14.f*Fan),2.f)*Pulse*Swing:
            FVector3f(-11.f*Pulse,Side*Pulse*5.2f,3.f*Pulse);
        const FVector3f Shoulder=J[Arm].Position-J[Arm-1].Position;
        Rig.Aim(Arm-1,Arm,Shoulder+FVector3f(-1,0,2.94f*FMath::Clamp(Aim.Z/34.f,0.f,1.f)),W);
        Rig.Reach(Arm,Arm+2,Arm+4,J[Arm].Position+Aim+Arc,
                  {.285f,Side*(.59f+Point),-.63f+.71f*PalmOut},W);
        const FVector3f Forearm=(J[Arm+4].Position-J[Arm+2].Position).GetSafeNormal();
        const FVector3f ReachAxis=FMath::Lerp(Aim.GetSafeNormal(),Forearm,FMath::Lerp(.34f,.72f,FMath::SmoothStep(8.68f,9.02f,Time)));
        const FVector3f Along=FMath::Lerp(ReachAxis,FVector3f(-.184f,.09f*Side,1.f),PalmOut);
        const FVector3f Palm=FMath::Lerp(FVector3f(-.9f,-.25f*Side,.05f),
                                         FVector3f(.05f,-Side,-.31f),Cross+Mark(EMark::Ready)+Mark(EMark::Land));
        Rig.Aim(Arm+4,Arm+11,Along,W);
        if (W>.001f)
        {
            const float Curl=.12f+Point*(K?1.67f:.28f)+.21f*Cross;
            const auto WristBefore=J[Arm+4].Rotation;
            Rig.RelaxHand(Arm,Along,Palm,Curl);
            const auto WristAfter=J[Arm+4].Rotation;
            Rig.Rotate(Arm+4,FQuat4f::Slerp(WristBefore,WristAfter,W)*WristAfter.Inverse());
            if (K && Point>0.f)
            {
                for (int32 Finger:{Arm+11,Arm+14,Arm+17})
                {
                    Rig.Aim(Finger,Finger+1,{-.94f,.13f,-.12f},W*Point);
                    Rig.Aim(Finger+1,Finger+2,{.22f,.1f,-1.f},W*Point);
                }
                Rig.Aim(Arm+5,Arm+6,{-.838f,.463f,.051f},W*Point);
                Rig.Aim(Arm+8,Arm+9,FVector3f::UpVector,W*Point);
                Rig.Aim(Arm+9,Arm+10,FVector3f::UpVector,W*Point);
            }
        }
    }
}

float FAnzuRest::HomeSmile() const
{
    if (MirrorDancing()) return MirrorBlend*(.76f+.152f*FMath::Sin(14.28f*HomeAge));
    if (Action==TEXT("crepe") && !bRising)
        return .79f*FMath::SmoothStep(8.36f,9.22f,HomeAge)*(1.f-FMath::SmoothStep(11.01f,12.72f,HomeAge));
    return 0.f;
}
