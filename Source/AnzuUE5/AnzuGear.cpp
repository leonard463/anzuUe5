#include "AnzuGear.h"
#include "AnzuGameMode.h"
#include "AnzuDistrict.h"
#include "AnzuEffects.h"
#include "AnzuMedia.h"
#include "AnzuMenu.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace AnzuProps
{
    using FMesh=UProceduralMeshComponent;
    using FMat=UMaterialInterface;
    FMesh* Make(AAnzuDistrict* Owner)
    {
        auto* Mesh=NewObject<FMesh>(Owner);
        Mesh->SetupAttachment(Owner->GetRootComponent());
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetVisibility(false);
        Mesh->RegisterComponent();
        return Mesh;
    }

    struct FSurface
    {
        TArray<FVector> P,N;
        TArray<FVector2D> UV;
        TArray<int32> Faces;
        TArray<FColor> Colors;
        void Quad(FVector Center,FVector U,FVector V,FVector Normal)
        {
            const int32 A=P.Num();
            P.Append({Center-U-V,Center+U-V,Center+U+V,Center-U+V});
            UV.Append({{0,0},{1,0},{1,1},{0,1}});
            for (int32 I=0;I<4;++I) { N.Add(Normal.GetSafeNormal()); }
            if ((U^V).Dot(Normal)>0) { Faces.Append({A,A+2,A+1,A,A+3,A+2}); }
            else { Faces.Append({A,A+1,A+2,A,A+2,A+3}); }
        }
        void Build(FMesh* Mesh,FMat* Material)
        {
            const int32 Id=Mesh->GetNumSections();
            Mesh->CreateMeshSection(Id,P,Faces,N,UV,Colors,{},false);
            Mesh->SetMaterial(Id,Material);
        }
    };

    void Turn(FMesh* Mesh,FMat* Material,const TArray<FVector2D>& Profile,FVector Origin=FVector::ZeroVector)
    {
        constexpr int32 Segments=32;
        FSurface S;
        for (int32 K=0;K<Profile.Num();++K)
        {
            const auto Slope=Profile[FMath::Min(K+1,Profile.Num()-1)]-Profile[FMath::Max(K-1,0)];
            for (int32 I=0;I<Segments;++I)
            {
                const double A=UE_TWO_PI*I/Segments;
                const FVector Unit(FMath::Cos(A),FMath::Sin(A),0);
                S.P.Add(Origin+Unit*Profile[K].X+FVector(0,0,Profile[K].Y));
                S.N.Add((Unit*Slope.Y-FVector::UpVector*Slope.X).GetSafeNormal());
                if (K)
                {
                    const int32 U=K*Segments+I,V=K*Segments+(I+1)%Segments;
                    S.Faces.Append({U-Segments,U,V,V,V-Segments,U-Segments});
                }
            }
        }
        S.Build(Mesh,Material);
    }

    void Ring(FMesh* Mesh,FMat* Mat,double Height,double Radius,double Wire)
    {
        FSurface S;
        constexpr int32 Around=44,Sides=10;
        for (int32 I=0;I<Around;++I)
        {
            const double A=UE_TWO_PI*I/Around;
            const FVector Radial(0,FMath::Cos(A),FMath::Sin(A));
            for (int32 J=0;J<Sides;++J)
            {
                const double B=UE_TWO_PI*J/Sides;
                const FVector Normal=Radial*FMath::Cos(B)+FVector::ForwardVector*FMath::Sin(B);
                S.P.Add(FVector(0,0,Height)+Radial*Radius+Normal*Wire);
                S.N.Add(Normal);
                const int32 U=I*Sides,V=((I+1)%Around)*Sides,K=(J+1)%Sides;
                S.Faces.Append({U+J,U+K,V+K,U+J,V+K,V+J});
            }
        }
        S.Build(Mesh,Mat);
    }

    void Leaf(FMesh* Mesh,FMat* Mat,double Angle,double Size,FVector Base)
    {
        FSurface S;
        const FVector U(0,FMath::Cos(Angle),FMath::Sin(Angle)),V(0,-U.Z,U.Y);
        S.P.Add(Base+U*(.45*Size));
        S.N.Add(-FVector::ForwardVector);
        for (int32 I=0;I<36;++I)
        {
            const double T=UE_TWO_PI*I/36.,Sin=FMath::Sin(T);
            const double X=(17.+13.*FMath::Cos(T)-5.*FMath::Cos(2*T)-2.*FMath::Cos(3*T)-FMath::Cos(4*T))/29.;
            const double Y=.54*Sin*Sin*Sin;
            S.P.Add(Base+(U*X+V*Y+FVector(.26*FMath::Abs(Y)-.09*X,0,0))*Size);
            S.N.Add((-FVector::ForwardVector+V*(.45*Y)-U*.1).GetSafeNormal());
            S.Faces.Append({0,1+I,1+(I+1)%36});
        }
        S.Build(Mesh,Mat);
    }

    void Volume(FMesh* Mesh,FVector Center,FVector Right,FVector Down,FVector Top,
        FMat* Cover,FMat* Back,FMat* Paper,FMat* Binding)
    {
        FSurface Front,Rear,Edges,Spine;
        Front.Quad(Center+Top,Right,Down,Top);
        Rear.Quad(Center-Top,-Right,Down,-Top);
        Edges.Quad(Center+Right,Top,Down,Right);
        Edges.Quad(Center+Down,Right,Top,Down);
        Edges.Quad(Center-Down,Right,Top,-Down);
        Spine.Quad(Center-Right,Top,Down,-Right);
        for (int32 I=0;I<2;++I)
        {
            const FVector Border=Top*(I?-.95:.95);
            Spine.Quad(Center+Right+Border,Top*.055,Down,Right);
            for (double Side:{-1.,1.})
            {
                Spine.Quad(Center+Down*Side+Border,Right,Top*.055,Down*Side);
            }
        }
        Front.Build(Mesh,Cover);
        Rear.Build(Mesh,Back);
        Edges.Build(Mesh,Paper);
        Spine.Build(Mesh,Binding);
    }
}

