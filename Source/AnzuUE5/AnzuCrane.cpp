#include "AnzuCrane.h"
#include "AnzuDistrict.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

AAnzuCrane::AAnzuCrane()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Chamber")));
}

void AAnzuCrane::Setup(AAnzuDistrict* Map)
{
    District=Map;
    SetActorTransform(Map->MachineRoot()->GetComponentTransform());
    auto* Rubber=NewObject<UPhysicalMaterial>(this);
    Rubber->Friction=1.25f;
    Rubber->Restitution=.02f;
    auto Configure=[](UPrimitiveComponent* Body)
    {
        Body->SetCollisionObjectType(ECC_GameTraceChannel1);
        Body->SetCollisionResponseToAllChannels(ECR_Ignore);
        Body->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
        Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    };
    auto Wall=[&](double X,double Y,double Z,double W,double H,double D)
    {
        auto* Box=NewObject<UBoxComponent>(this);
        Box->SetupAttachment(GetRootComponent());
        Box->SetRelativeLocation(FVector(Z,X,Y));
        Box->InitBoxExtent(FVector(D,W,H)*.5);
        Configure(Box);
        Box->RegisterComponent();
    };
    Wall(17.1,75.1,0,91.8,5.4,96);
    Wall(-45.9,75.1,16.2,34.2,5.4,63.4);
    Wall(-28.9,59.8,-31.7,1.7,58.6,32.7);
    Wall(-45.8,59.8,-15.5,34.4,58.6,1.7);
    Wall(-45.5,26.8,-31.2,35,5.1,36);
    for (int32 Sign:{-1,1})
    {
        Wall(Sign*64.3,100,0,2.7,150,102);
        Wall(0,100,Sign*49.,132,150,2.9);
    }
    for (const TCHAR* Label:{TEXT("Jaw"),TEXT("Jaw B"),TEXT("Jaw C")})
    {
        auto* Pivot=Map->CranePart(Label);
        Jaws.Add(Pivot);
        auto Link=[&](FVector A,FVector B,float Radius)
        {
            auto* Pad=NewObject<UCapsuleComponent>(this);
            Pad->SetupAttachment(Pivot);
            Pad->SetRelativeLocation((A+B)*.5);
            Pad->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::UpVector,(B-A).GetSafeNormal()));
            Pad->InitCapsuleSize(Radius,Radius+(B-A).Size()*.5);
            Configure(Pad);
            Pad->SetPhysMaterialOverride(Rubber);
            Pad->RegisterComponent();
        };
        Link(FVector::ZeroVector,FVector(5.1,0,-10.9),1.2f);
        Link(FVector(5.1,0,-10.9),FVector(1.1,0,-17.6),.95f);
        Link(FVector(-.6,-.8,-18.4),FVector(-.6,.8,-18.4),1.1f);
    }
    for (int32 I=0;I<52;++I)
    {
        const int32 Kind=(I+I/6)%2;
        auto* Toy=NewObject<UCapsuleComponent>(this);
        Toys.Add(Toy);
        Toy->InitCapsuleSize(5.56f,11.4f);
        Configure(Toy);
        Toy->SetLinearDamping(.71f);
        Toy->SetAngularDamping(3.6f);
        Toy->RegisterComponent();
        Place(I);
        Toy->SetSimulatePhysics(true);
        Toy->SetMassOverrideInKg(NAME_None,.129f,true);
        Toy->SetCenterOfMass(FVector(1.9,0,.8));
        Toy->SetUseCCD(true);
        auto* Mesh=NewObject<UStaticMeshComponent>(this);
        Mesh->SetupAttachment(Toy);
        Mesh->SetStaticMesh(Map->ShapeAt(Map->ToyMesh[Kind]));
        Mesh->SetMaterial(0,Map->MaterialAt(Map->ToyFinish[Kind]));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->RegisterComponent();
    }
    MoveParts();
}

void AAnzuCrane::Place(int32 I)
{
    const int32 Level=I<22?0:(I<40?1:2);
    const int32 J=I-(Level==0?-2:(Level==1?20:40));
    const int32 Columns=6-Level;
    double Side=(J%Columns-(Columns-1)*.5)*20.2;
    double Forward=Level==2?-15.5+(J/Columns)*20.8:-33.2+(J/Columns)*21.4;
    if (Level==2 && J==0) { Forward=2.; Side=-44.; }
    FRandomStream Random(3047+I+Awards[0]+Awards[1]);
    const FVector Offset(Forward+Random.FRandRange(-1,1),Side+Random.FRandRange(-1,1),89.7+21.6*Level);
    FRotator Rot(-Random.FRandRange(40,90),Random.FRandRange(-30,30),Random.FRandRange(-28,28));
    Toys[I]->SetWorldLocationAndRotation(GetActorTransform().TransformPosition(Offset),Rot,false,nullptr,ETeleportType::TeleportPhysics);
}

