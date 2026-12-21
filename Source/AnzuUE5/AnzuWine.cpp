#include "AnzuRest.h"
#include "AnzuRig.h"
#include "AnzuDistrict.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace AnzuWine
{
    constexpr int32 Sides=40;
    struct FSurface
    {
        TArray<FVector> Points,Normals;
        TArray<FVector2D> UV;
        TArray<int32> Faces;
        void Ring(double Radius,double Z,FVector2D Slope)
        {
            const int32 Base=Points.Num();
            for (int32 I=0;I<Sides;++I)
            {
                const double Angle=UE_TWO_PI*I/Sides;
                const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
                Points.Add(Radial*Radius+FVector(0,0,Z));
                Normals.Add((Radial*Slope.Y-FVector::UpVector*Slope.X).GetSafeNormal());
                UV.Emplace(double(I)/Sides,Z*.04);
                if (Base)
                {
                    const int32 A=Base+I,B=Base+(I+1)%Sides;
                    Faces.Append({A-Sides,A,B,B,B-Sides,A-Sides});
                }
            }
        }
        void Build(UProceduralMeshComponent* Mesh,int32 Id,UMaterialInterface* Finish)
        {
            Mesh->CreateMeshSection(Id,Points,Faces,Normals,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
            Mesh->SetMaterial(Id,Finish);
        }
    };

    void Profile(UProceduralMeshComponent* Mesh,UMaterialInterface* Finish,TArray<FVector2D> Line)
    {
        FSurface Form;
        for (int32 I=0;I<Line.Num();++I)
            Form.Ring(Line[I].X,Line[I].Y,Line[FMath::Min(I+1,Line.Num()-1)]-Line[FMath::Max(0,I-1)]);
        Form.Build(Mesh,Mesh->GetNumSections(),Finish);
    }

    double Bowl(double Z)
    {
        const double T=FMath::Clamp((Z-4.2)/10.3,0.,1.);
        return .38+3.81*FMath::Sqrt(1.-FMath::Square(1.-FMath::Min(T*1.85,1.)))-1.03*FMath::SmoothStep(.47,1.,T);
    }

    void Pour(UProceduralMeshComponent* Mesh,UMaterialInterface* Red,double Tilt,double Drank)
    {
        const double Slope=FMath::Tan(FMath::DegreesToRadians(Tilt));
        const double Level=FMath::Min(10.5-1.9*Drank,14.42-3.15*Slope);
        FSurface Liquid;
        constexpr int32 Rings=13;
        const bool bFirst=Mesh->GetNumSections()<3;
        for (int32 R=0;R<=Rings+2;++R)
            Liquid.Ring(1,0,FVector2D(0,1));
        for (int32 I=0;I<Sides;++I)
        {
            const double Angle=UE_TWO_PI*I/Sides;
            const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0);
            double Low=4.22,High=14.45;
            for (int32 Iter=0;Iter<12;++Iter)
            {
                const double H=.5*(Low+High);
                if (H-Level>Slope*Out.X*(Bowl(H)-.09)) High=H;
                else Low=H;
            }
            for (int32 R=0;R<=Rings+2;++R)
            {
                const double H=FMath::Lerp(4.22,Low,FMath::Min(1.,double(R)/Rings));
                const int32 K=R*Sides+I;
                Liquid.Points[K]=R==Rings+2?FVector(0,0,Level):Out*(Bowl(H)-.09)+FVector(0,0,H);
                Liquid.Normals[K]=R>Rings?FVector(-Slope,0,1).GetSafeNormal():
                    (Out+FVector(0,0,(Bowl(H-.02)-Bowl(H+.02))*25.)).GetSafeNormal();
            }
        }
        if (bFirst) Liquid.Build(Mesh,2,Red);
        else Mesh->UpdateMeshSection(2,Liquid.Points,Liquid.Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
    }
}

void FAnzuRest::PrepareWine()
{
    using namespace AnzuWine;
    if (Glass.IsValid() && Bottle.IsValid()) return;
    auto Make=[this]()
    {
        auto* Part=NewObject<UProceduralMeshComponent>(Map.Get());
        Map->AddInstanceComponent(Part);
        Part->SetupAttachment(Map->GetRootComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    };
    auto Finish=[this](int32 Id,FLinearColor Color,float Rough)
    {
        auto* Material=UMaterialInstanceDynamic::Create(Map->MaterialAt(Id),Map.Get());
        Material->SetVectorParameterValue(TEXT("Tint"),Color);
        Material->SetScalarParameterValue(TEXT("Rough"),Rough);
        return Material;
    };
    auto* Cup=Make();
    auto* Flask=Make();
    Glass=Cup;
    Bottle=Flask;
    auto* Crystal=Finish(186,{.84f,.94f,1.f},.08f);
    Crystal->SetScalarParameterValue(TEXT("Transparency"),.16f);
    auto* GlassEdge=Finish(186,{.92f,.96f,1.f},.1f);
    GlassEdge->SetScalarParameterValue(TEXT("Transparency"),.44f);
    auto* Red=Finish(183,{.26f,.005f,.027f},.13f);
    auto* Dark=Finish(183,{.015f,.043f,.024f},.12f);
    auto* Foil=Finish(118,{.46f,.018f,.046f},.24f);
    auto* Gold=Finish(118,{.95f,.58f,.19f},.26f);
    auto* Label=Finish(106,{.94f,.83f,.60f},.55f);
    TArray<FVector2D> Wall;
    for (int32 I=0;I<=23;++I)
    {
        const double Height=4.2+10.3*I/23.;
        Wall.Emplace(Bowl(Height),Height);
    }
    for (int32 I=23;I>=0;--I) Wall.Add(FVector2D(Wall[I].X-.065,Wall[I].Y));
    Profile(Cup,Crystal,MoveTemp(Wall));
    Profile(Cup,GlassEdge,{{0,-5.4},{3.15,-5.4},{3.27,-5.3},{3.16,-5.15},{1.2,-4.98},{.37,-4.63},{.19,-4.25},{.17,3.5},{.48,4.2},{0,4.32}});
    Pour(Cup,Red,0,0);
    Profile(Cup,GlassEdge,{{3.1,14.41},{3.2,14.48},{3.16,14.57},{3.07,14.53}});
    Profile(Flask,Dark,{{0,-17.5},{2.3,-18.3},{3.09,-18.3},{3.36,-18.06},{3.4,-17.5},{3.4,-1.5},{3.23,-.41},{2.81,.4},{1.64,1.57},{1.29,2.22},{1.19,3.2},{1.18,9.55},{1.33,9.72},{1.33,10.52},{1.02,10.6},{.87,10.4},{.84,8.7},{0,8.7}});
    Profile(Flask,Foil,{{1.22,5.45},{1.22,9.5},{1.38,9.69},{1.38,10.48},{1.3,10.59}});
    Profile(Flask,Gold,{{1.25,5.6},{1.25,5.91}});
    Profile(Flask,Label,{{3.43,-15.1},{3.43,-6.25}});
    Profile(Flask,Gold,{{3.46,-14.88},{3.46,-14.57}});
    Profile(Flask,Gold,{{3.46,-6.76},{3.46,-6.47}});
    Profile(Flask,Foil,{{3.47,-12.2},{3.47,-9.35}});
}

void FAnzuRest::EndDrink()
{
    WineAge=-1.f;
    Blush=0.f;
    bToast=false;
    if (Glass.IsValid()) Glass->SetVisibility(false);
    if (Bottle.IsValid()) Bottle->SetVisibility(false);
}

void FAnzuRest::Drink(FAnzuRig& Rig)
{
    const auto Step=[this](float A,float B){return FMath::SmoothStep(A,B,WineAge);};
    const float Hold=Step(0.f,.76f)*(1.f-Step(8.27f,9.15f));
    const float Show=Step(.39f,.69f)*(1.f-Step(8.3f,8.63f));
    const float Raise=Step(.87f,1.98f)*(1.f-Step(2.61f,3.43f));
    const float Approach=Step(2.61f,3.65f)*(1.f-Step(5.20f,6.51f));
    const float Sip=Step(3.61f,4.44f)*(1.f-Step(4.85f,5.33f));
    const float Finish=Step(5.76f,7.46f);
    const float Tilt=13.f*Approach+43.f*Sip;
    const float Sway=FMath::Sin(WineAge*3.1f)*Hold;
    auto& Bones=Rig.Joints;
    Rig.Bend(125,3.f*Raise+4.5f*Sip-2.f*Blush,2.f*Sway-5.f*Raise);
    Rig.Bend(127,7.f*Raise+10.f*Sip-4.f*Blush,-6.f*Approach);
    const auto& Head=Bones[128];
    const FVector3f Mouth=Head.Position+Head.Rotation.RotateVector(FVector3f(-9.18f,0,134.91f)-Head.Rest);
    const FQuat4f Tip(FVector3f::RightVector,FMath::DegreesToRadians(Tilt));
    const FVector3f Rim=Mouth-Tip.RotateVector(FVector3f(3.15f,0,14.5f));
    const FVector3f Carry=Head.Position+FVector3f(-18.f,16.f,-27.f+Sway-9.f*Finish);
    const FVector3f Cheer=Head.Position+FVector3f(-19.f,24.f,15.f+Sway);
    FVector3f CupCenter=FMath::Lerp(FMath::Lerp(Carry,Cheer,Raise),Rim,Approach);
    CupCenter.X-=13.f*4.f*Approach*(1.f-Approach);
    const FVector3f Flask=Head.Position+FVector3f(-12.f,-23.5f-.85f*Raise,-35.f+3.f*Raise+Sway);
    const FQuat4f Lean(FVector3f::ForwardVector,FMath::DegreesToRadians(6.f+Sway));
    auto Grasp=[&](int32 Arm,FVector3f Target,FQuat4f TiltQ,USceneComponent* Prop)
    {
        const bool bCup=Arm==212;
        const float Side=bCup?1.f:-1.f;
        const int32 Wrist=Arm+4;
        const FVector3f Axis=TiltQ.RotateVector(FVector3f::UpVector);
        const FVector3f Palm=TiltQ.RotateVector(FVector3f(-.86f,-.51f*Side,0.f));
        const FVector3f Inside=FVector3f::CrossProduct(Axis,Palm)*Side;
        const FVector3f Offset=Palm*5.65f+Inside*(bCup?1.46f:2.06f);
        const FVector3f Elbow=bCup?FVector3f(.28f,1.f,-.8f):FVector3f(.32f,-.76f,-.8f);
        Rig.Reach(Arm,Arm+2,Wrist,Target-Offset,Elbow,Hold);
        Rig.Aim(Wrist,Wrist+7,Palm,Hold);
        const auto Along=(Bones[Wrist+7].Position-Bones[Wrist].Position).GetSafeNormal();
        const auto Across=FVector3f::VectorPlaneProject(Bones[Wrist+4].Position-Bones[Wrist+13].Position,Along).GetSafeNormal();
        const float Twist=FMath::Atan2(Along.Dot(FVector3f::CrossProduct(Across,Axis)),Across.Dot(Axis));
        Rig.Rotate(Wrist,FQuat4f(Along,Twist*Hold));
        for (int32 Finger=Wrist+4;Finger<=Wrist+13;Finger+=3)
        {
            Rig.Aim(Finger,Finger+1,Inside-Palm*(bCup?.62f:.21f),Hold);
            Rig.Aim(Finger+1,Finger+2,-Palm-Inside*.18f,Hold);
        }
        Rig.Aim(Wrist+1,Wrist+2,Palm*.92f+Inside*.73f,Hold);
        Rig.Aim(Wrist+2,Wrist+3,Palm*.74f-Axis*.28f,Hold);
        const FVector3f Grip=Bones[Wrist].Position+Offset;
        Prop->SetVisibility(Show>.01f);
        if (Show>.01f)
        {
            const FVector3f Origin=bCup?Grip:Grip-Axis*3.38f;
            const FTransform Local{FQuat(TiltQ),FVector(Origin),FVector(double(Show))};
            Prop->SetWorldTransform(Local*Figure->GetComponentTransform());
        }
    };
    Grasp(212,CupCenter,Tip,Glass.Get());
    Grasp(233,Flask,Lean,Bottle.Get());
    if (Show>.01f)
    {
        auto* Cup=CastChecked<UProceduralMeshComponent>(Glass.Get());
        AnzuWine::Pour(Cup,Cup->GetMaterial(2),Tilt,Step(4.12f,5.21f));
    }
}
