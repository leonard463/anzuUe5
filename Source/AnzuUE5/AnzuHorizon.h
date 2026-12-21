#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnzuHorizon.generated.h"

class AAnzuDistrict;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

UCLASS()
class ANZUUE5_API AAnzuHorizon : public AActor
{
    GENERATED_BODY()
public:
    AAnzuHorizon();
    void Build(AAnzuDistrict* Map);
    void SetNight(bool bEnabled);

private:
    int32 LastPhase=INDEX_NONE;
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> HarbourLights;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BridgeFinish;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PortFinish;
};
