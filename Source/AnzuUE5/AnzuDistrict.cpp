#include "AnzuDistrict.h"
#include "AnzuGraphics.h"
#include "ProceduralMeshComponent.h"
#include "AnzuData.h"
#include "AnzuGarden.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"

AAnzuDistrict::AAnzuDistrict()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("District")));
}

UMaterialInterface* AAnzuDistrict::MaterialAt(int32 Id)
{
    auto& Entry=Finishes.FindOrAdd(Id);
    if (!Entry)
    {
        Entry=(Id==62 || Id==229)
            ? LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_CloverVortex.M_CloverVortex"))
            : LoadObject<UMaterialInterface>(nullptr,*AnzuData::MaterialPath(Id));
    }
    return Entry;
}

static bool HasNewJoinery(int32 Id)
{
    return Id==83 || Id==87 || (Id>=104 && Id<=109) || Id==111 || Id==115 ||
           (Id>=119 && Id<=121) || (Id>=123 && Id<=129) || Id==234 || Id==235;
}

FString AAnzuDistrict::ShapePath(int32 Id)
{
    const bool bNew=HasNewJoinery(Id);
    const FString Name=bNew?FString::Printf(TEXT("SM_Detail_%04d"),Id):AnzuData::MeshName(Id);
    const FString Folder=bNew?TEXT("/Game/Anzu/Architecture/"):TEXT("/Game/Anzu/Geometry/");
    return Folder+Name+TEXT(".")+Name;
}

UStaticMesh* AAnzuDistrict::ShapeAt(int32 Id)
{
    auto& Entry=Shapes.FindOrAdd(Id);
    if (!Entry)
    {
        Entry=LoadObject<UStaticMesh>(nullptr,*ShapePath(Id));
    }
    return Entry;
}

