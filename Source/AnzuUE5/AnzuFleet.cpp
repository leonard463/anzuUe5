#include "AnzuDrive.h"
#include "AnzuDistrict.h"
#include "AnzuGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#if !UE_BUILD_SHIPPING
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Serialization/JsonSerializer.h"
#endif

namespace AnzuFleet
{
    using FValues=TArray<TSharedPtr<FJsonValue>>;
    static FVector Centimetres(const FValues& V)
    {
        return FVector(V[0]->AsNumber(),V[1]->AsNumber(),V[2]->AsNumber())*100.;
    }

    static void Pivot(USceneComponent* Node,FVector At,FQuat Rotation)
    {
        if (Node)
        {
            Node->SetRelativeLocationAndRotation(At-Rotation.RotateVector(At),Rotation);
        }
    }

    static FString Label(const FString& Key)
    {
        static const TMap<FString,FString> Names={
            {TEXT("Kei"),TEXT("轻型车")},{TEXT("Grand"),TEXT("家庭 MPV")},
            {TEXT("Hybrid"),TEXT("混动轿车")},{TEXT("Touring"),TEXT("旅行轿车")},
            {TEXT("GTB"),TEXT("Ferrari 296 GTB")},{TEXT("Supra"),TEXT("GR Supra RZ")},
            {TEXT("SF26"),TEXT("Ferrari SF-26")},{TEXT("RB22"),TEXT("Red Bull RB22")},
            {TEXT("Chair"),TEXT("氮气轮椅")},{TEXT("Bike"),TEXT("城市自行车")}};
        return Names.FindRef(Key);
    }
}

void FAnzuDrive::Create(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Plan)
{
    using namespace AnzuFleet;
    if (!Plan->HasField(TEXT("motors")))
    {
        UE_LOG(LogTemp,Warning,TEXT("Yamate vehicles require a City rebuild"));
        return;
    }
    const auto& Models=Plan->GetObjectField(TEXT("motors"));
    for (const auto& Value:Plan->GetArrayField(TEXT("lanes")))
    {
        const auto& Data=Value->AsArray();
        auto& Lane=Lanes.AddDefaulted_GetRef();
        Lane.HalfWidth=Data[0]->AsNumber()*100.;
        for (const auto& Entry:Data[1]->AsArray())
        {
            const auto& P=Entry->AsArray();
            Lane.Points.Add(FVector(P[0]->AsNumber(),P[1]->AsNumber(),0.)*100.);
        }
    }
    auto Layout=Plan;
#if !UE_BUILD_SHIPPING
    FString PreviewFile;
    if (FParse::Param(FCommandLine::Get(),TEXT("AnzuDriveReview")) && FParse::Value(FCommandLine::Get(),TEXT("DriveLayout="),PreviewFile))
    {
        FString Data;
        TSharedPtr<FJsonObject> Preview;
        if (!FFileHelper::LoadFileToString(Data,*PreviewFile) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data),Preview) ||
            !Preview.IsValid() || !Preview->HasTypedField<EJson::Array>(TEXT("traffic")))
        {
            UE_LOG(LogTemp,Error,TEXT("DRIVE invalid preview layout"));
            return;
        }
        Layout=Preview;
    }
