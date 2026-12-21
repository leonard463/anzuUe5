#include "AnzuEffects.h"
#include "AnzuLamps.h"
#include "AnzuGameMode.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "AnzuHands.h"
#include "AnzuCrane.h"
#include "AnzuDistrict.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "ProceduralMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

#include "AnzuEffects.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace AnzuPetal
{
    const FVector Pool(440,-1680,-86.6);
    struct FCluster
    {
        TArray<FVector> Points;
        TArray<int32> Faces;
        TArray<FColor> Colors;
        void Leaf(FVector P,FVector U,FVector V,FLinearColor Tint,float Fold=.22f)
        {
            int32 Start=Points.Num();
            Points.Add(P);
            const FVector N=(U^V).GetSafeNormal()*U.Size()*Fold;
            for (int32 I=0;I<8;++I)
            {
                double A=I*PI*.25;
                Points.Add(P+U*FMath::Cos(A)*(I==0?.8:1.)+V*FMath::Sin(A)+N*FMath::Square(FMath::Sin(A)));
                Faces.Append({Start,Start+1+I,Start+1+(I+1)%8});
            }
            for (int32 I=0;I<9;++I) Colors.Add(Tint.ToFColor(false));
        }
        void Submit(UProceduralMeshComponent* Component)
        {
            Component->SetVisibility(!Points.IsEmpty());
            if (!Points.IsEmpty())
                Component->CreateMeshSection(0,Points,Faces,TArray<FVector>(),TArray<FVector2D>(),Colors,TArray<FProcMeshTangent>(),false);
        }
    };
}

void AAnzuWalker::PrepareEffects()
{
    Effects=MakeShared<FAnzuEffects>();
    auto& FX=*Effects;
    auto Object=[&](int32 Model,int32 Material)
    {
        auto* Part=NewObject<UStaticMeshComponent>(Map);
        Part->SetupAttachment(Map->GetRootComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetStaticMesh(Model>=0?Map->ShapeAt(Model):LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
        Part->SetMaterial(0,Map->MaterialAt(Material));
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    };
    FX.Beret=Object(498,281);
    PrepareGear();
    FX.Coin=Object(-1,256);
    FX.Coin->SetWorldScale3D(FVector(.057,.057,.0072));
    for (int32 I=0;I<5;++I)
    {
        FX.Birds.Add(Object(462,240));
        FX.Birds.Add(Object(463,241));
    }
    auto Plane=[&](const TCHAR* Path)
    {
        auto* Shape=NewObject<UProceduralMeshComponent>(Map);
        Shape->SetupAttachment(Map->GetRootComponent());
        Shape->SetCastShadow(false);
        Shape->SetVisibleInRayTracing(false);
        Shape->SetCanEverAffectNavigation(false);
        Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shape->SetVisibility(false);
        Shape->SetTranslucentSortPriority(6);
        Shape->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Path));
        Shape->RegisterComponent();
        return Shape;
    };
    FX.Paper=Plane(TEXT("/Game/Anzu/Materials/M_Souvenir.M_Souvenir"));
    FX.Emulsion=FX.Paper->CreateDynamicMaterialInstance(0);
    FX.Paper->SetWorldLocation({440,-1680,425.4});
    FX.Petals=Plane(TEXT("/Game/Anzu/Materials/M_Petals.M_Petals"));
    if (Rig)
    {
        Rig->Throw(0,0);
        Rig->Coin(-1);
    }
}

