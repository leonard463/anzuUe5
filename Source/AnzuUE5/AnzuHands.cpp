#include "AnzuHands.h"
#include "AnzuDistrict.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "ProceduralMeshComponent.h"

namespace AnzuHands
{
    constexpr int32 Left = 212;
    constexpr int32 Right = 233;
    constexpr int32 ChainLength = 20;
    constexpr float StrikeDuration = .49f;

    bool InChain(int32 Joint, int32 Arm)
    {
        return Joint >= Arm && Joint < Arm + ChainLength;
    }

    FQuat Turn(const FVector& Axis, double Degrees)
    {
        return FQuat(Axis, FMath::DegreesToRadians(Degrees));
    }
}

void FAnzuHands::Initialize(AAnzuDistrict* Map, const TSharedPtr<FJsonObject>& Scene)
{
    bActive = false;
    Sections.Reset();
    Joints.Reset();
    Stick = Map->CranePart(TEXT("Stick"));
    Button = Map->CranePart(TEXT("Drop"));
    auto* Mesh = NewObject<UProceduralMeshComponent>(Map);
    Map->AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Map->MachineRoot());
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetVisibility(false);
    Mesh->RegisterComponent();
    Surface = Mesh;

    for (const auto& Entry : Scene->GetArrayField(TEXT("bones")))
    {
        const auto& Bone = Entry->AsObject();
        auto& Joint = Joints.AddDefaulted_GetRef();
        Joint.Parent = Bone->GetIntegerField(TEXT("parent"));
        Joint.Rest = AnzuData::Point(Bone->GetObjectField(TEXT("offset")));
        if (Joint.Parent >= 0)
        {
            Joint.Rest += Joints[Joint.Parent].Rest;
        }
    }
    LeftBasis = Basis(AnzuHands::Left, 1.);
    RightBasis = Basis(AnzuHands::Right, -1.);

    const auto& Shapes = Scene->GetArrayField(TEXT("meshes"));
    for (const auto& Entry : Scene->GetArrayField(TEXT("nodes")))
    {
        const auto& Node = Entry->AsObject();
        const int32 Tag = Node->GetIntegerField(TEXT("tag"));
        if ((Tag != 1 && Tag != 8 && Tag != 21 && Tag != 22) || Node->GetStringField(TEXT("group")) != TEXT("Avatar"))
        {
            continue;
        }
        AnzuData::FShape Shape;
        Shape.Load(Shapes[Node->GetIntegerField(TEXT("mesh"))]->AsObject());
        AppendSection(Shape, Node->GetIntegerField(TEXT("outfit")), Map->MaterialAt(Node->GetIntegerField(TEXT("mat"))));
    }
    const auto Anri = AnzuData::Read(TEXT("Anri/character.json"));
    for (const auto& Entry : Anri->GetArrayField(TEXT("pieces")))
    {
        const auto Node = Entry->AsObject();
        if (Node->GetStringField(TEXT("label")) != TEXT("arms")) continue;
        AnzuData::FShape Shape;
        Shape.Load(Node);
        AppendSection(Shape, 1, Map->MaterialAt(Node->GetIntegerField(TEXT("mat"))), true);
    }
    const auto Office=AnzuData::Read(TEXT("Anri/Office/outfit.json"));
    for (const auto& Entry:Office->GetArrayField(TEXT("pieces")))
    {
        const auto Node=Entry->AsObject();
        const FString Label=Node->GetStringField(TEXT("label"));
        if (Label!=TEXT("arms") && Label!=TEXT("OL.01") && Label!=TEXT("OL.02") && Label!=TEXT("OL.08")) continue;
        AnzuData::FShape Shape;
        Shape.Load(Node);
        const TCHAR* Path=Label==TEXT("OL.08")?TEXT("/Game/Anzu/Materials/M_AnriPins.M_AnriPins"):
            TEXT("/Game/Anzu/Materials/OfficePoplin.OfficePoplin");
        AppendSection(Shape,0,Label==TEXT("arms")?Map->MaterialAt(272):LoadObject<UMaterialInterface>(nullptr,Path),true);
    }
}