#endif
    const auto& All=Layout->GetArrayField(TEXT("traffic"));
    Cars.Reserve(All.Num());
    TMap<FString,UStaticMesh*> Shapes;
    TMap<FString,UMaterialInterface*> Coats;
    for (const auto& Value:All)
    {
        const auto& Data=Value->AsObject();
        const auto& T=Data->GetArrayField(TEXT("pose"));
        auto& V=Cars.AddDefaulted_GetRef();
        V.Model=Data->GetStringField(TEXT("kind"));
        V.Name=Label(V.Model);
        if (Data->TryGetStringField(TEXT("wrap"),V.Wrap))
        {
            V.Name+=V.Wrap.StartsWith(TEXT("Anri"))?TEXT(" · 杏璃"):TEXT(" · 杏铃");
        }
        const auto& Spec=Models->GetObjectField(V.Model);
        const FString Class=Spec->GetStringField(TEXT("style"));
        V.Kind=Class==TEXT("family")?EAnzuVehicle::Family:Class==TEXT("sports")?EAnzuVehicle::Sports:
            Class==TEXT("formula")?EAnzuVehicle::Formula:Class==TEXT("bike")?EAnzuVehicle::Bicycle:EAnzuVehicle::Chair;
        V.Size=Centimetres(Spec->GetArrayField(TEXT("size")));
        V.Seat=Centimetres(Spec->GetArrayField(TEXT("seat")));
        if (V.IsCar())
        {
            V.Accelerator=Spec->HasField(TEXT("accelerator"))?Centimetres(Spec->GetArrayField(TEXT("accelerator"))):
                V.Seat+(V.HasDoor()?FVector(77.5,9.5,-13.4):FVector(84.1,6.5,5.9));
        }
        V.Helm=Centimetres(Spec->GetArrayField(TEXT("helm")));
        V.Hinge=Centimetres(Spec->GetArrayField(TEXT("hinge")));
        if (V.HasDoor())
        {
            V.Latch=Spec->HasField(TEXT("latch"))?Centimetres(Spec->GetArrayField(TEXT("latch"))):
                FVector(V.Seat.X-13.,V.Size.Y*.5,V.Hinge.Z+9.);
            V.Pull=Spec->HasField(TEXT("pull"))?Centimetres(Spec->GetArrayField(TEXT("pull"))):
                FVector(V.Seat.X+12.,V.Size.Y*.37,V.Hinge.Z-5.);
        }
        V.Radius=Spec->GetNumberField(TEXT("rim"))*100.;
        V.Tilt=Spec->GetNumberField(TEXT("tilt"));
        V.Pose=FTransform(FRotator(T[4]->AsNumber(),T[3]->AsNumber(),T[5]->AsNumber()),Centimetres(T));
        auto* Base=NewObject<USceneComponent>(Map);
        Base->SetMobility(EComponentMobility::Movable);
        Base->SetupAttachment(Map->GetRootComponent());
        Base->SetRelativeTransform(V.Pose);
        Base->RegisterComponent();
        V.Frame=Base;
        const FString Paint=Data->GetStringField(TEXT("paint"));
        UMaterialInterface* Print=nullptr;
        if (!V.Wrap.IsEmpty())
        {
            auto*& Film=Coats.FindOrAdd(V.Wrap);
            if (!Film)
            {
                const FString Title=TEXT("M_Vinyl_")+V.Wrap;
                Film=LoadObject<UMaterialInterface>(nullptr,*(TEXT("/Game/Anzu/Architecture/")+Title+TEXT(".")+Title));
                if (!Film) { UE_LOG(LogTemp,Error,TEXT("Missing vinyl material %s"),*Title); }
            }
            Print=Film;
        }
        auto Part=[&](const FString& Type,bool bCoat=false)
        {
            const FString Asset=TEXT("SM_Yamate_")+Type+TEXT("_")+V.Model;
            auto*& Mesh=Shapes.FindOrAdd(Asset);
            if (!Mesh)
            {
                Mesh=LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Anzu/Architecture/")+Asset+TEXT(".")+Asset));
            }
            if (!Mesh)
            {
                UE_LOG(LogTemp,Error,TEXT("Missing vehicle mesh %s"),*Asset);
                return static_cast<UStaticMeshComponent*>(nullptr);
            }
            auto* Node=NewObject<UStaticMeshComponent>(Map);
            Node->SetMobility(EComponentMobility::Movable);
            Node->SetupAttachment(Base);
            Node->SetStaticMesh(Mesh);
            Node->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Node->SetGenerateOverlapEvents(false);
            Node->SetCanEverAffectNavigation(false);
            Node->SetCastShadow(!Type.StartsWith(TEXT("Glass")));
            if (bCoat)
            {
                auto*& Finish=Coats.FindOrAdd(Paint);
                if (!Finish)
                {
                    FString Key=TEXT("MI_Bluff_")+Paint;
                    Finish=LoadObject<UMaterialInterface>(nullptr,*(TEXT("/Game/Anzu/Architecture/")+Key+TEXT(".")+Key));
                }
                if (Finish) { Node->SetMaterial(0,Finish); }
                if (V.Kind==EAnzuVehicle::Family) { Node->SetMaterial(1,Print?Print:Finish); }
            }
            if (Print && Type==TEXT("Disc")) { Node->SetMaterial(0,Print); }
            Node->RegisterComponent();
            V.Parts.Add(Node);
            return Node;
        };
        Part(TEXT("Auto"),V.Kind!=EAnzuVehicle::Formula);
        if (V.HasDoor())
        {
            Part(TEXT("Glass"));
            V.Door=Part(TEXT("Door"),true);
            V.Glass=Part(TEXT("Glass_Door"));
        }
        if (V.Kind!=EAnzuVehicle::Chair) { V.Steering=Part(TEXT("Helm")); }
        else
        {
            V.Jet=Part(TEXT("Exhaust"));
            if (V.Jet.IsValid())
            {
                V.Jet->SetCastShadow(false);
                V.Jet->SetVisibility(false);
                V.Jet->SetRelativeLocation({-51.,0.,27.8});
            }
        }
        if (V.Kind==EAnzuVehicle::Bicycle)
        {
            V.Crank=Part(TEXT("Crank"));
            if (Print) { V.Disc=Part(TEXT("Disc")); }
        }
        for (const auto& Entry:Spec->GetArrayField(TEXT("wheels")))
        {
            V.Wheels.Add(Part(FString::Printf(TEXT("Roll%d"),V.Axles.Num())));
            V.Axles.Add(Centimetres(Entry->AsArray()));
        }
        auto* Block=NewObject<UBoxComponent>(Map);
        Block->SetMobility(EComponentMobility::Movable);
        Block->SetupAttachment(Base);
        double Upper=V.Size.Z*(V.HasDoor()?.88:.79);
        Block->InitBoxExtent({V.Size.X*.485,V.Size.Y*(V.IsCar()?.48:.42),(Upper-V.Clearance())*.5});
        Block->SetRelativeLocation({0.,0.,(Upper+V.Clearance())*.5});
        Block->SetCollisionProfileName(TEXT("BlockAll"));
        Block->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
        Block->SetGenerateOverlapEvents(false);
        Block->SetCanEverAffectNavigation(false);
        Block->RegisterComponent();
        V.Shell=Block;
    }
    Budget(Map->SceneQuality);
    UE_LOG(LogTemp,Display,TEXT("Driving assembled %d vehicles, %d roads, %d parts"),Cars.Num(),Lanes.Num(),Shapes.Num());
}