void AAnzuWalker::PrepareGear()
{
    using namespace AnzuProps;
    auto& Kit=Effects->Kit;
    auto Paint=[this](uint32 Hex,float Rough=.49f,float Metal=0.f,float Light=0.f)
    {
        auto* Mat=UMaterialInstanceDynamic::Create(Map->MaterialAt(106),Map.Get());
        Mat->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(FColor(Hex>>16,(Hex>>8)&255,Hex&255)));
        Mat->SetScalarParameterValue(TEXT("Rough"),Rough);
        Mat->SetScalarParameterValue(TEXT("Metal"),Metal);
        Mat->SetScalarParameterValue(TEXT("Fill"),Light);
        return Mat;
    };
    auto Print=[this](const TCHAR* Picture)
    {
        auto* M=UMaterialInstanceDynamic::Create(Map->MaterialAt(243),Map.Get());
        M->SetTextureParameterValue(TEXT("albedo"),Media->Image(Picture));
        M->SetScalarParameterValue(TEXT("Rough"),.63f);
        M->SetScalarParameterValue(TEXT("Fill"),.045f);
        return M;
    };
    auto* Gold=Paint(0xfac065,.245f,.64f);
    auto* Case=Paint(0x336666,.35f,.47f);
    auto* Rim=Paint(0x173033,.42f);
    auto* Pink=Paint(0xed7086,.31f);
    auto* Jade=Paint(0x429866,.54f,0.f,.07f);
    auto* Lime=Paint(0x97cc51,.46f,0.f,.11f);
    auto* Paper=Paint(0xffedd0,.76f);
    auto* Binding=Paint(0x197365,.43f);
    auto* Front=Print(TEXT("Gear/cover"));
    auto* Back=Print(TEXT("Gear/back"));
    Kit.Book=Make(Map);
    Volume(Kit.Book,{0,0,0},{0,-7.7,0},{10.25,0,0},{0,0,1.13},Front,Back,Paper,Binding);
    if (!bSeaside)
    {
        auto* Reader=Make(Map);
        for (int32 Side:{-1,1})
        {
            const FVector Right=FVector(.276*Side,.961,0)*9.92;
            const FVector Outside=FVector(-.961,.276*Side,0)*.96;
            Volume(Reader,Right*double(Side),Right,{0,0,-13.},Outside,Side>0?Front:Back,
                Print(Side>0?TEXT("Gear/page0"):TEXT("Gear/page1")),Paper,Binding);
        }
        Turn(Reader,Binding,{{0,-13.},{1.04,-13.},{1.04,13.},{0,13.}});
        Rest->Textbook=Reader;
    }
    for (int32 I=1;I<AnzuGear::Count;++I) { Kit.Items[I]=Make(Map); }
    auto* Torch=Kit.Items[AnzuGear::Torch];
    Turn(Torch,Case,{{0,-7.9},{1.5,-7.9},{1.65,-7.7},{1.65,5.3},{2.74,7.75},{2.74,9.4},{0,9.4}});
    Turn(Torch,Rim,{{0,-8.13},{1.71,-8.13},{1.74,-7.4},{1.66,-7.28}});
    for (int32 I=-3;I<=3;++I)
    {
        const double Z=I*1.17;
        Turn(Torch,Rim,{{1.6,Z-.13},{1.74,Z-.08},{1.74,Z+.08},{1.6,Z+.13}});
    }
    Turn(Torch,Gold,{{1.65,4.72},{1.82,4.83},{1.82,5.34},{1.66,5.42}});
    Turn(Torch,Gold,{{2.66,8.34},{2.91,8.46},{2.91,9.69},{2.65,9.91},{2.39,9.91},{2.32,9.46}});
    Turn(Torch,Paint(0xfffadd,.15f,0.f,12.f),{{2.51,9.54},{2.17,9.75},{0,9.8}});
    Kit.Beam=NewObject<USpotLightComponent>(Map);
    Kit.Beam->SetupAttachment(Torch);
    Kit.Beam->SetRelativeLocationAndRotation(FVector(0,0,10.2),FRotator(90,0,0));
    Kit.Beam->SetIntensityUnits(ELightUnits::Lumens);
    Kit.Beam->SetIntensity(8600.f);
    Kit.Beam->SetLightColor(FLinearColor(1.f,.946f,.837f));
    Kit.Beam->SetInnerConeAngle(11.f);
    Kit.Beam->SetOuterConeAngle(24.f);
    Kit.Beam->SetAttenuationRadius(2450.f);
    Kit.Beam->SetSourceRadius(1.8f);
    Kit.Beam->SetCastShadows(true);
    Kit.Beam->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
    Kit.Beam->SetVisibility(false);
    Kit.Beam->RegisterComponent();

    auto* Sprig=Kit.Items[AnzuGear::Clover];
    Turn(Sprig,Jade,{{0,-5.6},{.22,-5.6},{.15,10.3},{0,10.35}});
    for (int32 I=0;I<4;++I) { Leaf(Sprig,I%2?Jade:Lime,I*UE_HALF_PI+.58,5.55,{-.22,0,10.25}); }
    Turn(Sprig,Gold,{{0,9.8},{.48,10.1},{.44,10.58},{0,10.76}},{-.4,0,0});

    auto* Bell=Kit.Items[AnzuGear::Bell];
    Turn(Bell,Paint(0x823e29),{{0,-6},{1.13,-5.3},{.86,-3.8},{.85,3.6},{1.32,4.3},{1.22,5.3},{0,5.56}});
    Turn(Bell,Gold,{{0,-5.82},{2.21,-6.41},{3.03,-8.6},{4.39,-11.1},{4.68,-11.31},
        {4.72,-10.85},{4.22,-10.46},{3.54,-8.12},{3.33,-6.65},{2.92,-5.87},{1.58,-5},{1.28,-4.22},{0,-4.22}});
    Turn(Bell,Gold,{{0,-12.16},{.88,-11.58},{.9,-10.74},{.14,-10.32},{.14,-5.7}});
    Turn(Bell,Gold,{{0,4.8},{1.37,5.33},{1.08,6.22},{0,6.58}});
    for (double Side:{-1.,1.}) { Leaf(Bell,Pink,Side>0?.16:UE_PI-.16,2.85,{-1.21,0,-4.79}); }

    auto* Wand=Kit.Items[AnzuGear::Wand];
    Turn(Wand,Pink,{{0,-6.62},{.91,-6.58},{1.1,-5.8},{1.1,4.34},{.82,4.87},{.34,5.13},{.33,10.3},{0,10.52}});
    Turn(Wand,Gold,{{1.08,3.83},{1.21,3.88},{1.21,4.41},{.99,4.55}});
    Ring(Wand,Pink,14.4,4.22,.37);
    Ring(Wand,Paint(0xf8d4fa,.28f,0.f,.15f),14.4,3.86,.09);
    Kit.Trail=Make(Map);
    Kit.Trail->SetCastShadow(false);
    Kit.Trail->SetTranslucentSortPriority(7);
    Kit.Trail->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_Petals.M_Petals")));
}

