#include "AnzuVending.h"
#include "AnzuGameMode.h"
#include "AnzuDistrict.h"
#include "AnzuRig.h"
#include "AnzuMedia.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"
#include "Math/RotationMatrix.h"

void FAnzuVending::Setup(AAnzuDistrict* District)
{
    auto Make=[District](int32 Id)
    {
        const FString Path=FString::Printf(TEXT("/Game/Anzu/Architecture/SM_Atelier_%04d.SM_Atelier_%04d"),Id,Id);
        auto* Component=NewObject<UStaticMeshComponent>(District);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetupAttachment(District->GetRootComponent());
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCanEverAffectNavigation(false);
        Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        Component->RegisterComponent();
        return Component;
    };
    TInlineComponentArray<UInstancedStaticMeshComponent*> Groups;
    District->GetComponents(Groups);
    UStaticMesh* Shape=District->ShapeAt(83);
    for (auto* Pool:Groups)
    {
        if (!Shape || Pool->GetStaticMesh()!=Shape) continue;
        for (int32 I=0;I<Pool->GetInstanceCount();++I)
        {
            FTransform Frame;
            if (!Pool->GetInstanceTransform(I,Frame,true)) continue;
            Selected=Stations.Add({Frame,Make(2515)});
            Door(0);
        }
    }
    Can=Make(2514);
    End();
}

int32 FAnzuVending::Find(FVector P) const
{
    int32 Result=INDEX_NONE;
    double Best=DBL_MAX;
    for (int32 I=0;I<Stations.Num();++I)
    {
        const FVector Q=Stations[I].Base.InverseTransformPosition(P);
        if (Q.X<54 || Q.X>161 || FMath::Abs(Q.Y)>74 || FMath::Abs(Q.Z)>34) continue;
        const double Score=FMath::Square(Q.X-96)+FMath::Square(Q.Y);
        if (Score<Best) { Best=Score; Result=I; }
    }
    return Result;
}

bool FAnzuVending::Start(FVector P,float Heading,bool bAnri)
{
    Selected=Find(P);
    if (!Active()) return false;
    From=P;
    InitialYaw=Heading;
    bKick=!bAnri;
    Age=Drink=Relief=0;
    return true;
}

void FAnzuVending::Door(float Open)
{
    auto& Unit=Stations[Selected];
    if (auto* Flap=Unit.Flap.Get())
    {
        const FTransform Hinge(FRotator(-81.f*Open,0,0),FVector(46.3,11.8,40.3));
        Flap->SetWorldTransform(Hinge*Unit.Base);
    }
}

void FAnzuVending::End()
{
    if (Active()) Door(0.f);
    if (Can.IsValid()) Can->SetVisibility(false);
    Selected=INDEX_NONE;
    Age=Drink=Relief=0;
}

void FAnzuVending::Tick(AAnzuWalker& Pawn,FVector Feet,float& Heading,FAnzuMedia& Media,float Dt)
{
    const float Previous=Age;
    Age+=Dt;
    if (Age>=7.65f || !Pawn.GetCharacterMovement()->IsMovingOnGround()) { End(); return; }
    const auto Step=[this](float A,float B){return FMath::SmoothStep(A,B,Age);};
    const auto& Frame=Stations[Selected].Base;
    const float Align=Step(0,.51f);
    const float StepIn=bKick?Step(1.49f,2.07f):1.f;
    const float StepBack=Step(3.07f,3.88f);
    const double Distance=87.+44.6*(1.-StepIn)+22.*StepBack;
    const FVector Target=Frame.TransformPosition(FVector(Distance,8.+16.*StepIn,0));
    FVector P=FMath::Lerp(From,Target,Align);
    P.Z=Feet.Z;
    if (FVector::DistSquared2D(P,Feet)>.01)
        Pawn.SetActorLocation(Pawn.GetActorLocation()+P-Feet,true);
    if (FVector::Dist2D(P,Pawn.GetActorLocation())>9.) { End(); return; }
    Heading=InitialYaw+FMath::FindDeltaAngleDegrees(InitialYaw,float(Frame.Rotator().Yaw))*Align-58.f*StepBack;
    Door(Step(1.08f,1.31f)*(1.f-Step(3.05f,3.47f)));
    Drink=Step(4.57f,4.98f)*(1.f-Step(6.24f,6.62f));
    Relief=Step(6.37f,6.71f)*(1.f-Step(7.1f,7.58f));
    auto Cue=[&](float At,const TCHAR* Sound)
    {
        if (Previous<At && At<=Age) Media.Sound(Sound);
    };
    Cue(1.01f,bKick?TEXT("vend_kick"):TEXT("vend_select"));
    Cue(1.52f,TEXT("vend_drop"));
    Cue(4.04f,TEXT("vend_open"));
    Cue(5.23f,TEXT("vend_sip"));
}

