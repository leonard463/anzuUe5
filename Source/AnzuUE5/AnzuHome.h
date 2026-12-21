#pragma once
#include "CoreMinimal.h"

class AAnzuDistrict;
class FAnzuRig;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class URectLightComponent;
class UStaticMeshComponent;
struct FAnzuTub;

struct FAnzuHome
{
    void Prepare(AAnzuDistrict& Map);
    void Shade(AAnzuDistrict& Map,UStaticMeshComponent& Model,int32 Id);
    void Track(UPointLightComponent* Lamp);
    void Illuminate(float Dusk,float Sun,float Overcast,float Sunset,const FVector& SunDirection);
    float WaterDepthAt(const FVector& Contact) const;
    void Water(float Dt,FVector Feet,FVector Velocity,FVector CameraRight,bool bBath,bool bShower,FAnzuRig& Rig,float& Fabric);
private:
    struct FRoomLight
    {
        TWeakObjectPtr<UPointLightComponent> Light;
        float Reference;
    };
    TArray<FRoomLight> Lamps;
    TArray<TWeakObjectPtr<URectLightComponent>> Windows;
    TArray<TWeakObjectPtr<UPointLightComponent>> WallLights;
    TWeakObjectPtr<UMaterialInstanceDynamic> Opal,Amber,WallSilk;
    TSharedPtr<FAnzuTub> Tub;
};
