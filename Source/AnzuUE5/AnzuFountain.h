#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnzuFountain.generated.h"

class AAnzuDistrict;
class FJsonObject;
class UProceduralMeshComponent;
struct FAnzuFountainState;

UCLASS()
class ANZUUE5_API AAnzuFountain : public AActor
{
    GENERATED_BODY()

public:
    AAnzuFountain();
    int32 WaterQuality=3;
    float WaterDepthAt(const FVector& Contact) const;
    void Setup(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Scene);
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Plaza;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Garden;
    TSharedPtr<FAnzuFountainState> Flow;
};