void AAnzuWalker::Aim(bool bToggle,bool bClick,float Dt)
{
    auto& FX=*Effects;
    if (FX.Change<0 && FX.Swing<0)
    {
        if (bToggle && FX.bReady)
        {
            FX.bReady=false;
            FX.Beret->SetVisibility(false);
            FX.Kit.Book->SetVisibility(false);
        }
        else if (bToggle)
        {
            FX.bRelease=false;
            FX.bBook=bAnri;
            FX.bReady=true;
            ClearPose();
            Media->Say(TEXT("aim"));
        }
        else if (FX.bReady && bClick)
        {
            FX.bReady=false;
            FX.Swing=0;
            FX.bRelease=false;
            FX.Goal=0;
            const FVector Eye=View->GetComponentLocation();
            const FVector Ray=View->GetForwardVector();
            double Best=bSeaside?3600.:2200.;
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ThrowHat),false,this);
            if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Ray*Best,ECC_Visibility,Query)) Best=Hit.Distance;
            FX.Target=Eye+Ray*FMath::Min(1400.,Best);
            auto Spot=[&](FVector P,double R,int32 Kind)
            {
                const double Along=Ray.Dot(P-Eye);
                if (Along>0 && Along-R<=Best && FVector::DistSquared(Eye+Ray*Along,P)<R*R)
                {
                    Best=Along; FX.Target=P; FX.Goal=Kind;
                }
            };
            if (bSeaside) Spot({16000,0,2208},280,3);
            else
            {
                Spot(AnzuPetal::Pool+FVector(0,0,166),210,1);
                for (const auto& P:Map->AvenueLights) Spot(P,72.,2);
                for (const auto& P:Map->RoadLights) Spot(P,62.,2);
                for (const auto& P:Map->StreetLights) Spot(P,58.,2);
                for (const auto& Lamp:AnzuLamps::House) Spot(Lamp.Center,Lamp.Radius+14.,4);
                for (const auto& Lamp:AnzuLamps::Deck) Spot(Lamp,53.,2);
                for (int32 Bay=0;Bay<7;++Bay)
                    for (int32 Side:{-1,1}) Spot(AnzuLamps::Sconce(Bay,Side),49.,2);
            }
            if (!FX.Goal && Best>1400 && Ray.Z<.2 && GetWorld()->LineTraceSingleByChannel(Hit,FX.Target+FVector(0,0,10),FX.Target-FVector(0,0,590),ECC_Visibility,Query))
                FX.Target=Hit.ImpactPoint+FVector(0,0,7);
            FX.Travel=FMath::Clamp(.38+FVector::Distance(Feet(),FX.Target)*.00041,.48,1.32);
        }
    }
    FX.Hold=FMath::FInterpConstantTo(FX.Hold,FX.bReady || (FX.Swing>=0 && FX.Swing<.4f)?1.f:0.f,Dt,FX.bRelease?4.f:9.f);
    Rig->Throw(FX.Hold,!FX.bRelease?FMath::Min(FX.Swing,.4f):FX.Swing);
    Rig->Coin(FX.Change);
}

void AAnzuWalker::ShowCard(bool bFortune)
{
    auto& FX=*Effects;
    FX.bFortune=bFortune;
    FX.Card=0;
    FX.Last=-1;
    FX.Image=FMath::RandRange(0,bFortune?6:3);
    FX.Change=-1;
    FX.Coin->SetVisibility(false);
    FX.Paper->SetVisibility(true);
}

