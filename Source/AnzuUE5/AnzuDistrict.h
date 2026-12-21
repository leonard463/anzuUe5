#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnzuDistrict.generated.h"

class FJsonObject;
struct FAnzuDrive;
class UStaticMesh;
class UInstancedStaticMeshComponent;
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
    TArray<FTransform> ParkSeats;
    void SetRenderingBudget(int32 Scenery,int32 Reflections);
    int32 SceneQuality=3;
    void TrackScenery(UInstancedStaticMeshComponent* Set,const FString& Name,int32 Id,int32 Range,bool bShadow);
    void AttachWheel(UInstancedStaticMeshComponent* Part,bool bRim);
    void SetWheelClock(double GameHour, float Daylight);
    TArray<FVector> StreetLights, AvenueLights, RoadLights;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> LanternGlass;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> ParkGlass;
    TSharedPtr<FJsonObject> StreetPlan;
    TSharedPtr<FAnzuDrive> Fleet;
    TSharedPtr<struct FAnzuHome> Home;
    const FTransform& MeadowBench() const { return BenchFrame; }
    void ReflectRoom(FVector Eye,FRotator View,double HorizontalFOV,float Dt);
    bool ToggleDoor(FVector Feet);
    FVector DoorStep(FVector Feet);
    bool IsGivingWay() const { return YieldDoor!=INDEX_NONE; }
    FString DoorHint(FVector Feet) const;
    bool TowerOpen() const;
    void SetTowerOpen(bool bOpen);
    TArray<FString> Opened() const;
    void RestoreDoors(const TArray<FString>& Names);
    USceneComponent* Furnishing(FName Name) const { return Furniture.FindRef(Name); }
#if !UE_BUILD_SHIPPING
    int32 ReviewDoors(bool bOpen);
    bool ReviewPullSide(float Dt);
#endif
    virtual void Tick(float Seconds) override;
    UMaterialInterface* MaterialAt(int32 Id);
    UStaticMesh* ShapeAt(int32 Id);
    static FString ShapePath(int32 Id);
    USceneComponent* CranePart(FName Name) const { return Machine.FindRef(Name); }
    USceneComponent* MachineRoot() const { return CranePart(TEXT("Clover Catch")); }
    int32 ToyMesh[2]={-1,-1};
    int32 ToyFinish[2]={-1,-1};

private:
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> ReflectionView;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> MirrorSurface;
    FTransform BenchFrame=FTransform::Identity;
    enum class EBatch : uint8 { Tree,Flower,Car,Grass,Shrub,Outer };
    struct FSceneryGroup
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Set;
        int32 Mesh,Range;
        EBatch Batch;
        bool bShadow;
    };
    TArray<FSceneryGroup> SceneryGroups;
    void UpdateScenery(const FSceneryGroup& Group);
    int32 MirrorQuality=4;
    struct FObservationWheel
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Part;
        TArray<FTransform> Frames;
        bool bRim=false;
    };
    TArray<FObservationWheel> Wheel;
    FTransform Hub=FTransform::Identity;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> ClockBars;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ClockGlow;
    int32 ClockMinute=INDEX_NONE;
    float ClockPower=-1.f;
    double WheelTime=0.,LastWheel=0.;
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
        bool bOpened=false,bRecovering=false;
        double Obstructed=0.;
        TArray<FDoorLeaf> Leaves;

    };
    TArray<FDistrictDoor> Doors;
    int32 NearbyDoor(FVector Feet) const;
    FTransform DoorPose(const FDistrictDoor& Door,const FDoorLeaf& Leaf,double Phase) const;
    static double DoorGap(const FDoorLeaf& Leaf,const FTransform& Pose,FVector Body);
    void PlanDoorStep(int32 Index,FVector Feet);
    int32 YieldDoor=INDEX_NONE;
    FVector YieldGoal=FVector::ZeroVector;
    float YieldRemaining=0.f;
    int32 TowerIndex=INDEX_NONE;
    UPROPERTY() TMap<FName,TObjectPtr<USceneComponent>> Furniture;
    UPROPERTY() TMap<FName,TObjectPtr<USceneComponent>> Machine;
    UPROPERTY() TMap<int32,TObjectPtr<UMaterialInterface>> Finishes;
    UPROPERTY() TMap<int32,TObjectPtr<UStaticMesh>> Shapes;
};
