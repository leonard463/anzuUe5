#pragma once

#include "CoreMinimal.h"

class UPointLightComponent;
class USpotLightComponent;
class UDirectionalLightComponent;
class UProceduralMeshComponent;

struct FAnimeCharacterLighting
{
    static bool Enabled();
    static void Configure(UPointLightComponent* Lamp);
    static void Bind(UProceduralMeshComponent* Mesh,int32 Index);
    static void ConfigureStreet(USpotLightComponent* Light);
    static void Update(UPointLightComponent* Lamp,USpotLightComponent* Street,UDirectionalLightComponent* Sun,UDirectionalLightComponent* Moon,
        UProceduralMeshComponent* Body,const FTransform& Head,UProceduralMeshComponent* Guest,const FTransform& Other,
        const FVector& Camera,float Rain,bool bInside,float Dt);
};