void FAnzuVending::Pose(FAnzuRig& Rig,bool bUniform,bool bShoeless)
{
    using V=FVector3f;
    using Q=FQuat4f;
    const auto Step=[this](float A,float B){return FMath::SmoothStep(A,B,Age);};
    const auto Pulse=[&](float A,float B,float C,float D){return Step(A,B)*(1.f-Step(C,D));};
    const auto Rot=[](V Axis,float Degrees){return Q(Axis,FMath::DegreesToRadians(Degrees));};
    auto& Bones=Rig.Joints;
    const FTransform Local=Stations[Selected].Base.GetRelativeTransform(Rig.Body->GetComponentTransform());
    const auto Point=[&](double X,double Y,double Z){return V(Local.TransformPosition(FVector(X,Y,Z)));};
    const float Down=Crouch();
    const float Load=bKick?Pulse(.38f,.59f,.6f,.87f):0.f;
    const float Plant=bKick?Pulse(.405f,.74f,1.18f,1.52f):0.f;
    const float Chamber=bKick?Pulse(.53f,.807f,1.232f,1.502f):0.f;
    const float Sweep=bKick?Pulse(.68f,1.01f,1.075f,1.39f):0.f;
    const float Extend=bKick?Pulse(.778f,.993f,1.08f,1.307f):0.f;
    const float Return=bKick?Step(1.04f,1.32f):0.f;
    const float Press=bKick?0.f:Pulse(.51f,1.f,1.12f,1.62f);
    const float Swallow=Drink*FMath::Sin(UE_TWO_PI*(Age-5.08f)*1.86f);
    const float Finish=Step(5.15f,6.2f)*Drink;
    const float Sip=Pulse(4.21f,4.98f,6.31f,6.98f);
    const float Hold=Pulse(1.84f,2.5f,7.14f,7.6f);
    const float Take=Step(2.63f,3.31f);
    const float Pull=Step(2.61f,3.02f);
    const float Open=Pulse(3.55f,4.f,4.16f,4.56f);
    const float Prepare=Pulse(.18f,.56f,3.11f,3.8f);
    const float Recoil=Pulse(1.01f,1.08f,1.1f,1.29f);
    const float Drop=FMath::Clamp(46.8f-Point(0,0,0).Z,49.f,61.f);
    const V Delta(6.f*Down+2.f*Plant+6.f*Sweep-2.f*Press,10.f*Plant+1.8f*Chamber,-Drop*Down-4.8f*Load-2.1f*Chamber);
    const V Ankles[]={Bones[7].Position,Bones[11].Position};
    const Q Soles[]={Bones[7].Rotation,Bones[11].Rotation};
    for (auto& Bone:Bones) Bone.Position+=Delta;
    const float Pivot=Plant*18.f+Chamber*22.f+Sweep*27.f;
    if (Plant>0.f)
    {
        Rig.Rotate(4,Rot(V::RightVector,7.f*Chamber+10.f*Sweep)*Rot(V::UpVector,-Pivot));
        const V Stance(Ankles[0].X,12.7f,Ankles[0].Z);
        const V Support=Bones[5].Position-Stance;
        const float Span=(Bones[6].Local.Size()+Bones[7].Local.Size())*(.958f+.027f*Sweep-.013f*Recoil);
        const float Height=FMath::Sqrt(FMath::Max(0.f,Span*Span-Support.SizeSquared2D()));
        const float Shift=FMath::Clamp(Height-Support.Z,-7.f,8.f)*Chamber;
        for (auto& Bone:Bones) Bone.Position.Z+=Shift;
    }
    Rig.Bend(125,-43*Down+14*Chamber+10*Sweep-6*Load-4*Press+5*Drink,-12*Chamber-20*Sweep+6*Recoil-4*Down);
    Rig.Bend(126,-14*Down+4*Chamber+2*Drink,5*Load-5*Sweep);
    Rig.Bend(127,31*Down-16*Chamber-17*Sweep+5*Sip+13*Drink+12*Finish+1.4f*Swallow-9*Open-6*Relief,13*Chamber+19*Sweep-3*Down);
    if (!Rig.bAnri)
    {
        const float BendBack=-5.f*Down-10.f*Chamber+9.f*Sweep-6.f*Sip-17.f*Drink-12.f*Finish;
        for (int32 Id=134;Id<187;++Id)
        {
            if (Bones[Id].Parent!=128) continue;
            const int32 Count=FMath::Min(3,Bones[Id].Last-Id+1);
            for (int32 J=0;J<Count;++J) Rig.Bend(Id+J,BendBack/Count);
        }
    }
    const float Approach=Step(0,.51f);
    const float StepIn=bKick?Step(1.49f,2.07f):0.f;
    const float Back=Step(3.07f,3.88f);
    const V Start=V(Rig.Body->GetComponentTransform().InverseTransformPosition(From));
    for (int32 I=0;I<2;++I)
    {
        const int32 Leg=I?9:5;
        const float Side=I?-1.f:1.f;
        V Goal=Ankles[I];
        Goal.Y=FMath::Lerp(Goal.Y,Side*12.7f,Prepare);
        Goal.X+=(I?5.f:-6.f)*Down;
        auto Place=[I](float Phase,V Travel,V& Ankle)
        {
            const float T=FMath::Clamp(Phase*2.f-I,0.f,1.f);
            Ankle+=Travel*(FMath::SmoothStep(0.f,1.f,T)-Phase);
            Ankle.Z+=6.f*FMath::Sin(PI*T);
        };
        Place(Approach,V(-Start.X,-Start.Y,0).GetClampedToMaxSize(23.f),Goal);
        Place(StepIn,V(-44.6f,16,0),Goal);
        if (I && bKick)
        {
            Goal+=V(-12.f,4.f,0)*Step(1.23f,1.48f)*(1.f-FMath::SmoothStep(.5f,1.f,StepIn));
        }
        Place(Back,V(19,6,0),Goal);
        const float Turn=I?0.f:67.f*Plant+15.f*Sweep;
        const V Pole=Rot(V::UpVector,-Turn).RotateVector(V(-1,Side*(.16f+.44f*Down),0));
        Q Foot=Rot(V::UpVector,-Side*Prepare*9.f-Turn)*Soles[I];
        Rig.Reach(Leg,Leg+1,Leg+2,Goal,Pole,FMath::Max(Prepare,Pulse(0,.12f,3.73f,3.91f)));
        if (I && Chamber>0.f)
        {
            const V Hip=Bones[9].Position;
            const float Span=Bones[10].Local.Size()+Bones[11].Local.Size();
            const float Sole=bShoeless?(bUniform?9.866f:9.998f):(bUniform?11.08f:13.358f);
            const V Contact=Point(50.3f+Sole+16.f*Extend*(1.f-Extend),10.f,0.f);
            const V Run=(Contact-Hip).GetSafeNormal2D()*FMath::Min((Contact-Hip).Size2D(),Span);
            const float Rise=FMath::Sqrt(FMath::Max(0.f,Span*Span-Run.SizeSquared()));
            const V Strike=(Run+V::UpVector*Rise)/Span;
            auto Frame=[](V Axis,V Front)
            {
                return Q(UE::Math::TRotationMatrix<float>::MakeFromZX(-Axis,-Front));
            };
            const V Loaded=FMath::Lerp(V(-1.f,-.33f,-.12f),V(-1.f,-.15f,-.37f),Return);
            const Q Ready=Frame(Loaded,V(0,.41f-.22f*Return,1.f));
            const Q Impact=Frame(Strike,V(0,.84f,.54f));
            const Q Lift=Q::Slerp(Ready,Impact,1.f-(1.f-.47f*Sweep)*FMath::Square(1.f-Extend));
            const V Thigh=(Bones[10].Position-Hip).GetSafeNormal();
            const V Shin=(Bones[11].Position-Bones[10].Position).GetSafeNormal();
            const float RestBend=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Thigh.Dot(Shin),-1.f,1.f)));
            const float Flex=FMath::Lerp(RestBend,(98.f-9.f*Return)*(1.f-Extend),Chamber);
            const Q Upper=Q::Slerp(Frame(Thigh,Pole),Lift,Chamber);
            const Q Lower=Upper*Rot(V::RightVector,-Flex);
            for (int32 Joint=9;Joint<=10;++Joint)
            {
                const V LocalAxis=Bones[Joint+1].Local.GetSafeNormal();
                const Q Neutral=Q::FindBetweenNormals(LocalAxis,-V::UpVector);
                const Q Pose=(Joint==9?Upper:Lower)*Neutral;
                Rig.Rotate(Joint,Pose*Bones[Joint].Rotation.Inverse());
            }
            const Q SoleFlat=Rot(V::ForwardVector,-57.f)*Rot(V::RightVector,90.f);
            const Q Ankle=Q::Slerp(Lower*Rot(V::RightVector,-7.f),SoleFlat,1.f-FMath::Square(1.f-Extend));
            Foot=Q::Slerp(Foot,Ankle,Chamber);
        }
        Rig.Rotate(Leg+2,Foot*Bones[Leg+2].Rotation.Inverse());
    }
    const float Recover=bKick?Pulse(1.21f,1.49f,1.75f,2.05f):0.f;
    const float Guard=bKick?Pulse(.21f,.57f,1.75f,2.05f):0.f;
    if (Guard>0.f)
    {
        Rig.Reach(212,214,216,V(-23.f+13.f*Sweep+8.f*Recover,25.f+4.f*Sweep+9.f*Recover,111.f+9.f*Sweep-23.f*Recover),V(.28f,.94f,-.82f),Guard);
        Rig.Reach(233,235,237,V(15.f+20.f*Sweep-20.f*Recover,-39.f,104.f-7.f*Sweep+5.f*Recoil-18.f*Recover),V(.52f,-.94f,-.32f),Guard);
        for (int32 Arm:{212,233})
        {
            Rig.Aim(Arm+4,Arm+11,Arm==212?V(-.34f-.49f*Recover,-.26f,.76f-1.46f*Recover):V(.62f-.92f*Recover,-.46f,-.69f),Guard);
            for (int32 Finger=Arm+8;Finger<=Arm+17;Finger+=3)
                for (int32 J=0;J<2;++J)
                    Rig.Rotate(Finger+J,Rot(Bones[Arm+4].Rotation.GetUpVector(),(Arm==212?32.f:-9.f)*Guard));
        }
    }
    if (Press>0)
    {
        const V Button=Point(50.5,-4.6,100.5);
        Rig.Reach(233,235,237,Button+V(14,3,-1),V(.2f,-1,-.8f),Press);
        Rig.Aim(237,244,V(-1,-.2f,0),Press);
        Rig.Aim(241,242,Button-Bones[241].Position,Press);
        Rig.Aim(242,243,Button-Bones[242].Position,Press);
        for (int32 Digit:{244,247,250})
        {
            Rig.Aim(Digit,Digit+1,V(-.56f,.78f,-.42f),Press);
            Rig.Aim(Digit+1,Digit+2,V(.19f,.88f,-.17f),Press);
        }
    }
    if (Down>0)
    {
        Rig.Reach(212,214,216,Bones[6].Position+V(6,5,11),V(.48f,1,-.5f),Down);
        Rig.Aim(216,223,V(-.8f,-.23f,-.54f),Down);
    }
    auto* Prop=Can.Get();
    if (!Prop) return;
    Prop->SetVisibility(Age>=1.32f && Age<7.36f);
    if (Age<1.32f) return;
    const float Fall=FMath::Clamp((Age-1.32f)/.2f,0.f,1.f);
    const float Ring=1.f-Step(1.52f,1.92f);
    const float Bounce=FMath::Abs(FMath::Sin((Age-1.52f)*28.f))*1.72f*Ring;
    const V Tray=Point(35+7*Fall+15*Pull,11.8,29.75+4.65*(1-Fall*Fall)+Bounce);
    const auto& Head=Bones[128];
    const V Lips=Head.Position+Head.Rotation.RotateVector(V(-9.18f,0,134.91f)-Head.Rest);
    const float Tip=54.f*Sip+26.f*Drink+34.f*Finish+1.2f*Swallow;
    const Q Angle=Rot(V::RightVector,Tip)*Rot(V::ForwardVector,-90.f*(1.f-Take))*Rot(V::UpVector,11.f*Ring+170.f*Fall-181.f);
    const V Rim=Lips-Angle.RotateVector(V(2.14f,0,5.98f));
    const V Rest=Head.Position+V(-20,-17+11*Open,-37+6*Open-19*Relief-29*Step(6.85f,7.52f));
    V Target=FMath::Lerp(Tray,FMath::Lerp(Rest,Rim,Sip),Take);
    Target.X-=11.f*4.f*Sip*(1.f-Sip);
    Target.X+=4.f*4.f*Take*(1.f-Take);
    Target.Y-=5.f*4.f*Take*(1.f-Take);
    const V Axis=Angle.RotateVector(V::UpVector);
    const V Palm=Angle.RotateVector(V(-.85f,.5268f,0));
    const V Inside=-V::CrossProduct(Axis,Palm);
    const V Offset=Palm*6.1f+Inside*2.45f;
    const V Elbow=V(.24f,-1.f,-1.08f-Sip*.28f);
    Rig.Reach(233,235,237,Target-Offset,Elbow,Hold);
    Rig.Aim(237,244,Palm,Hold);
    const V Along=(Bones[244].Position-Bones[237].Position).GetSafeNormal();
    const V Across=V::VectorPlaneProject(Bones[241].Position-Bones[250].Position,Along).GetSafeNormal();
    const float Twist=FMath::Atan2(Along.Dot(V::CrossProduct(Across,Axis)),Across.Dot(Axis));
    Rig.Rotate(237,Q(Along,Twist*Hold));
    for (int32 Digit=241;Digit<=250;Digit+=3)
    {
        Rig.Aim(Digit,Digit+1,Inside-Palm*.26f,Hold);
        Rig.Aim(Digit+1,Digit+2,-Palm+Inside*.12f,Hold);
    }
    Rig.Aim(238,239,Palm*.92f+Inside*.74f,Hold);
    Rig.Aim(239,240,Palm*.74f-Axis*.28f,Hold);
    #if !UE_BUILD_SHIPPING
    GripGap=(Target-Bones[237].Position-Offset).Size();
#endif
    const V Center=FMath::Lerp(Target,Bones[237].Position+Offset,Step(2.53f,2.65f));
    if (Open>0.f)
    {
        const float Tug=Pulse(3.95f,4.08f,4.12f,4.36f);
        const V Tab=Center+V(1,0,6+Tug*3);
        Rig.Reach(212,214,216,Tab+V(4,13,5),V(.32f,1.f,-.64f),Open);
        Rig.Aim(216,223,V(-.22f,-1,-.29f),Open);
        Rig.Aim(220,221,Tab-Bones[220].Position,Open);
        Rig.Aim(221,222,Tab-Bones[221].Position,Open);
    }
    const FTransform Transform{FQuat(Angle),FVector(Center),FVector(1.-Step(7.15f,7.36f))};
    if (Age<7.36f) Prop->SetWorldTransform(Transform*Rig.Body->GetComponentTransform());
}
