#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnzuCrane.generated.h"

class AAnzuDistrict;
class UCapsuleComponent;
class USceneComponent;

UCLASS()
class ANZUUE5_API AAnzuCrane : public AActor
{
    GENERATED_BODY()
public:
    AAnzuCrane();
    void Setup(AAnzuDistrict* Map);
    void Drive(FVector2D Axis,bool bPress);
    virtual void Tick(float Dt) override;
    FString Status() const;
    int32 Awards[2]={0,0};
    float StrikeTime=1;
private:
    enum class EStage { Aim,Press,Lower,Close,Lift,Carry,Release,Return };
    EStage Stage=EStage::Aim;
    float Age=0,Height=152.4f,Opening=-23;
    bool bHasPlayed=false;
    FVector2D Target=FVector2D(4.1,1.7);
    FVector2D Direction=FVector2D::ZeroVector;
    UPROPERTY() TObjectPtr<AAnzuDistrict> District;
    UPROPERTY() TArray<TObjectPtr<UCapsuleComponent>> Toys;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Jaws;
    void Place(int32 Index);
    void MoveParts();
};
