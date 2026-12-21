#pragma once
#include "CoreMinimal.h"

class AAnzuDistrict;
class AAnzuWalker;
class FAnzuRig;
class FAnzuMedia;
class UStaticMeshComponent;

struct FAnzuVending
{
    struct FStation
    {
        FTransform Base;
        TWeakObjectPtr<UStaticMeshComponent> Flap;
    };
    TArray<FStation> Stations;
    TWeakObjectPtr<UStaticMeshComponent> Can;
    int32 Selected=INDEX_NONE;
    FVector From=FVector::ZeroVector;
    float InitialYaw=0,Age=0,Drink=0,Relief=0;
#if !UE_BUILD_SHIPPING
    float GripGap=0;
#endif
    bool bKick=false;
    float Crouch() const { return FMath::SmoothStep(1.59f,2.41f,Age)*(1.f-FMath::SmoothStep(2.94f,3.74f,Age)); }
    bool Active() const { return Stations.IsValidIndex(Selected); }
    void Setup(AAnzuDistrict* District);
    int32 Find(FVector P) const;
    bool Start(FVector P,float Heading,bool bAnri);
    void End();
    void Door(float Open);
    void Tick(AAnzuWalker& Pawn,FVector Feet,float& Heading,FAnzuMedia& Media,float Dt);
    void Pose(FAnzuRig& Rig,bool bUniform,bool bShoeless);
};
