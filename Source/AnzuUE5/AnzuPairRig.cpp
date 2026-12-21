#include "AnzuRig.h"
#include "AnzuPair.h"

void FAnzuRig::PairPose(int32 Shot,bool bShoeless)
{
    if (Shot==AnzuPair::Jacks || Shot==AnzuPair::Waiting) return;
    const float Sole=bShoeless?10.1f:13.6f;
    const auto Bank=[this](int32 Id,float Degrees)
    {
        Rotate(Id,FQuat4f(FVector3f::ForwardVector,FMath::DegreesToRadians(Degrees)));
    };
    const auto Hip=[this](float Height)
    {
        const FVector3f Delta=FVector3f(0,0,Height)-(Joints[5].Position+Joints[9].Position)*.5f;
        for (auto& Joint:Joints) Joint.Position+=Delta;
    };
    const auto Leg=[this](int32 Id,FVector3f Goal,FVector3f Pole,float Pitch,float Yaw=0.f)
    {
        Reach(Id,Id+1,Id+2,Goal,Pole,1.f);
        const auto Foot=FQuat4f(FVector3f::UpVector,FMath::DegreesToRadians(Yaw))*
            FQuat4f(FVector3f::RightVector,FMath::DegreesToRadians(Pitch));
        Rotate(Id+2,Foot*Joints[Id+2].Rotation.Inverse());
    };
    const auto Arm=[this](int32 Id,FVector3f Wrist,FVector3f Pole,FVector3f Palm)
    {
        Reach(Id,Id+2,Id+4,Wrist,Pole,1.f);
        Aim(Id+4,Id+11,Palm,1.f);
    };
    auto Fold=[&](float Bias)
    {
        Hip(10.3f);
        for (const int32 Id:{5,9})
        {
            const float Side=Id==5?1.f:-1.f;
            Leg(Id,{-54.f,Side*4.5f+Bias, Sole},{0,-Side*.048f,1},0,-Side*3.f);
        }
        Bend(125,-8.f);
        Bend(127,6.f);
    };
    if (Shot==AnzuPair::Hug)
    {
        if (bAnri)
        {
            Fold(3.f);
            Bank(127,12.f);
            Bend(127,4,7);
            Arm(212,{-34,-2,38},{.06f,1,-.56f},{.32f,-1,-.16f});
            Arm(233,{-33,3,32},{.06f,-1,-.58f},{.30f,1,-.32f});
        }
        else
        {
            Hip(42.1f);
            Leg(5,{31,8,7.6f},{-1,0,-1},-130);
            Leg(9,{31,-8,7.6f},{-1,0,-1},-130);
            Bank(125,-28.f);
            Bank(127,-9.f);
            Bend(125,-9,-16);
            Bend(127,-11,-6);
            Arm(212,{6,49,58},{.8f,.5f,.32f},{-.45f,.08f,-1});
            Arm(233,{-17,37,80},{-1,.1f,-.14f},{.62f,1,-.16f});
        }
        return;
    }
    if (Shot==AnzuPair::Ride)
    {
        if (bAnri)
        {
            Hip(42.1f);
            Leg(9,{-37,-9,Sole},{-1,-.1f,1},0,5);
            Leg(5,{31,9,7.6f},{-1,.08f,-1},-130);
            Bend(125,-12);
            Bend(127,7);
            for (int32 Id:{212,233})
            {
                const float Side=Id==212?1.f:-1.f;
                Arm(Id,{-17,Side*23,61},{.42f,Side,-.72f},{-.46f,-Side,.38f});
            }
        }
        else
        {
            Hip(89.f);
            for (int32 Id:{5,9})
            {
                const float Side=Id==5?1.f:-1.f;
                Leg(Id,{-25,Side*17,43},{-.82f,Side*.91f,.49f},-33,-Side*7.f);
            }
            Bend(125,-12,9);
            Bank(126,7);
            Bend(127,6,-6);
            Arm(212,{-18,10,117},{-.13f,1,.32f},{-.78f,-.48f,-.3f});
            Arm(233,{-13,-48,143},{-.56f,-.43f,-.81f},{-.12f,-1,.35f});
            Aim(241,243,FVector3f(-.12f,-1,.35f),1.f);
            for (int32 Finger:{244,247,250})
            {
                Aim(Finger,Finger+1,FVector3f(.77f,-.3f,-.69f),.96f);
                Aim(Finger+1,Finger+2,FVector3f(.86f,.7f,-.18f),1.f);
            }
        }
        return;
    }
    if (Shot==AnzuPair::Heart)
    {
        const float Side=bAnri?1.f:-1.f;
        Fold(5.f*Side);
        Bank(125,9.f*Side);
        Bank(127,6.f*Side);
        const int32 Outer=bAnri?212:233;
        const int32 Inner=bAnri?233:212;
        Reach(Outer,Outer+2,Outer+4,{-4,-Side*10.35f,90.f},{-.04f,Side,.16f},1.f);
        RelaxHand(Outer,{.045f,-Side,-.34f},FVector3f::DownVector,.17f);
        Reach(Inner,Inner+2,Inner+4,{-22,-Side*12.f,18.f},{.57f,-Side*.34f,-.7f},1.f);
        RelaxHand(Inner,{-.9f,Side*.44f,-.59f},FVector3f::DownVector,.20f);
        return;
    }
    if (Shot==AnzuPair::Wave)
    {
        if (bAnri)
        {
            Hip(Sole+69.f);
            Leg(9,{5,-15,Sole},{-1,.1f,0},0,9);
            Leg(5,{-6,7,Sole},{-1,-.05f,0},0,2);
            Bank(125,-8.f);
            Bend(125,1.f,-18.f);
            Bend(127,3.f,12.f);
            Bank(127,12.f);
            Arm(233,{-15,0,123},{-.38f,-1,-.48f},{.3f,.08f,1});
            Arm(212,{-10,18,82},{.67f,.58f,-1},{-.35f,-.27f,-1});
        }
        else
        {
            Hip(Sole+63.f);
            Leg(5,{-13,12,Sole},{-1,-.22f,0},0,6);
            Leg(9,{14,-9,Sole},{-1,.1f,0},0,-6);
            Bend(125,-29,6);
            Bend(126,-11);
            Bank(125,8);
            Bend(127,34,-4);
            Bank(127,-12);
            const auto& Head=Joints[128].Position;
            Arm(212,Head+FVector3f(-17,21,4),{-.12f,1,-.91f},{-.16f,.12f,1.f});
            for (int32 I=0;I<4;++I)
                Aim(220+3*I,222+3*I,FVector3f(-.08f,-.34f+.28f*I,1),1.f);
            Arm(233,Joints[10].Position+FVector3f(-7,-2,8),{.22f,-1,-.55f},{-.14f,.08f,-1});
        }
    }
}