void AAnzuDistrict::Assemble(bool bCape,USceneComponent* Mount,const TSharedPtr<FJsonObject>& Scene)
{
    using namespace AnzuData;
    TSet<int32> Retired;
    if (!bCape)
    {
        if (!StreetPlan) StreetPlan=Read(TEXT("Yamate.json"));
        for (const auto& Id:StreetPlan->GetArrayField(TEXT("retire"))) { Retired.Add(int32(Id->AsNumber())); }
    }
    const auto& Nodes=Scene->GetArrayField(TEXT("nodes"));
    struct FBranch
    {
        USceneComponent* Anchor=nullptr;
        FTransform Relative=FTransform::Identity;
        int32 Door=INDEX_NONE;
    };
    TArray<FBranch> Tree;
    Tree.SetNum(Nodes.Num());
    TMap<FString,UInstancedStaticMeshComponent*> Pools;
    TMap<int32,UMaterialInstanceDynamic*> LampGlass;
    auto Attach=[](USceneComponent* C,USceneComponent* Parent,const FTransform& T)
    {
        C->SetupAttachment(Parent);
        C->SetRelativeTransform(T);
        C->RegisterComponent();
    };
    int32 Hoof=0;
    for (int32 I=0;I<Nodes.Num();++I)
    {
        auto N=Nodes[I]->AsObject();
        const FString Zone=N->GetStringField(TEXT("group"));
        const FString Label=N->GetStringField(TEXT("label"));
        int32 Id=N->GetIntegerField(TEXT("mesh"));
        const int32 Parent=N->GetIntegerField(TEXT("parent"));
        if (Retired.Contains(I)) { continue; }
        if (N->GetIntegerField(TEXT("lod"))>0) { continue; }
        if (Zone==TEXT("Beret_Doll") || Zone==TEXT("Ribbon_Doll"))
        {
            if (Id>=0)
            {
                const int32 Kind=Zone==TEXT("Beret_Doll")?0:1;
                ToyMesh[Kind]=Id;
                ToyFinish[Kind]=N->GetIntegerField(TEXT("mat"));
            }
            continue;
        }
        const bool bPig=Zone==TEXT("Pig");
        const bool bCrane=Zone==TEXT("Crane");
        const bool bTower=Zone==TEXT("TowerDoor");
        const bool bProp=Zone==TEXT("Toy") || (!bCape && Zone==TEXT("Book"));
        const bool bFolded=Label.StartsWith(TEXT("BGFolded"));
        const bool bFixture=bFolded || Label==TEXT("BGLid") || Label.StartsWith(TEXT("Seat "));
        if (!(bPig || bProp || (bCape?(Zone==TEXT("Cape")||bTower):(Zone==TEXT("Park")||bCrane)))) { continue; }
        if (Parent>=0 && (!Tree[Parent].Anchor || (!bFolded && !N->GetBoolField(TEXT("enabled"))))) { continue; }
        auto& Branch=Tree[I];
        if (Parent>=0) { Branch=Tree[Parent]; }
        else { Branch.Anchor=bPig?Mount:GetRootComponent(); }
        FTransform Placement=AnzuGarden::Place(Label,AnzuData::Transform(N));
        if (Label==TEXT("BGPan") || Label==TEXT("BGLid"))
        {
            Placement.AddToTranslation(FVector(-340.,0.,0.));
        }
        else if (Label==TEXT("Wash"))
        {
            Placement.AddToTranslation(FVector(-331.,0.,0.));
        }
        else if (Label==TEXT("BGBasin"))
        {
            Placement.AddToTranslation(FVector(-318.,0.,0.));
        }
        else if (Label==TEXT("Connecting"))
        {
            Placement.AddToTranslation(FVector(-312.,0.,0.));
        }
        Branch.Relative=Placement*Branch.Relative;
        if (Label==TEXT("BGCypress") || Label==TEXT("BGMeadow") || Label==TEXT("District 74 Lime") ||
            AnzuGarden::ThinOrchard(Label,Branch.Relative.GetLocation()))
        {
            Branch.Anchor=nullptr;
            continue;
        }
        if (Label==TEXT("BGBench"))
        {
            const FVector Seat=Branch.Relative.TransformPosition(FVector(-1831.,-691.,8.4));
            const FVector Front=Branch.Relative.TransformVector(FVector::ForwardVector);
            BenchFrame=FTransform(Front.Rotation(),Seat);
        }
        const double Width=N->GetNumberField(TEXT("width"));
        const bool bPivot=N->GetIntegerField(TEXT("doorIndex"))>=0;
        const bool bLighthouseDoor=bTower && Label==TEXT("Door");
        if (Width>0 || bLighthouseDoor)
        {
            Branch.Door=Doors.AddDefaulted();
            auto& Door=Doors[Branch.Door];
            Door.Label=Label;
            Door.Frame=Branch.Relative;
            Door.Width=bLighthouseDoor?154.:Width*100.;
            Door.Inward=Label==TEXT("Service")?-1.:N->GetNumberField(TEXT("inward"));
            if (bLighthouseDoor)
            {
                TowerIndex=Branch.Door;
                Door.Frame.AddToTranslation(FVector(0,72,0));
            }
        }
        if ((bPig && Id>=0) || bPivot || bLighthouseDoor || (bCrane && Id<0) || bFixture || (bProp && Parent<0))
        {
            auto* Pivot=NewObject<USceneComponent>(this);
            Attach(Pivot,Branch.Anchor,Branch.Relative);
            if (bPig)
            {
                const FName Part=Id==472?FName(*FString::Printf(TEXT("Hoof%d"),Hoof++)):FName(*Label);
                Furniture.Add(Part,Pivot);
            }
            else if (bCrane) { Machine.Add(FName(*Label),Pivot); }
            else if (bFixture || bProp) { Furniture.Add(FName(*Label),Pivot); }
            else
            {
                auto& Door=Doors[Branch.Door];
                const double Reach=bLighthouseDoor?143.4:
                    Point(N->GetArrayField(TEXT("colliders"))[0]->AsObject()->GetObjectField(TEXT("center"))).Y*2.;
                Door.Leaves.Add({Pivot,Branch.Relative,Reach*Branch.Relative.GetScale3D().Y});
            }
            Branch.Anchor=Pivot;
            Branch.Relative=FTransform::Identity;
        }
        if (Id>=0 && N->GetBoolField(TEXT("visible")))
        {
            const auto& Slots=N->GetArrayField(TEXT("slots"));
            auto Finish=[&](UStaticMeshComponent* Visual)
            {
                Visual->SetStaticMesh(ShapeAt(Id));
                Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                // Long strips of flat paving receive shadows. Including them as casters
                // fills the non-Nanite marking queue for the whole neighbourhood.
                const int32 Mat=N->GetIntegerField(TEXT("mat"));
                const bool bGround=(Mat==1 || Mat==6 || Mat==7 || Mat==8 || Mat==14 ||
                    (Mat>=103 && Mat<=108) || Mat==157 || Mat==158 || Mat==175 || Mat==196);
                Visual->SetCastShadow(!bGround && Mat!=62 && Mat!=229 && N->GetBoolField(TEXT("shadow")));
                if (HasNewJoinery(Id))
                {
                    // Both blue leaves share a mesh. Only the dining-room face is wood.
                    if (Id==127 && Doors.IsValidIndex(Branch.Door) && Doors[Branch.Door].Label==TEXT("Pantry"))
                    {
                        for (int32 J=0;J<Visual->GetNumMaterials();++J)
                            if (Visual->GetMaterial(J)==MaterialAt(117)) Visual->SetMaterial(J,MaterialAt(64));
                    }
                    return;
                }
                for (int32 J=0;J<Slots.Num();++J)
                {
                    const int32 Slot=int32(Slots[J]->AsNumber());
                    if ((Slot==81 || Slot==125) && Label.StartsWith(TEXT("BG")))
                    {
                        auto*& Shade=LampGlass.FindOrAdd(Slot);
                        if (!Shade)
                        {
                            Shade=UMaterialInstanceDynamic::Create(MaterialAt(Slot),this);
                            Shade->SetScalarParameterValue(TEXT("Fill"),Slot==81?61.f:17.f);
                        }
                        Visual->SetMaterial(J,Shade);
                    }
                    else Visual->SetMaterial(J,MaterialAt(Slot));
                }
            };
            if (Branch.Anchor==GetRootComponent())
            {
                FString Key=FString::FromInt(Id)+TEXT(":")+FString::FromInt(N->GetBoolField(TEXT("shadow")));
                for (auto& Slot:Slots) { Key+=TEXT("_")+FString::FromInt(int32(Slot->AsNumber())); }
                auto*& Pool=Pools.FindOrAdd(Key);
                if (!Pool)
                {
                    Pool=NewObject<UInstancedStaticMeshComponent>(this);
                    Finish(Pool);
                    Pool->SetupAttachment(Branch.Anchor);
                }
                Pool->AddInstance(Branch.Relative);
            }
            else
            {
                auto* Visual=NewObject<UStaticMeshComponent>(this);
                Finish(Visual);
                Attach(Visual,Branch.Anchor,Branch.Relative);
            }
        }
        if (Label==TEXT("BGLibrary"))
        {
            // The upholstery and its collision were extracted from the library
            // mesh. Move the same object when the chair is pulled out.
            auto* Chair=NewObject<UStaticMeshComponent>(this);
            Chair->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Anzu/Architecture/SM_Furniture_0115.SM_Furniture_0115")));
            Chair->SetMobility(EComponentMobility::Movable);
            Chair->SetCollisionProfileName(TEXT("BlockAll"));
            Chair->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Chair->SetCanEverAffectNavigation(false);
            Attach(Chair,Branch.Anchor,FTransform(FVector(-306.4,5.1,2.68))*Branch.Relative);
            Furniture.Add(TEXT("Seat Study"),Chair);
        }
        if (Label==TEXT("BGStairs"))
        {
            auto* Guard=NewObject<UBoxComponent>(this);
            Guard->InitBoxExtent(FVector(100.5,5.4,47.));
            Guard->SetCollisionProfileName(TEXT("BlockAll"));
            Guard->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Attach(Guard,Branch.Anchor,FTransform(FVector(-535.,260.8,118.5))*Branch.Relative);
        }
        for (auto& Item:N->GetArrayField(TEXT("colliders")))
        {
            auto C=Item->AsObject();
            const FString Kind=C->GetStringField(TEXT("kind"));
            FTransform Local(Point(C->GetObjectField(TEXT("center"))));
            UPrimitiveComponent* Primitive=nullptr;
            if (Kind==TEXT("mesh"))
            {
                auto* Mesh=NewObject<UStaticMeshComponent>(this);
                Mesh->SetStaticMesh(ShapeAt(C->GetIntegerField(TEXT("mesh"))));
                Mesh->SetVisibility(false);
                Mesh->SetCastShadow(false);
                Primitive=Mesh;
            }
            else if (Kind==TEXT("box"))
            {
                auto* Box=NewObject<UBoxComponent>(this);
                Box->InitBoxExtent(Point(C->GetObjectField(TEXT("size")))*.5);
                Primitive=Box;
            }
            else
            {
                auto* Capsule=NewObject<UCapsuleComponent>(this);
                const float Radius=float(100.*C->GetNumberField(TEXT("radius")));
                Capsule->InitCapsuleSize(Radius,FMath::Max(Radius,float(50.*C->GetNumberField(TEXT("height")))));
                int32 Axis=C->GetIntegerField(TEXT("direction"));
                if (Axis!=1) { Local.SetRotation(FQuat::FindBetweenNormals(FVector::UpVector,Axis==0?FVector::RightVector:FVector::ForwardVector)); }
                Primitive=Capsule;
            }
            Primitive->SetCollisionProfileName(TEXT("BlockAll"));
            Primitive->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Attach(Primitive,Branch.Anchor,Local*Branch.Relative);

        }
    }
    for (auto& Pair:Pools) { Pair.Value->RegisterComponent(); }
    for (const auto& Pair:Furniture)
    {
        if (Pair.Key!=TEXT("BGLid") && !Pair.Key.ToString().StartsWith(TEXT("Seat ")))
        {
            Pair.Value->SetVisibility(false,true);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu district ready: %d batches, %d doors"),Pools.Num(),Doors.Num());
}

#if !UE_BUILD_SHIPPING
int32 AAnzuDistrict::ReviewDoors(bool bOpen)
{
    int32 Passed=0;
    for (auto& Door:Doors)
    {
        if (bOpen)
        {
            const FVector P=Door.Frame.TransformPosition(FVector(61,0,0));
            if (ToggleDoor(P) && Door.bOpened) { ++Passed; }
        }
        else if (!Door.Leaves.IsEmpty() && Door.Angle==1.)
        {
            ++Passed;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu review doors %s %d/%d"),bOpen?TEXT("started"):TEXT("opened"),Passed,Doors.Num());
    return Passed;
}
#endif

bool AAnzuDistrict::TowerOpen() const
{
    return TowerIndex!=INDEX_NONE && Doors[TowerIndex].bOpened;
}

void AAnzuDistrict::SetTowerOpen(bool bOpen)
{
    if (TowerIndex==INDEX_NONE) { return; }
    FDistrictDoor& Door=Doors[TowerIndex];
    Door.Sign=1.;
    Door.bOpened=bOpen;
    SetActorTickEnabled(true);
}

int32 AAnzuDistrict::NearbyDoor(FVector Feet) const
{
    int32 Found=INDEX_NONE;
    double Best=149.;
    for (int32 I=0;I<Doors.Num();++I)
    {
        const auto& Door=Doors[I];
        const FVector P=Door.Frame.InverseTransformPosition(Feet);
        if (FMath::Abs(P.Z)>88.) continue;
        // Track the handle and the opening. The hinge can be rotated 90 or 180 degrees
        // in the building, and an open leaf is often nearer than the original doorway.
        const double End=Door.Width*.5;
        double Distance=FVector2D(P.X,FMath::Max(0.,FMath::Abs(P.Y)-End)).Size()+.13*FMath::Abs(P.Y);
        for (const auto& L:Door.Leaves)
        {
            const FVector Handle=L.Pivot->GetComponentLocation()+L.Pivot->GetRightVector()*(L.Reach*.88);
            Distance=FMath::Min(Distance,FVector::Dist2D(Handle,Feet));
        }
        if (Distance<Best) { Best=Distance; Found=I; }
    }
    return Found;
}

FString AAnzuDistrict::DoorHint(FVector Feet) const
{
    const int32 Found=NearbyDoor(Feet);
    if (Found==INDEX_NONE) { return {}; }
    static const TMap<FString,FString> Labels={
        {TEXT("Porch"),TEXT("玄关")},{TEXT("French"),TEXT("花园玻璃门")},{TEXT("Service"),TEXT("楼梯双门")},
        {TEXT("Kitchen"),TEXT("厨房")},{TEXT("Pantry"),TEXT("储物间")},{TEXT("Guest"),TEXT("客房")},
        {TEXT("Yuto"),TEXT("优人房间")},{TEXT("Twins"),TEXT("姐妹房")},{TEXT("Childhood"),TEXT("儿童房")},
        {TEXT("SharedSouth"),TEXT("南侧门")},{TEXT("SharedNorth"),TEXT("北侧门")},{TEXT("Wash"),TEXT("洗手间")},
        {TEXT("Bath"),TEXT("浴室")},{TEXT("Library"),TEXT("书房")},{TEXT("Connecting"),TEXT("连通门")},
        {TEXT("MainGate"),TEXT("铁艺正门")},{TEXT("SideGate"),TEXT("花园侧门")},{TEXT("Door"),TEXT("灯塔门")}
    };
    const auto& D=Doors[Found];
    return FString(D.bOpened?TEXT("关闭"):TEXT("打开"))+Labels.FindRef(D.Label);
}

bool AAnzuDistrict::ToggleDoor(FVector Feet)
{
    const int32 Found=NearbyDoor(Feet);
    if (Found==INDEX_NONE) { return false; }
    if (Found==TowerIndex) { SetTowerOpen(!TowerOpen()); return true; }
    auto* Nearest=&Doors[Found];
    if (!Nearest->bOpened && Nearest->Angle==0.)
    {
        const double Side=Nearest->Frame.InverseTransformPosition(Feet).X;
        Nearest->Sign=Nearest->Inward!=0?Nearest->Inward:(Side>0?1.:-1.);
    }
    Nearest->bOpened=!Nearest->bOpened;
    SetActorTickEnabled(true);
    return true;
}

void AAnzuDistrict::TrackScenery(UInstancedStaticMeshComponent* Set,const FString& Name,int32 Id,int32 Range,bool bShadow)
{
    EBatch Type;
    if (Id>=137 && Id<=148) Type=EBatch::Tree;
    else if (Id>=242 && Id<=265) Type=EBatch::Flower;
    else if (Id>=266 && Id<=289) Type=EBatch::Shrub;
    else if (Name.StartsWith(TEXT("SM_Atelier_25"))) Type=EBatch::Grass;
    else if (Name.StartsWith(TEXT("SM_Yamate_Auto_")) || Name.StartsWith(TEXT("SM_Yamate_Glass_"))) Type=EBatch::Car;
    else if (Name.StartsWith(TEXT("SM_Yamate_Ridge_")) || Name.StartsWith(TEXT("SM_Yamate_Hills_"))) Type=EBatch::Outer;
    else return;
    auto& Group=SceneryGroups.AddDefaulted_GetRef();
    Group={Set,Id,Range,Type,bShadow};
    if (SceneQuality!=3) UpdateScenery(Group);
}

void AAnzuDistrict::UpdateScenery(const FSceneryGroup& Group)
{
    auto* Set=Group.Set.Get();
    if (!Set) return;
    const int32 Q=SceneQuality;
    int32 End=Group.Range;
    bool Visible=true,Shadow=Group.bShadow;
    if (Group.Mesh>=0)
    {
        const int32 Id=AnzuGraphics::TreeMesh(Group.Mesh,Q);
        if (auto* Mesh=ShapeAt(Id); Mesh && Mesh!=Set->GetStaticMesh()) Set->SetStaticMesh(Mesh);
    }
    if (Q<3)
    {
        int32 MaxRange=0;
        switch (Group.Batch)
        {
        case EBatch::Tree:
        case EBatch::Flower:
            MaxRange=Q==0?14900:Q==1?19100:25100;
            Shadow&=Q>0;
            break;
        case EBatch::Shrub:
            MaxRange=Q==0?5500:Q==1?7600:9700;
            Shadow&=Q>1;
            break;
        case EBatch::Car:
            MaxRange=Q==0?8700:Q==1?11700:17500;
            break;
        case EBatch::Grass:
            MaxRange=Q<=1?2900:4400;
            Visible=Q!=0;
            Shadow=false;
            break;
        case EBatch::Outer:
            // Keep the harbour and hillside silhouettes on all presets.
            Shadow=false;
            break;
        }
        if (MaxRange>0) End=End>0?FMath::Min(End,MaxRange):MaxRange;
    }
    if (End>0) Set->SetCullDistances(FMath::Max(0,End-600),End);
    Set->SetCastShadow(Shadow);
    Set->SetVisibility(Visible);
}

void AAnzuDistrict::SetRenderingBudget(int32 Scenery,int32 Reflections)
{
    if (MirrorQuality!=Reflections)
    {
        MirrorQuality=Reflections;
        CurrentMirror=INDEX_NONE;
        if (MirrorSurface) MirrorSurface->SetVisibility(false);
    }
    if (SceneQuality==Scenery) return;
    SceneQuality=Scenery;
    for (const auto& Group:SceneryGroups) UpdateScenery(Group);
}

void AAnzuDistrict::AttachWheel(UInstancedStaticMeshComponent* Part,bool bRim)
{
    SetActorTickEnabled(true);
    auto& Layer=Wheel.AddDefaulted_GetRef();
    Layer.Part=Part;
    Layer.bRim=bRim;
    Layer.Frames.SetNum(Part->GetInstanceCount());
    for (int32 I=0;I<Layer.Frames.Num();++I) { Part->GetInstanceTransform(I,Layer.Frames[I]); }
    if (bRim && !Layer.Frames.IsEmpty())
    {
        Hub=Layer.Frames[0];
        // The axle is fixed. Only the rim and gondolas follow Revolution.
        auto* Face=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Architecture/MI_Bluff_LEDClock.MI_Bluff_LEDClock"));
        auto* Bar=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if (!Bar || !Face || ClockBars) return;
        ClockGlow=UMaterialInstanceDynamic::Create(Face,this);
        ClockBars=NewObject<UInstancedStaticMeshComponent>(this);
        ClockBars->SetupAttachment(GetRootComponent());
        ClockBars->SetRelativeTransform(Hub);
        ClockBars->SetStaticMesh(Bar);
        ClockBars->SetMaterial(0,ClockGlow);
        ClockBars->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ClockBars->SetCanEverAffectNavigation(false);
        ClockBars->SetCastShadow(false);
        ClockBars->SetVisibleInRayTracing(false);
        ClockBars->RegisterComponent();
    }
}

void AAnzuDistrict::SetWheelClock(double GameHour,float Daylight)
{
    if (!ClockBars) return;
    if (Daylight>=0.f)
    {
        const float Power=FMath::Lerp(6.2f,59.f,Daylight);
        if (!FMath::IsNearlyEqual(ClockPower,Power,.12f))
        {
            ClockPower=Power;
            ClockGlow->SetScalarParameterValue(TEXT("Power"),Power);
        }
    }
    const int32 Minute=FMath::FloorToInt(GameHour*60.+1.e-8)%(24*60);
    if (Minute==ClockMinute) return;
    ClockMinute=Minute;
    const int32 Digits[]={Minute/600,(Minute/60)%10,(Minute%60)/10,Minute%10};
    // Top, upper left/right, centre, lower left/right, bottom.
    constexpr uint8 Segments[]={0x77,0x24,0x5d,0x6d,0x2e,0x6b,0x7b,0x25,0x7f,0x6f};
    // All sixty segments stay in one instance buffer. Unlit bars retreat
    // inside the opaque dial so the display can change without reallocating.
    TArray<FTransform,TInlineAllocator<60>> Bars;
    for (int32 Face:{-1,1})
    {
        auto Add=[&](double U,double V,double W,double H,bool bOn)
        {
            Bars.Emplace(FQuat::Identity,FVector(Face*(bOn?857.:817.),-Face*U,V),FVector(.094,W,H));
        };
        for (int32 I=0;I<4;++I)
        {
            const double Center=(I-1.5)*342.+(I<2?-54.:54.);
            for (int32 Bit=0;Bit<7;++Bit)
            {
                const bool Horizontal=(Bit%3==0);
                const double X=Horizontal?0.:(Bit%3==1?-111.:111.);
                const double Z=Bit==0?211.:Bit<=2?106.:Bit==3?0.:Bit<=5?-106.:-211.;
                Add(Center+X,Z,Horizontal?2.13:.486,Horizontal?.477:1.69,
                    (Segments[Digits[I]]&(1<<Bit))!=0);
            }
        }
        for (int Sign:{-1,1}) Add(0.,Sign*81.,.55,.55,true);
    }
    if (!ClockBars->GetInstanceCount())
    {
        ClockBars->PreAllocateInstancesMemory(Bars.Num());
        for (const auto& T:Bars) ClockBars->AddInstance(T);
    }
    else
    {
        for (int32 I=0;I<Bars.Num();++I)
            ClockBars->UpdateInstanceTransform(I,Bars[I],false,I+1==Bars.Num(),true);
    }
}

void AAnzuDistrict::Tick(float Seconds)
{
    Super::Tick(Seconds);
    WheelTime+=Seconds;
    if (WheelTime-LastWheel>(SceneQuality<2?.33:.093) && !Wheel.IsEmpty())
    {
        LastWheel=WheelTime;
        const FQuat Revolution(Hub.GetUnitAxis(EAxis::X),WheelTime*(UE_DOUBLE_PI/450.));
        for (const auto& Layer:Wheel)
        {
            auto* Part=Layer.Part.Get();
            if (!Part) { continue; }
            for (int32 I=0;I<Layer.Frames.Num();++I)
            {
                auto Frame=Layer.Frames[I];
                if (Layer.bRim) Frame.SetRotation(Revolution*Frame.GetRotation());
                else Frame.SetLocation(Hub.GetLocation()+Revolution.RotateVector(Frame.GetLocation()-Hub.GetLocation()));
                Part->UpdateInstanceTransform(I,Frame,false,I==Layer.Frames.Num()-1,true);
            }
        }
    }
    const auto* Player=UGameplayStatics::GetPlayerPawn(this,0);
    if (!Player) { return; }
    bool bMoving=false;
    for (auto& Door:Doors)
    {
        if (Door.Angle==(Door.bOpened?1.:0.)) { continue; }
        const double Limit=TowerIndex!=INDEX_NONE && &Door==&Doors[TowerIndex]?87.66:90.;
        const double Next=FMath::FInterpConstantTo(Door.Angle,Door.bOpened?1.:0.,double(Seconds),1.96);
        const double Swing=FMath::DegreesToRadians(Limit*Next*Next*(3.-2.*Next)*Door.Sign);
        auto SwingPose=[Swing,&Door](const FDoorLeaf& Leaf)
        {
            FTransform Result=Leaf.Closed;
            const FQuat Q=Leaf.Closed.GetRotation()*FQuat(FVector::UpVector,Leaf.Reach<0.?-Swing:Swing);
            // Offset a butt hinge to the swing side of the stop. Keeping the pin
            // at the centre of the slab buries the near edge in its architrave.
            const double Pin=Door.Label==TEXT("Door")?0.:6.8*Door.Sign;
            Result.AddToTranslation((Q.GetForwardVector()-Leaf.Closed.GetRotation().GetForwardVector())*Pin);
            Result.SetRotation(Q);
            return Result;
        };
        // Keep collision on the moving leaf. Never finish a swing inside the player.
        const FVector Body=Player->GetActorLocation();
        bool Blocked=false;
        for (const auto& Leaf:Door.Leaves)
        {
            FVector Delta=Body-Leaf.Pivot->GetComponentLocation();
            if (Delta.Z< -60. || Delta.Z>287.) continue;
            Delta.Z=0;
            auto Gap=[&](const FTransform& Pose)
            {
                const FVector Offset=Body-Pose.GetLocation();
                const FVector Axis=Pose.GetRotation().GetRightVector();
                return (Offset-Axis*FMath::Clamp(Offset.Dot(Axis),FMath::Min(0.,Leaf.Reach),FMath::Max(0.,Leaf.Reach))).Size2D();
            };
            const double NextGap=Gap(SwingPose(Leaf));
            if (NextGap<29. && NextGap<Gap(Leaf.Pivot->GetRelativeTransform())-.00001) { Blocked=true; break; }
        }
        if (Blocked)
        {
            if (!Door.bOpened) Door.bOpened=true;
            bMoving=true;
            continue;
        }
        Door.Angle=Next;
        for (const auto& Leaf:Door.Leaves) Leaf.Pivot->SetRelativeTransform(SwingPose(Leaf));
        bMoving|=Next!=(Door.bOpened?1.:0.);
    }
    SetActorTickEnabled(bMoving || !Wheel.IsEmpty());
}
TArray<FString> AAnzuDistrict::Opened() const
{
    TArray<FString> Names;
    for (const auto& D:Doors) if (D.bOpened) Names.AddUnique(D.Label);
    return Names;
}

void AAnzuDistrict::RestoreDoors(const TArray<FString>& Names)
{
    for (auto& D:Doors)
    {
        if (!Names.Contains(D.Label)) continue;
        D.Sign=D.Inward!=0?D.Inward:1.;
        D.bOpened=true;
    }
    SetActorTickEnabled(true);
}