void FAnzuDrive::Budget(int32 Quality)
{
    for (const auto& V:Cars)
    {
        const float Range=V.IsCar()?
            (Quality<1?8700.f:Quality<3?15000.f:28000.f):(Quality<2?4600.f:9700.f);
        for (auto& Item:V.Parts)
        {
            if (auto* Node=Item.Get()) { Node->SetCullDistance(Range); }
        }
    }
}

FTransform FAnzuVehicle::Controls(double Lock) const
{
    const bool bBike=Kind==EAnzuVehicle::Bicycle;
    const FVector Pivot=bBike?FVector(36.4,0.,70.8):Helm;
    const FQuat Turn=bBike?FQuat(FVector::UpVector,Lock):
        FQuat(FVector(1.,0.,-Tilt).GetSafeNormal(),-Lock*(HasDoor()?1.79:1.99));
    return FTransform(Turn,Pivot-Turn.RotateVector(Pivot));
}

FVector FAnzuVehicle::Handle(double Side,double Lock) const
{
    if (Kind==EAnzuVehicle::Chair) { return Side>0.?FVector(18.1,22.7,79.1):FVector(12.,-22.1,67.); }
    const FVector Location=Kind==EAnzuVehicle::Bicycle?FVector(19.35,23.8*Side,102.85):
        Kind==EAnzuVehicle::Formula?Helm+FVector(-.6,13.6*Side,0.):Helm+FVector(0.,Radius*Side,0.);
    return Controls(Lock).TransformPosition(Location);
}