void FAnzuRig::CarryLeft(bool bFullSkirt)
{
    const bool Torch=Equipped==AnzuGear::Torch;
    const bool Bell=Equipped==AnzuGear::Bell;
    const float Walking=Move.Weight*FMath::Sin(UE_TWO_PI*Move.Cycle);
    const float Angle=Torch?-97.5f+Walking*1.1f:Bell?-44.f+Walking*12.f:-55.f+Walking*5.f;
    const FQuat4f Twist(FVector3f::RightVector,FMath::DegreesToRadians(Angle));
    const FQuat4f Roll(FVector3f::ForwardVector,FMath::DegreesToRadians(Torch?0.f:Bell?14.f:-7.f));
    const FQuat4f Tool=Roll*Twist;
    const FVector3f Axis=Tool.RotateVector(FVector3f::UpVector);
    const FVector3f Palm=Tool.RotateVector(FVector3f(-.916515f,.4f,0.f));
    const FVector3f Curl=FVector3f::CrossProduct(Axis,Palm);
    const float Radius=Torch?1.7f:Equipped==AnzuGear::Clover?.23f:1.f;
    const FVector3f Offset=Palm*5.79f+Curl*(.89f+Radius);
    const float Low=1.f-FMath::SmoothStep(55.f,84.f,Joints[212].Position.Z);
    const float SwingX=Walking*(Torch?1.9f:3.25f);
    const float Space=bFullSkirt?1.f:0.f;
    Aim(212,214,FVector3f(.35f+SwingX,8.25f+Space,-22.f),1.f);
    Aim(214,216,FVector3f(-7.8f-3.8f*Space+.55f*SwingX-11.f*Low,
        6.f+Space*3.85f+(Bell?1.35f:0.f),-18.f+15.f*Low),1.f);
    Aim(216,223,Palm,1.f);
    const FVector3f Across=FVector3f::VectorPlaneProject(Joints[220].Position-Joints[229].Position,Palm).GetSafeNormal();
    const float Turn=FMath::Atan2(Palm.Dot(FVector3f::CrossProduct(Across,Axis)),Across.Dot(Axis));
    Rotate(216,FQuat4f(Palm,Turn));
    for (int32 Id=220;Id<=229;Id+=3)
    {
        Aim(Id,Id+1,Curl+Palm*(.38f*Radius-.22f),1.f);
        Aim(Id+1,Id+2,-Palm+Curl*(.48f*Radius-.49f),1.f);
    }
    Aim(217,218,Palm*.66f+Curl*.76f,1.f);
    Aim(218,219,Palm*.64f-Axis*.67f,1.f);
    Carried=Equipped;
    const FVector3f Center=Joints[216].Position+Offset;
    CarryStart=Center-Axis*(Torch?7.9f:Bell?10.65f:4.f);
    CarryEnd=Center+Axis*(Torch?9.3f:Bell?5.65f:13.f);
    CarryRadius=Bell?4.9f:3.1f;
    LeftGrip=FTransform(FQuat(Tool),FVector(Center))*Body->GetComponentTransform();
}

