#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnzuDistrict.generated.h"

class FJsonObject;
class UStaticMesh;
class USceneComponent;
class UPrimitiveComponent;
class UMaterialInterface;

UCLASS()
class ANZUUE5_API AAnzuDistrict : public AActor
{
    GENERATED_BODY()
public:
    AAnzuDistrict();
    void Assemble(bool bCape,USceneComponent* Mount,const TSharedPtr<FJsonObject>& Scene);
    const FTransform& MeadowBench() const { return BenchFrame; }
    void ReflectRoom(FVector Eye,FRotator View,double HorizontalFOV,float Dt);
    bool ToggleDoor(FVector Feet);
    FString DoorHint(FVector Feet) const;
    bool TowerOpen() const;
    void SetTowerOpen(bool bOpen);
    TArray<FString> Opened() const;
    void RestoreDoors(const TArray<FString>& Names);
    USceneComponent* Furnishing(FName Name) const { return Furniture.FindRef(Name); }
#if !UE_BUILD_SHIPPING
    int32 ReviewDoors(bool bOpen);
#endif
    virtual void Tick(float Seconds) override;
    UMaterialInterface* MaterialAt(int32 Id);
    UStaticMesh* ShapeAt(int32 Id);
    USceneComponent* CranePart(FName Name) const { return Machine.FindRef(Name); }
    USceneComponent* MachineRoot() const { return CranePart(TEXT("Clover Catch")); }
    int32 ToyMesh[2]={-1,-1};
    int32 ToyFinish[2]={-1,-1};

private:
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> ReflectionView;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> MirrorSurface;
    FTransform BenchFrame=FTransform::Identity;
    int32 CurrentMirror=INDEX_NONE;
    double MirrorAge=0.;
    struct FDoorLeaf
    {
        TWeakObjectPtr<USceneComponent> Pivot;
        FTransform Closed;
        double Reach; // signed hinge-to-latch span on local Y, in centimetres
    };
    struct FDistrictDoor
    {
        FTransform Frame;
        FString Label;
        double Width=0,Sign=0,Inward=0,Angle=0;
        bool bOpened=false;
        TArray<FDoorLeaf> Leaves;

    };
    TArray<FDistrictDoor> Doors;
    int32 NearbyDoor(FVector Feet) const;
    int32 TowerIndex=INDEX_NONE;
    UPROPERTY() TMap<FName,TObjectPtr<USceneComponent>> Furniture;
    UPROPERTY() TMap<FName,TObjectPtr<USceneComponent>> Machine;
    UPROPERTY() TMap<int32,TObjectPtr<UMaterialInterface>> Finishes;
    UPROPERTY() TMap<int32,TObjectPtr<UStaticMesh>> Shapes;
};