void FAnzuVehicle::Place(double Lock,double Opening,double Roll)
{
    using namespace AnzuFleet;
    if (!Frame.IsValid()) { return; }
    FTransform Root=Pose;
    Root.SetRotation(Pose.GetRotation()*FQuat(FVector::ForwardVector,-Roll));
    Frame->SetWorldTransform(Root);
    const FQuat HingeAngle(FVector::UpVector,-Opening);
    Pivot(Door.Get(),Hinge,HingeAngle);
    Pivot(Glass.Get(),Hinge,HingeAngle);
    const bool bBike=Kind==EAnzuVehicle::Bicycle;
    const FVector Stem(.364*100.,0.,70.8);
    const FQuat Fork(FVector::UpVector,Lock);
    if (auto* Bar=Steering.Get()) { Bar->SetRelativeTransform(Controls(Lock)); }
    Pivot(Crank.Get(),Hinge,FQuat(FVector::RightVector,Pedal));
    for (int32 J=0;J<Wheels.Num();++J)
    {
        const auto& Axle=Axles[J];
        const bool bFront=(J%2)!=0;
        FQuat Rotation(FVector::RightVector,Distance/Axle.Z);
        if (bFront) { Rotation=Fork*Rotation; }
        if (auto* Wheel=Wheels[J].Get())
        {
            const FVector Hub=bBike && bFront?Stem+Fork.RotateVector(Axle-Stem):Axle;
            const FVector Rest=Hub+FVector(0.,0.,J<4?Suspension[J]:0.);
            Wheel->SetRelativeLocationAndRotation(Rest-Rotation.RotateVector(Axle),Rotation);
            if (J==0 && Disc.IsValid()) { Disc->SetRelativeTransform(Wheel->GetRelativeTransform()); }
        }
    }
}

int32 FAnzuDrive::Find(const AAnzuWalker& Walker) const
{
    const FVector Foot=Walker.Feet();
    double Best=DBL_MAX;
    int32 Choice=INDEX_NONE;
    for (int32 J=0;J<Cars.Num();++J)
    {
        const auto& V=Cars[J];
        if (!V.Shell.IsValid() || FVector::DistSquared(V.Pose.GetLocation(),Foot)>FMath::Square(435.)) { continue; }
        const FVector L=V.Pose.InverseTransformPosition(Foot);
        const double Ex=V.Size.X*.5,Ey=V.Size.Y*.5;
        if (FMath::Abs(L.Z)>57. || FMath::Abs(L.X)>Ex+81. || FMath::Abs(L.Y)>Ey+122.) { continue; }
        const double Gap=FMath::Max(0.,FMath::Abs(L.Y)-Ey)+FMath::Max(0.,FMath::Abs(L.X)-Ex);
        const double Cost=Gap+.27*FMath::Abs(L.X-V.Seat.X)+(V.HasDoor() && L.Y<0.?32.:0.);
        if (Cost>=Best) { continue; }
        FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuCarUse),false,&Walker);
        Q.AddIgnoredComponent(V.Shell.Get());
        const FVector Aim=V.Pose.TransformPosition({FMath::Clamp(L.X,-Ex*.86,Ex*.86),FMath::Clamp(L.Y,-Ey,Ey),66.});
        if (!Walker.GetWorld()->LineTraceTestByChannel(Foot+FVector(0,0,66.),Aim,ECC_Pawn,Q))
        {
            Choice=J;
            Best=Cost;
        }
    }
    return Choice;
}