void AAnzuWalker::AnimateEffects(float Dt)
{
    using namespace AnzuPetal;
    auto& FX=*Effects;
    FCluster Burst;
    CarryGear(Dt);
    if (FX.bReady || FX.Swing>=0)
    {
        USceneComponent* Prop=FX.bBook?static_cast<USceneComponent*>(FX.Kit.Book):static_cast<USceneComponent*>(FX.Beret);
        Prop->SetVisibility(true);
        if (!FX.bRelease)
        {
            FX.Palm=Rig->Grip();
            if (FX.bBook)
            {
                const float T=FMath::Max(0.f,FX.Swing);
                FX.Palm+=FVector(0,0,1.48);
                Prop->SetWorldLocationAndRotation(FX.Palm,FRotator(-8.+21.*FMath::Sin(8*T),Heading,-6.+19.*FMath::Sin(7*T)));
            }
            else { Prop->SetWorldLocationAndRotation(FX.Palm,FRotator(8*FMath::Sin(FX.Swing*8),Heading,11-34*FMath::Sin(FX.Swing*6))); }
            if (FX.Swing>=.4f) { FX.bRelease=true; Media->Say(TEXT("fire")); }
        }
        if (FX.bRelease)
        {
            const float Elapsed=FX.Swing-.4f;
            const float U=FMath::Clamp(Elapsed/FX.Travel,0.f,1.f);
            const float Arc=FX.Goal==4?FMath::Min(24.f,float(FVector::Dist2D(FX.Palm,FX.Target))*.105f):FMath::Clamp(FX.Travel*158.f,73.f,210.f);
            const FRotator Spin=FX.bBook?FRotator(-9.+405.*Elapsed,Heading+460.*Elapsed,14.*FMath::Sin(8*Elapsed)):
                FRotator(8*FMath::Sin(9*Elapsed),685*Elapsed,-14*FMath::Cos(6*Elapsed));
            Prop->SetWorldLocationAndRotation(FMath::Lerp(FX.Palm,FX.Target,U)+FVector(0,0,4*Arc*U*(1-U)),Spin);
            if (U>=1)
            {
                Prop->SetVisibility(false);
                FX.Swing=-1;
                FX.Stars=0;
                if (FX.Goal==1) ShowCard(false);
                if (FX.Goal==3 || ((FX.Goal==2 || FX.Goal==4) && !bNight)) { SetHour(bNight?14.6:22.); }
                FX.Goal=0;
                Rig->Throw(0,0);
            }
        }
        if (FX.Swing>=0) FX.Swing+=Dt;
    }
    if (FX.Change>=0)
    {
        if (!FX.bCoinFree)
        {
            FX.Coin->SetVisibility(true);
            FX.Toss=Rig->Grip();
            FX.Coin->SetWorldLocationAndRotation(FX.Toss,Rig->JointWorld(237).Rotator()+FRotator(0,0,46));
            FX.Splash=Pool+FVector(0,0,28.3)+(Feet()-Pool).GetSafeNormal2D()*187;
            if (FX.Change>=.46f) FX.bCoinFree=true;
        }
        if (FX.bCoinFree)
        {
            const float T=FX.Change-.46f;
            FX.Coin->SetWorldLocationAndRotation(FMath::Lerp(FX.Toss,FX.Splash,T/.84f)+FVector(0,0,490.5*T*(.84-T)),FRotator(1230*T,55,520*T));
            if (T>=.84f)
            {
                Rig->Coin(-1);
                FX.Target=FX.Splash;
                FX.Stars=0;
                ShowCard(true);
            }
        }
        if (FX.Change>=0) FX.Change+=Dt;
    }
    if (FX.Card>=0)
    {
        const int32 Index=FX.bFortune && FX.Card<2.f?int32(FX.Card*9)%7:FX.Image;
        if (Index!=FX.Last)
        {
            auto* Texture=Media->Image(FString(FX.bFortune?TEXT("wish"):TEXT("cg"))+FString::FromInt(Index));
            if (Texture)
            {
                FX.Emulsion->SetTextureParameterValue(TEXT("Picture"),Texture);
                const double X=108.*Texture->GetSizeX()/Texture->GetSizeY();
                FX.Paper->CreateMeshSection(0,{{0,-X,108},{0,X,108},{0,X,-108},{0,-X,-108}},{0,1,2,0,2,3},TArray<FVector>(),{{0,0},{1,0},{1,1},{0,1}},TArray<FColor>(),TArray<FProcMeshTangent>(),false);
            }
            FX.Last=Index;
        }
        const float Left=(FX.bFortune?4.f:8.f)-FX.Card;
        FX.Paper->SetWorldRotation((FX.Paper->GetComponentLocation()-View->GetComponentLocation()).Rotation());
        FX.Emulsion->SetScalarParameterValue(TEXT("Opacity"),FMath::SmoothStep(0.f,.28f,FMath::Min(Left,FX.Card)));
        FX.Card+=Dt;
        if (Left<=0) { FX.Paper->SetVisibility(false); FX.Card=-1; }
    }
    if (FX.Gulls>=0)
    {
        const FVector Right=FVector::UpVector^FX.Across;
        FX.Gulls+=Dt;
        for (int32 I=0;I<5;++I)
        {
            double T=FX.Gulls-I*.45;
            FVector Position=FX.Origin+Right*(T*347-1170)+FX.Across*(I%2?60*I:-140*I)+FVector(0,0,54*FMath::Sin(T+I)+67*I);
            FRotator Glide=Right.Rotation();
            Glide.Roll=14*FMath::Sin(T*2.35+I);
            Glide.Pitch=7*FMath::Cos(T+I);
            for (int32 J=0;J<2;++J)
            {
                auto* Bird=FX.Birds[I*2+J];
                Bird->SetVisibility(FX.Gulls<10.f);
                Bird->SetWorldLocationAndRotation(Position,Glide);
            }
        }
        if (FX.Gulls>=10) FX.Gulls=-1;
    }
    if (FX.Plume>=0)
    {
        FX.Plume+=Dt;
        FRandomStream Stream(39183);
        for (int32 I=0;I<236;++I)
        {
            double A=Stream.FRand()*6.283,B=Stream.FRand()*6.283,R=Stream.FRand()*535;
            double Age=FX.Plume-Stream.FRand()*2.35;
            double H=Stream.FRand()*304+172;
            FVector P=FX.Blossom+FVector(R*FMath::Cos(A)+Age*59+26*FMath::Sin(B+Age*2),R*FMath::Sin(A)+Age*21+18*FMath::Cos(Age*3+A),H-Age*(58+6*B));
            if (Age<0 || P.Z<=FX.Blossom.Z) continue;
            FRotator Q(Age*161+A*40,B*62+Age*90,Age*171);
            Burst.Leaf(P,Q.Vector()*1.34,Q.RotateVector({0,.83,0}),FLinearColor(1,.52f+.04f*B,.71f+.03f*B,FMath::Min(1.,(P.Z-FX.Blossom.Z)/47.)));
        }
        if (FX.Plume>=11.f) FX.Plume=-1;
    }
    if (FX.Stars>=0)
    {
        float T=FX.Stars;
        for (int32 I=0;I<23;++I)
        {
            const double Angle=I*2.4;
            const FVector P=FX.Target+FVector(FMath::Cos(Angle)*T*126,FMath::Sin(Angle)*T*126,T*(205+I*5)-488*T*T);
            Burst.Leaf(P,View->GetRightVector()*1.67,View->GetUpVector()*2.1,FLinearColor(1,.82f,.41f,1-T/.55f));
        }
        FX.Stars+=Dt;
        if (FX.Stars>=.55f) FX.Stars=-1;
    }
    if (Changing>=0)
    {
        const float F=Changing/1.45f,Weight=FMath::Sin(PI*F);
        if (Changing>=.37f) bUniform=bWardrobe;
        for (int32 I=0;I<54;++I)
        {
            double A=I*2.4+F*7.6;
            double R=35+11*FMath::Sin(I*39.)+13*Weight;
            const FVector P=Feet()+FVector(R*FMath::Sin(A),R*FMath::Cos(A),FMath::Fmod(I*57.+F*247.,173.)+3);
            for (int32 J=0;J<4;++J)
            {
                double B=J*PI/2+I+Changing;
                FVector U=View->GetRightVector()*FMath::Cos(B)+View->GetUpVector()*FMath::Sin(B);
                FVector V=View->GetForwardVector()^U;
                Burst.Leaf(P+U*(2.2*Weight),U*(2.55*Weight),V*(1.9*Weight),I%3?FLinearColor(1,.853f,.4f,Weight):FLinearColor(.46f,1,.62f,Weight));
            }
        }
        for (int32 K=0;K<3;K++)
        {
            for (int32 I=0;I<60;++I)
            {
                double Angle=F*11.3+K*2.094-I*.071;
                FVector P=Feet()+FVector(47*FMath::Cos(Angle),47*FMath::Sin(Angle),F*159+27-I*.45);
                Burst.Leaf(P,FVector(-2.37*FMath::Sin(Angle),2.37*FMath::Cos(Angle),.25),FVector(0,0,1.28*Weight),FLinearColor(1.f,.924f,.684f,Weight*(1-I/60.f)));
            }
        }
        Changing+=Dt;
        if (Changing>=1.45f) Changing=-1;
    }
    Burst.Submit(FX.Petals);
}
