#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnzuGarden.generated.h"

class AAnzuDistrict;
class FJsonObject;

namespace AnzuGarden
{
    FTransform Place(const FString& Label, FTransform Local);
    bool ThinOrchard(const FString& Label, const FVector& Position);
}

UCLASS()
class ANZUUE5_API AAnzuGarden : public AActor
{
    GENERATED_BODY()
public:
    AAnzuGarden();
    void Setup(AAnzuDistrict* Map, const TSharedPtr<FJsonObject>& Scene);
};
