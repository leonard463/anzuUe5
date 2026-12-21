#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AnzuBakeCommandlet.generated.h"

UCLASS()
class ANZUUE5_API UAnzuBakeCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UAnzuBakeCommandlet();
    virtual int32 Main(const FString& Params) override;
};
