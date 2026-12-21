#include "AnzuGarden.h"
#include "AnzuHedges.h"
#include "AnzuDistrict.h"
#include "AnzuData.h"
#include "Components/SceneComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace AnzuGarden
{
    bool ThinOrchard(const FString& Label, const FVector& Position)
    {
        if (Label!=TEXT("Sapling(Clone)") && Label!=TEXT("Garden tree")) return false;
        const double X=Position.X,Y=Position.Y;
        if (Y< -36300 && Y> -36610 && X> -8540 && X< -5180)
            return FMath::Abs(X+7866.)>4 && FMath::Abs(X+6846.)>4 && FMath::Abs(X+5571.)>4 && FMath::Abs(X+6081.)>4;
        return FVector::DistSquared2D(Position,FVector(-6666,-35056,0))<4.;
    }

    FTransform Place(const FString& Label, FTransform Local)
    {
        if (Label == TEXT("BGMeadow"))
        {
            Local.AddToTranslation(FVector(-1296., 0., 0.));
        }
        const bool bCanopy = Label == TEXT("Sapling(Clone)") &&
            FVector::DistSquared2D(Local.GetLocation(), FVector(3776., 811.7, 0.)) < 1.;
        if (bCanopy || Label == TEXT("Garden trunk") || Label == TEXT("BGArbor") || Label == TEXT("BGBench"))
        {
            const FVector OldSeat(3631., 891., 0.);
            const FVector NewSeat(Label==TEXT("BGBench")?2289.:2436.,1150.,0.);
            const FQuat TowardHouse(FVector::UpVector, UE_HALF_PI);
            Local.SetTranslation(NewSeat + TowardHouse.RotateVector(Local.GetLocation() - OldSeat));
            Local.SetRotation(TowardHouse * Local.GetRotation());
        }
        else if (Label==TEXT("Sapling(Clone)") || Label==TEXT("Garden tree"))
        {
            auto SetTree=[&](FVector Old,double X,double Y,double Size)
            {
                if (FVector::DistSquared2D(Local.GetLocation(),Old)>1.) return;
                FVector Base=Local.GetLocation();
                Base.X=X; Base.Y=Y;
                Base.Z=-36.3+(Base.Z+36.3)*Size;
                Local.SetTranslation(Base);
                Local.SetScale3D(Local.GetScale3D()*Size);
            };
            SetTree({3810,1486,0},1550.,899.,.84);
            SetTree({4160,1681,0},1720.,1415.,.74);
            SetTree({3692,342,0},3900.,674.,.57);
            if (FMath::Abs(Local.GetLocation().X+3195.)<1. && Local.GetLocation().Y< -18100.)
            {
                Local.AddToTranslation(FVector(110.,-355.,-4.));
                Local.SetScale3D(Local.GetScale3D()*FVector(.78,.78,1.31));
            }
        }
        else if (Label==TEXT("Fern(Clone)") && FMath::Abs(Local.GetLocation().Y+18374.4)<1.)
        {
            const auto P=Local.GetLocation();
            const double D=FMath::Sin(P.X*3.135);
            Local.SetTranslation({P.X+181.+31.*D,-18020.+54.*D,P.Z-6.});
            Local.SetScale3D(Local.GetScale3D()*(.78+.17*D));
        }
        return Local;
    }

    FIntPoint Cell(const FVector& P, double Width)
    {
        return FIntPoint(FMath::FloorToInt(P.X / Width), FMath::FloorToInt(P.Y / Width));
    }

    FVector Direction(double Angle)
    {
        return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
    }

    struct FBed
    {
        TArray<FVector> Points, Normals;
        TArray<FColor> Colors;
        TArray<int32> Indices;

        int32 Vertex(const FVector& P, const FVector& Normal, const FLinearColor& Tint)
        {
            Normals.Add(Normal.GetSafeNormal());
            Colors.Add(Tint.ToFColor(false));
            return Points.Add(P);
        }

        void Face(int32 A, int32 B, int32 C)
        {
            Indices.Add(A);
            Indices.Add(B);
            Indices.Add(C);
        }

        void Tuft(FRandomStream& Random, const FVector& Base, const FVector& Up, float Growth)
        {
            const float Yaw = Random.FRand() * 2.f * PI;
            const float Height = Random.FRandRange(4.8f, 11.6f) * Growth;
            const FLinearColor Green = FMath::Lerp(FLinearColor(.052f,.118f,.025f), FLinearColor(.209f,.312f,.055f), Random.FRand());
            const int32 Count = Random.RandRange(5, 9);
            for (int32 I = 0; I < Count; ++I)
            {
                const FVector D = Direction(Yaw + 2.4 * I + Random.FRandRange(-.36f,.36f));
                const FVector Side = FVector::CrossProduct(Up, D).GetSafeNormal();
                const FVector Start = Base + D * Random.FRandRange(.3f, 3.8f) - Up * .65;
                const FVector Width = Side * Random.FRandRange(.14f,.34f);
                const double H = Height * Random.FRandRange(.62f,1.23f);
                const FVector Bend = D * (H * Random.FRandRange(.19f,.83f)) + FVector(.37,.54,0);
                const FVector Elbow = Start + Up * (.59 * H) + Bend * .23;
                const FVector N = Up + Side * .38 - D * .18;
                const FLinearColor Shade = Green * Random.FRandRange(.8f,1.24f);
                const int32 K = Vertex(Start - Width, N, Shade * .44f);
                Vertex(Start + Width, N, Shade * .44f);
                Vertex(Elbow - Width * .65, N, Shade);
                Vertex(Elbow + Width * .65, N, Shade);
                Vertex(Start + Up * H + Bend, Up + D * .23, Shade * 1.55f);
                Face(K,K+1,K+2);
                Face(K+2,K+1,K+3);
                Face(K+2,K+3,K+4);
            }
        }

        void Rosette(FRandomStream& Random,const FVector& P,const FVector& Up)
        {
            const double Yaw=Random.FRand()*2.*PI;
            const double Scale=Random.FRandRange(.62f,1.18f);
            for (int32 I=0;I<9;++I)
            {
                const FVector D=Direction(Yaw+I*2.4);
                const FVector Side=FVector::CrossProduct(Up,D).GetSafeNormal();
                const double Reach=Scale*Random.FRandRange(6.f,13.f);
                const double H=Scale*(7.+1.6*I);
                const FLinearColor Tone=FMath::Lerp(FLinearColor(.024f,.089f,.014f),FLinearColor(.127f,.236f,.042f),Random.FRand());
                for (int32 J=0;J<5;++J)
                {
                    const double T=J*.25;
                    const double Width=Scale*(.06+1.52*FMath::Sin(PI*T));
                    const FVector Center=P+Up*(H*(1.9*T-1.21*T*T)-.21)+D*(Reach*T*T);
                    const FVector N=(Up*(.24+T)+D*(1.8*T-1.42)).GetSafeNormal();
                    const int32 K=Vertex(Center-Side*Width,N-Side*.34,Tone*(.31+.68*T));
                    Vertex(Center+Up*Width*.17,N,Tone*(.46+.82*T));
                    Vertex(Center+Side*Width,N+Side*.34,Tone*(.39+.67*T));
                    if (J>0) for (int32 W=K;W<K+2;++W)
                    {
                        Face(W-3,W,W+1);
                        Face(W-3,W+1,W-2);
                    }
                }
            }
        }

        void Flower(FRandomStream& Random, const FVector& Base, const FVector& Up)
        {
            const double Angle = Random.FRand() * 2. * PI;
            const FVector Lean = Direction(Angle);
            const FVector Side = FVector::CrossProduct(Up,Lean).GetSafeNormal();
            const FVector Bud = Base + Up * Random.FRandRange(9.f,15.f) + Lean * Random.FRandRange(.8f,2.6f);
            const FLinearColor Stem(.086f,.215f,.046f);
            const FLinearColor Petal = Random.FRand() < .7f ? FLinearColor(.84f,.81f,.69f) : FLinearColor(.43f,.36f,.72f);
            const FLinearColor Pollen(.97f,.53f,.037f);
            const FVector Normal = (Up + Lean * .37).GetSafeNormal();
            const FVector Across = FVector::CrossProduct(Normal,Side);
            const int32 S = Vertex(Base - Side * .115, Up, Stem * .5f);
            Vertex(Base + Side * .115, Up, Stem * .5f);
            Vertex(Bud - Side * .09, Normal, Stem);
            Vertex(Bud + Side * .09, Normal, Stem);
            Face(S,S+1,S+2);
            Face(S+2,S+1,S+3);
            const int32 Center = Vertex(Bud + Normal * .28, Normal, Pollen);
            const int32 Count = Random.RandRange(5,8);
            const double Radius = Random.FRandRange(1.32f,2.25f);
            for (int32 I = 0; I < Count; ++I)
            {
                const double Theta = 2. * PI * I / Count;
                const FVector D = Side * FMath::Cos(Theta) + Across * FMath::Sin(Theta);
                const FVector Edge = Bud + D * Radius * Random.FRandRange(.87f,1.09f) + Normal * Random.FRandRange(-.12f,.31f);
                const FVector Width = FVector::CrossProduct(Normal,D) * (Radius * .24);
                const int32 K = Vertex(Bud + D * Radius * .26, Normal, Pollen * .8f);
                Vertex(Bud + D * Radius * .18, Normal, Petal * .68f);
                Vertex(Edge - Width, Normal - D * .15, Petal);
                Vertex(Edge + Width, Normal + D * .15, Petal);
                Vertex(Edge + D * .21 * Radius, Normal, Petal);
                Face(Center,K,Center+1+5*((I+1)%Count));
                Face(K+1,K+2,K+3);
                Face(K+2,K+4,K+3);
            }
        }

        void Leaf(FRandomStream& Random, const FVector& Base, const FVector& Up)
        {
            const FVector D = FVector::VectorPlaneProject(Direction(Random.FRand()*2.*PI),Up).GetSafeNormal();
            const double Length = Random.FRandRange(2.3f,4.6f);
            const FVector W = FVector::CrossProduct(Up,D) * (.44 * Length);
            const FVector P = Base + Up * .22;
            const FLinearColor Tint = FMath::Lerp(FLinearColor(.075f,.085f,.033f), FLinearColor(.375f,.186f,.054f), Random.FRand());
            const int32 S = Vertex(P - D * Length, Up, Tint * .57f);
            Vertex(P + W, Up - W * .16, Tint);
            Vertex(P + Up * .27, Up, Tint * 1.34f);
            Vertex(P - W, Up + W * .16, Tint * .82f);
            Vertex(P + D * Length + Up * Random.FRandRange(.23f,1.04f), Up, Tint);
            Face(S,S+2,S+1);
            Face(S,S+3,S+2);
            Face(S+2,S+4,S+1);
            Face(S+2,S+3,S+4);
        }
    };
}