void AAnzuWalker::CarryGear(float Dt)
{
    auto& Kit=Effects->Kit;
    const int32 Item=(!bMachine && !bScopeMode && !bRiding && !bSwitchPending && !Pair &&
        !Rest->Active() && ClimbAge<0 && Figure->IsVisible())?Rig->Carried:AnzuGear::Empty;
    if (Kit.Active!=Item)
    {
        if (Kit.Active) { Kit.Items[Kit.Active]->SetVisibility(false); }
        if (Item) { Kit.Items[Item]->SetVisibility(true); }
        Kit.Beam->SetVisibility(Item==AnzuGear::Torch);
        Kit.Distance=0.f;
        Kit.Chime=0.f;
        Kit.Active=Item;
        Kit.Motes.Reset();
        Kit.Trail->SetVisibility(false);
    }
    if (!Item) { return; }
    const auto& Grip=Rig->LeftGrip;
    Kit.Items[Item]->SetWorldTransform(Grip);
    if (Item==AnzuGear::Torch) { return; }
    const float Travel=(!bPhoto && GetCharacterMovement()->IsMovingOnGround())?GetVelocity().Size2D()*Dt:0.f;
    Kit.Distance+=Travel;
    if (Item==AnzuGear::Bell)
    {
        Kit.Chime-=Dt;
        if (Travel>0 && Kit.Distance>172.f && Kit.Chime<=0.f)
        {
            Media->Sound(TEXT("gearbell"));
            Kit.Distance=0.f;
            Kit.Chime=.94f;
        }
        return;
    }
    const bool Bubble=Item==AnzuGear::Wand;
    const float Spacing=Bubble?31.f:14.f;
    if (Kit.Distance>=Spacing && !bPhoto)
    {
        Kit.Distance=FMath::Fmod(Kit.Distance,Spacing);
        const FVector At=Grip.TransformPosition({0,0,Bubble?14.4:10.3});
        const FVector Wind=FVector(FMath::FRandRange(-12.f,12.f),FMath::FRandRange(-15.f,15.f),FMath::FRandRange(22.f,49.f));
        Kit.Motes.Add(AnzuGear::FMote{At,Wind,0.f,Bubble?FMath::FRandRange(2.2f,6.35f):FMath::FRandRange(.84f,1.82f),Bubble});
    }
    if (Kit.Motes.IsEmpty()) { return; }
    AnzuProps::FSurface Batch;
    const FVector Right=View->GetRightVector(),Up=View->GetUpVector();
    for (int32 K=Kit.Motes.Num()-1;K>=0;--K)
    {
        auto& Mote=Kit.Motes[K];
        const float Duration=Mote.bBubble?2.65f:1.16f;
        if (!bPhoto) { Mote.Age+=Dt; }
        const float T=Mote.Age/Duration;
        if (T>=1.f) { Kit.Motes.RemoveAtSwap(K); continue; }
        const FVector P=Mote.Location+Mote.Velocity*Mote.Age+Right*(3.8*FMath::Sin(7*T));
        const float Size=Mote.Radius*FMath::SmoothStep(0.f,.075f,T);
        const float Fade=1.f-FMath::SmoothStep(.62f,1.f,T);
        const int32 Start=Batch.P.Num();
        if (Mote.bBubble)
        {
            constexpr int32 Seg=24;
            Batch.P.Add(P);
            Batch.Colors.Add(FColor(124,225,255,uint8(18*Fade)));
            for (int32 I=0;I<Seg;++I)
            {
                const double A=UE_TWO_PI*I/Seg;
                const FVector R=(Right*FMath::Cos(A)+Up*FMath::Sin(A))*Size;
                const bool Shine=I>=7 && I<=9;
                FColor Edge=Shine?FColor::White:I<11?FColor(112,236,250):I<17?FColor(244,156,225):FColor(250,229,143);
                Edge.A=uint8((Shine?236:169)*Fade);
                Batch.P.Add(P+R*.84);
                Batch.P.Add(P+R);
                Batch.Colors.Add(FColor(208,242,250,uint8((Shine?192:32)*Fade)));
                Batch.Colors.Add(Edge);
                const int32 A0=Start+1+I*2,B0=Start+1+((I+1)%Seg)*2;
                Batch.Faces.Append({Start,A0,B0,A0,A0+1,B0+1,A0,B0+1,B0});
            }
        }
        else
        {
            Batch.P.Add(P);
            Batch.Colors.Add(FColor(255,253,146,uint8(253*Fade)));
            for (int32 I=0;I<8;++I)
            {
                const double A=I*UE_PI*.25+T*2.;
                Batch.P.Add(P+(Right*FMath::Cos(A)+Up*FMath::Sin(A))*Size*(I%2?.26:1.));
                Batch.Colors.Add(FColor(113,255,106,uint8(206*Fade)));
                Batch.Faces.Append({Start,Start+I+1,Start+1+(I+1)%8});
            }
        }
    }
    Kit.Trail->SetVisibility(!Batch.P.IsEmpty());
    if (!Batch.P.IsEmpty())
    {
        Kit.Trail->CreateMeshSection(0,Batch.P,Batch.Faces,{},{},Batch.Colors,{},false);
    }
}
