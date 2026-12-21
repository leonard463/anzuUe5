#pragma once

#include "CoreMinimal.h"
#include "AnzuData.h"

class AAnzuDistrict;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;

class FAnzuHands
{
public:
    void Initialize(AAnzuDistrict* Map, const TSharedPtr<FJsonObject>& Scene);
    void Show(bool bVisible, bool bUniform, bool bAnri);
    void Follow(float PressTime);

private:
    struct FJoint
    {
        FVector Rest;
        FVector Position;
        FQuat Rotation;
        int32 Parent;
    };
    struct FArmVertex
    {
        FVector Position;
        FVector Normal;
        AnzuData::FInfluence Skin;
    };
    struct FSection
    {
        int32 Outfit;
        bool bAnriModel = false;
        TArray<FArmVertex> Bind;
        TArray<FVector> Positions;
        TArray<FVector> Normals;
    };

    void AppendSection(const AnzuData::FShape& Shape, int32 Outfit, UMaterialInterface* Material, bool bAnriModel=false);
    FQuat Basis(int32 Arm, double Side) const;
    void Reach(int32 Arm, const FVector& Wrist, const FVector& Shaft, const FQuat& Palm, const FQuat& Bind);
    void Aim(int32 Finger, const FVector& Direction);
    void Curl(int32 Finger, const FQuat& Palm, double Fan, double Base, double Mid, double End);
    void Deform();

    TWeakObjectPtr<UProceduralMeshComponent> Surface;
    TWeakObjectPtr<USceneComponent> Stick;
    TWeakObjectPtr<USceneComponent> Button;
    TArray<FJoint> Joints;
    TArray<FSection> Sections;
    FQuat LeftBasis;
    FQuat RightBasis;
    FTransform LastStick = FTransform::Identity;
    float LastPress = -1.f;

    bool bActive = false;
};