void FAnzuHands::AppendSection(const AnzuData::FShape& Shape, int32 Outfit, UMaterialInterface* Material, bool bAnriModel)
{
    using namespace AnzuHands;
    const int32 Index = Sections.AddDefaulted();
    auto& Part = Sections[Index];
    Part.Outfit = Outfit;
    Part.bAnriModel = bAnriModel;
    TArray<int32> Remap, Triangles;
    TArray<FVector2D> UV, CutXY, CutZ;
    TArray<FColor> Colors;
    Remap.Init(INDEX_NONE, Shape.Count);
    for (int32 I = 0; I < Shape.IndexCount; I += 3)
    {
        const int32 First = Shape.Indices[I];
        const int32 Bone = Shape.Skin[First].Joint[0];
        if ((!InChain(Bone, Left) && !InChain(Bone, Right)) || FMath::Abs(Shape.Vertices[First].X) < .103f)
        {
            continue;
        }
        for (int32 K = 0; K < 3; ++K)
        {
            const int32 Source = Shape.Indices[I + K];
            if (Remap[Source] == INDEX_NONE)
            {
                const auto& V = Shape.Vertices[Source];
                const int32 Arm = V.X > 0 ? Left : Right;
                const int32 Dest = Part.Bind.AddDefaulted();
                Remap[Source] = Dest;
                auto& Vertex = Part.Bind[Dest];
                Vertex.Position = V.Position();
                Vertex.Normal = V.Normal();
                Vertex.Skin = Shape.Skin[Source];
                for (uint16& Joint : Vertex.Skin.Joint)
                {
                    if (!InChain(Joint, Arm))
                    {
                        Joint = static_cast<uint16>(Arm);
                    }
                }
                Part.Positions.Add(Vertex.Position);
                Part.Normals.Add(Vertex.Normal);
                UV.Add(V.UV());
                if (Outfit >= 0)
                {
                    CutXY.Emplace(V.Z * 100.f, V.X * 100.f);
                    CutZ.Emplace(V.Y * 100.f, 0.f);
                }
                Colors.Emplace(V.R, V.G, V.B, V.A);
            }
            Triangles.Add(Remap[Source]);
        }
    }
    Surface->CreateMeshSection(Index, Part.Positions, Triangles, Part.Normals, UV, CutXY, CutZ, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
    Surface->SetMaterial(Index, Material);
}

FQuat FAnzuHands::Basis(int32 Arm, double Side) const
{
    const FVector Axis = Joints[Arm + 4].Rest - Joints[Arm + 2].Rest;
    const FVector Thumb = Joints[Arm + 8].Rest - Joints[Arm + 17].Rest;
    return FRotationMatrix::MakeFromXZ(Axis, FVector::CrossProduct(Axis, Thumb) * Side).ToQuat().Inverse();
}

void FAnzuHands::Reach(int32 Arm, const FVector& Wrist, const FVector& Shaft, const FQuat& Palm, const FQuat& Bind)
{
    auto& Hand = Joints[Arm + 4];
    Hand.Rotation = Palm * Bind;
    Hand.Position = Wrist;
    const FQuat Rotate = FRotationMatrix::MakeFromXZ(Shaft, Palm.GetUpVector()).ToQuat() * Bind;
    for (int32 I = Arm; I < Arm + 4; ++I)
    {
        Joints[I].Position = Wrist + Rotate.RotateVector(Joints[I].Rest - Hand.Rest);
        Joints[I].Rotation = Rotate;
    }
    for (int32 I = Arm + 5; I < Arm + AnzuHands::ChainLength; I += 3)
    {
        Joints[I].Position = Wrist + Hand.Rotation.RotateVector(Joints[I].Rest - Hand.Rest);
    }
}

void FAnzuHands::Aim(int32 Finger, const FVector& Direction)
{
    auto& Joint = Joints[Finger];
    auto& Child = Joints[Finger + 1];
    const auto& Parent = Joints[Joint.Parent].Rotation;
    const FVector Delta = Child.Rest - Joint.Rest;
    Joint.Rotation = FQuat::FindBetweenVectors(Parent.RotateVector(Delta), Direction) * Parent;
    Child.Position = Joint.Position + Joint.Rotation.RotateVector(Delta);
    Child.Rotation = Joint.Rotation;
}

void FAnzuHands::Curl(int32 Finger, const FQuat& Palm, double Fan, double Base, double Mid, double End)
{
    using namespace AnzuHands;
    const FQuat Spread = Palm * Turn(FVector::UpVector, Fan);
    Aim(Finger, (Spread * Turn(FVector::RightVector, Base)).GetForwardVector());
    Aim(Finger + 1, (Spread * Turn(FVector::RightVector, Mid)).GetForwardVector());
    Joints[Finger + 2].Rotation = Turn(Spread.GetRightVector(), End - Mid) * Joints[Finger + 1].Rotation;
}

void FAnzuHands::Show(bool bVisible, bool bUniform, bool bAnri)
{
    bActive = bVisible;
    const int32 Costume = bUniform ? 1 : 0;
    if (bVisible)
    {
        for (int32 I = 0; I < Sections.Num(); ++I)
        {
            const auto& Part = Sections[I];
            const bool bSharedSleeve = !Part.bAnriModel && Part.Outfit == 1;
            Surface->SetMeshSectionVisible(I, (bSharedSleeve || Part.bAnriModel == bAnri) && (Part.Outfit < 0 || Part.Outfit == Costume));
        }
        LastPress = -1.f;
        Follow(1.f);
    }
    Surface->SetVisibility(bVisible);
}

void FAnzuHands::Follow(float PressTime)
{
    using namespace AnzuHands;
    if (!bActive)
    {
        return;
    }
    const FTransform& Lever = Stick->GetRelativeTransform();
    if (PressTime >= StrikeDuration && LastPress >= StrikeDuration && Lever.Equals(LastStick))
    {
        return;
    }
    LastStick = Lever;
    LastPress = PressTime;
    const FVector Knob = Lever.TransformPosition(FVector(0, 0, 12));
    const FQuat Across = FRotationMatrix::MakeFromXZ(FVector(1,.42,-.035), FVector(.44,-.95,.51)).ToQuat();
    const FQuat Grip = FQuat::Slerp(FQuat::Identity, Lever.GetRotation(), .35) * Across;
    Reach(Left, Knob + Grip.RotateVector(FVector(-6.4,.2,5.85)), FVector(1,.5,.12), Grip, LeftBasis);
    Curl(220, Grip, 3, 32, 55, 78);
    Curl(223, Grip, 1, 28, 57, 77);
    Curl(226, Grip, -1, 24, 52, 80);
    Curl(229, Grip, -4, 17, 42, 66);
    Aim(217, Knob + Grip.RotateVector(FVector(-2.9,4.1,3.4)) - Joints[217].Position);
    Aim(218, Knob + Grip.RotateVector(FVector(-1.7,4.6,1.5)) - Joints[218].Position);

    const auto Ease = [PressTime](double Start, double Stop)
    {
        return FMath::SmoothStep(Start, Stop, double(PressTime));
    };
    const double Raise = Ease(0,.094) * (1. - Ease(.094,.173));
    const double Strike = Ease(.075,.171) * (1. - Ease(.254,.44));
    const double Rebound = Ease(.245,.325) * (1. - Ease(.325,.49));
    const FQuat Palm = Turn(FVector::UpVector, -17) *
        Turn(FVector::RightVector, 12 - Raise * 24 - Strike + Rebound * 7) *
        Turn(FVector::ForwardVector, -5 + Strike);
    const FVector Offset(-8.8 + 2.8 * Strike - 1.5 * Raise, 5.5 - 3.4 * Strike, 7.26 - 1.62 * Strike + 7.6 * Raise + 3.1 * Rebound);
    Reach(Right, Button->GetRelativeTransform().TransformPosition(Offset), FVector(1,-.32,-.025 + Raise * .34), Palm, RightBasis);
    const double Curve = 1. - Strike;
    for (int32 I = 0; I < 4; ++I)
    {
        Curl(241 + 3 * I, Palm, (I - 1.3) * 5, 3 + Curve * 7, 6 + Curve * 12, 9 + Curve * 16);
    }
    Aim(238, Palm.RotateVector(FVector(.96,-.75,-.23 + .28 * Strike)));
    Aim(239, Palm.RotateVector(FVector(1,-.38,-.25 + .27 * Strike)));
    Deform();
}

void FAnzuHands::Deform()
{
    for (int32 Index = 0; Index < Sections.Num(); ++Index)
    {
        auto& Part = Sections[Index];
        if (!Surface->IsMeshSectionVisible(Index))
        {
            continue;
        }
        for (int32 I = 0; I < Part.Bind.Num(); ++I)
        {
            const FArmVertex& V = Part.Bind[I];
            FVector P = FVector::ZeroVector, N = FVector::ZeroVector;
            for (int32 K = 0; K < 4; ++K)
            {
                const double Weight = V.Skin.Weight[K];
                if (Weight > 0)
                {
                    const auto& Joint = Joints[V.Skin.Joint[K]];
                    P += (Joint.Position + Joint.Rotation.RotateVector(V.Position - Joint.Rest)) * Weight;
                    N += Joint.Rotation.RotateVector(V.Normal) * Weight;
                }
            }
            Part.Positions[I] = P;
            Part.Normals[I] = N.GetSafeNormal();
        }
        Surface->UpdateMeshSection(Index, Part.Positions, Part.Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
    }
}