#include "AnzuGardenWall.inl"

AAnzuGarden::AAnzuGarden()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Meadow")));
}

void AAnzuGarden::Setup(AAnzuDistrict* Map, const TSharedPtr<FJsonObject>& Scene)
{
    using namespace AnzuGarden;
    const auto& Nodes = Scene->GetArrayField(TEXT("nodes"));
    const auto& Meshes = Scene->GetArrayField(TEXT("meshes"));
    TArray<FTransform> World;
    World.SetNum(Nodes.Num());
    TArray<FVector> Trees;
    TArray<int32> Grounds;
    TSet<FIntPoint> Coverage;
    int32 MaterialId = INDEX_NONE;
    constexpr double Grid = 38.;
    for (int32 I = 0; I < Nodes.Num(); ++I)
    {
        const auto& Node = Nodes[I]->AsObject();
        if (Node->GetStringField(TEXT("group")) != TEXT("Park")) { continue; }
        const int32 Parent = Node->GetIntegerField(TEXT("parent"));
        const FString Name = Node->GetStringField(TEXT("label"));
        World[I] = Place(Name, AnzuData::Transform(Node));
        if (Parent >= 0) { World[I] *= World[Parent]; }
        if (Name == TEXT("Somei Yoshino") || Name == TEXT("Garden tree") || Name == TEXT("Garden trunk") || Name == TEXT("Sapling(Clone)"))
        {
            if (!ThinOrchard(Name,World[I].GetLocation())) Trees.Add(World[I].GetLocation());
        }
        else if (Name == TEXT("BGMeadow"))
        {
            Grounds.Add(I);
        }
        else if (Name == TEXT("Lawn 1"))
        {
            MaterialId = Node->GetIntegerField(TEXT("mat"));
            AnzuData::FShape Grass;
            Grass.Load(Meshes[Node->GetIntegerField(TEXT("mesh"))]->AsObject());
            for (int32 K = 0; K < Grass.Count; K += 9)
            {
                Coverage.Add(Cell(World[I].TransformPosition(Grass.Vertices[K].Position()),Grid));
            }
        }
    }
    Border(this,Map,Nodes,Meshes,World);
    if (MaterialId == INDEX_NONE) { return; }
    UMaterialInterface* Finish = Map->MaterialAt(MaterialId);
    TMap<FIntPoint,FBed> Beds;
    FRandomStream Random(692047);
    for (int32 Id : Grounds)
    {
        const auto& Node = Nodes[Id]->AsObject();
        const bool bGarden = Node->GetStringField(TEXT("label")) == TEXT("BGMeadow");
        AnzuData::FShape Ground;
        Ground.Load(Meshes[Node->GetIntegerField(TEXT("mesh"))]->AsObject());
        for (int32 I = 0; I < Ground.IndexCount; I += 3)
        {
            const auto& A = Ground.Vertices[Ground.Indices[I]];
            if (A.Ny < .91f) { continue; }
            const FVector P = World[Id].TransformPosition(A.Position());
            const FVector AB = World[Id].TransformPosition(Ground.Vertices[Ground.Indices[I+1]].Position()) - P;
            const FVector AC = World[Id].TransformPosition(Ground.Vertices[Ground.Indices[I+2]].Position()) - P;
            const FVector Cross = FVector::CrossProduct(AB,AC);
            const double Area = Cross.Size() * .00005;
            if (Area < .01) { continue; }
            const FVector Up = (Cross.Z < 0 ? -Cross : Cross).GetSafeNormal();
            const int32 Count = FMath::FloorToInt(Area * (bGarden ? 38. : 8.2) + Random.FRand());
            for (int32 J = 0; J < Count; ++J)
            {
                double U = Random.FRand(), V = Random.FRand();
                if (U + V > 1.) { U = 1. - U; V = 1. - V; }
                const FVector Root = P + AB * U + AC * V;
                if (!bGarden && FVector::DistSquared2D(Root,FVector(440.,-1680.,0.))<FMath::Square(1260.))
                {
                    continue;
                }
                if (bGarden)
                {
                    if (Root.Z< -681.3 || Root.Z> -680.7) continue;
                    const FVector AtSeat = Map->MeadowBench().InverseTransformPosition(Root);
                    if (FMath::Abs(AtSeat.X) < 70. && FMath::Abs(AtSeat.Y) < 100.) { continue; }
                    if (FMath::Square((Root.X+5895.)/232.)+FMath::Square((Root.Y+35435.)/65.)<.98) continue;
                }
                else
                {
                    const FIntPoint C = Cell(Root,Grid);
                    if (!Coverage.Contains(C) || !Coverage.Contains(C+FIntPoint(1,0)) || !Coverage.Contains(C-FIntPoint(1,0)) ||
                        !Coverage.Contains(C+FIntPoint(0,1)) || !Coverage.Contains(C-FIntPoint(0,1))) { continue; }
                }
                const float Patch = FMath::PerlinNoise2D(FVector2D(Root.X,Root.Y) * .008);
                double Nearest = 100000.;
                for (const FVector& Tree : Trees) { Nearest = FMath::Min(Nearest,FVector::DistSquared2D(Tree,Root)); }
                if (Nearest < 900.) { continue; }
                if (bGarden && (Root.Y< -36056. || Root.X> -5370.)) continue;
                const bool bLitter = Nearest < 51000. && Random.FRand() < .21f;
                if (!bLitter && Random.FRand() > .48f + Patch * .85f) { continue; }
                FBed& Bed = Beds.FindOrAdd(Cell(Root,720.));
                if (Nearest<32900. && Patch>-.12f && Random.FRand()<.17f) { Bed.Rosette(Random,Root,Up); }
                else if (bLitter) { Bed.Leaf(Random,Root,Up); }
                else
                {
                    Bed.Tuft(Random,Root,Up,(bGarden?.54f:1.f)*(1.f + Patch * .67f + (Nearest<71300.?.49f:0.f)));
                    if (Patch > .12f && Random.FRand() < .086f) { Bed.Flower(Random,Root,Up); }
                }
            }
        }
    }
    int32 Triangles = 0;
    for (auto& Entry : Beds)
    {
        const auto& Bed = Entry.Value;
        auto* Batch = NewObject<UProceduralMeshComponent>(this);
        Batch->SetupAttachment(GetRootComponent());
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCastShadow(false);
        Batch->SetVisibleInRayTracing(false);
        Batch->SetCullDistance(1850.f);
        Batch->CreateMeshSection(0,Bed.Points,Bed.Indices,Bed.Normals,TArray<FVector2D>(),Bed.Colors,TArray<FProcMeshTangent>(),false);
        Batch->SetMaterial(0,Finish);
        Batch->RegisterComponent();
        Triangles += Bed.Indices.Num() / 3;
    }
    UE_LOG(LogTemp, Display, TEXT("Anzu meadow: %d patches, %d triangles"), Beds.Num(), Triangles);
}