void AAnzuCrane::Drive(FVector2D Axis,bool bPress)
{
    Direction=Axis.GetSafeNormal();
    if (Stage==EStage::Aim && bPress)
    {
        bHasPlayed=true;
        StrikeTime=Age=0;
        Stage=EStage::Press;
    }
}

void AAnzuCrane::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!District) { return; }
    Age+=Dt;
    StrikeTime+=Dt;
    auto Next=[&](EStage NewStage) { Age=0; Stage=NewStage; };
    auto Slide=[&](FVector2D Goal,double Rate,EStage End)
    {
        const FVector2D Delta=Goal-Target;
        if (Delta.Size()<=Dt*Rate) { Target=Goal; Next(End); }
        else { Target+=Delta.GetSafeNormal()*Rate*Dt; }
    };
    switch (Stage)
    {
        case EStage::Aim:
            Target+=Direction*(Dt*36.2);
            Target.X=FMath::Clamp(Target.X,-46.1,46.1);
            Target.Y=FMath::Clamp(Target.Y,-30.4,30.4);
            break;
        case EStage::Press:
            if (Age>.19f) { Next(EStage::Lower); }
            break;
        case EStage::Lower:
        {
            float Floor=Target.X< -12 && Target.Y<0?108.6f:98.3f;
            for (const auto& Toy:Toys)
            {
                const FVector P=GetActorTransform().InverseTransformPosition(Toy->GetComponentLocation());
                if (FVector2D(P.Y-Target.X,P.X-Target.Y).Size()<8.7)
                {
                    Floor=FMath::Max(Floor,float(P.Z+9.6));
                }
            }
            Height=FMath::Max(Floor,Height-Dt*40.7f);
            if (Height<=Floor+.02f) { Next(EStage::Close); }
            break;
        }
        case EStage::Close:
            if (Age>.64f) { Next(EStage::Lift); }
            break;
        case EStage::Lift:
            Height=FMath::Min(152.4f,Height+36.9f*Dt);
            if (Height>=152.4f) { Next(EStage::Carry); }
            break;
        case EStage::Carry: Slide(FVector2D(-45.5,-30.8),46.1,EStage::Release); break;
        case EStage::Release:
            if (Age>.94f) { Next(EStage::Return); }
            break;
        case EStage::Return: Slide(FVector2D(4.1,1.7),49.6,EStage::Aim); break;
    }
    const bool bClose=Stage==EStage::Close || Stage==EStage::Lift || Stage==EStage::Carry;
    Opening=FMath::FInterpConstantTo(Opening,bClose?12.f:-23.f,Dt,bClose?87.f:110.f);
    MoveParts();
    for (int32 I=0;I<Toys.Num();++I)
    {
        auto* Toy=Toys[I].Get();
        const FVector P=GetActorTransform().InverseTransformPosition(Toy->GetComponentLocation());
        if (P.Z<60.)
        {
            if (bHasPlayed && P.Y< -29 && P.X< -15) { ++Awards[(I+I/6)%2]; }
            Place(I);
            Toy->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Toy->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        }
    }
}

void AAnzuCrane::MoveParts()
{
    const FVector Hub(Target.Y,Target.X,Height);
    District->CranePart(TEXT("Bridge"))->SetRelativeLocation(FVector(Target.Y,0,171.8));
    District->CranePart(TEXT("Carriage"))->SetRelativeLocation(FVector(Target.Y,Target.X,171.8));
    auto* Cable=District->CranePart(TEXT("Hoist"));
    Cable->SetRelativeLocation(Hub+FVector(0,0,7.8));
    Cable->SetRelativeScale3D(FVector(1,1,(158.2-Height)*.01));
    District->CranePart(TEXT("Claw"))->SetRelativeLocation(Hub);
    for (int32 I=0;I<3;++I)
    {
        const FRotator Heading(0,120*I,0);
        Jaws[I]->SetRelativeLocationAndRotation(Hub+Heading.Vector()*5.6,Heading.Quaternion()*FRotator(-Opening,0,0).Quaternion());
    }
    const FVector2D Lever=Stage==EStage::Aim?Direction:FVector2D::ZeroVector;
    District->CranePart(TEXT("Stick"))->SetRelativeRotation(FRotator(-18*Lever.Y,0,18*Lever.X));
    const double Push=FMath::Clamp(1.-FMath::Abs(StrikeTime-.218)/.06,0.,1.);
    District->CranePart(TEXT("Drop"))->SetRelativeLocation(FVector(-61.1,32,80.2-1.4*Push));
}
FString AAnzuCrane::Status() const
{
    static const TCHAR* Steps[]={TEXT("瞄准"),TEXT("启动"),TEXT("下降"),TEXT("合爪"),TEXT("提升"),TEXT("移向取物口"),TEXT("松爪"),TEXT("归位")};
    return Steps[int32(Stage)];
}
