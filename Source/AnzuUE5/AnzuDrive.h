#pragma once
#include "CoreMinimal.h"

class AAnzuDistrict;
class AAnzuWalker;
class UBoxComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class USoundWaveProcedural;
class UAudioComponent;
class UProceduralMeshComponent;
class FJsonObject;

enum class EAnzuVehicle : uint8 { Family,Sports,Formula,Bicycle,Chair };
enum class EAnzuView : uint8 { Chase,Cockpit,Passenger };
enum class EAnzuDriveState : uint8 { Walk,Approach,Board,Run,Leave };

struct FAnzuVehicle
{
    EAnzuVehicle Kind=EAnzuVehicle::Family;
    FString Model,Name,Wrap;
    FVector Size=FVector::ZeroVector,Seat=FVector::ZeroVector,Helm=FVector::ZeroVector,Hinge=FVector::ZeroVector;
    FVector Accelerator=FVector::ZeroVector;
    FVector Latch=FVector::ZeroVector,Pull=FVector::ZeroVector;
    double Radius=0.,Tilt=0.;
    TArray<FVector> Axles;
    FTransform Pose=FTransform::Identity;
    TWeakObjectPtr<USceneComponent> Frame;
    TWeakObjectPtr<UBoxComponent> Shell;
    TWeakObjectPtr<UStaticMeshComponent> Door,Glass,Steering,Crank,Disc,Jet;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Wheels,Parts;
    bool IsCar() const { return Kind<=EAnzuVehicle::Formula; }
    bool HasDoor() const { return Kind<=EAnzuVehicle::Sports; }
    double WheelBase() const { return Axles[1].X-Axles[0].X; }
    double Clearance() const { return Kind==EAnzuVehicle::Chair?10.:Kind==EAnzuVehicle::Bicycle?13.:21.; }
    double Distance=0.,Pedal=0.;
    double Suspension[4]={};
    FTransform Controls(double Lock) const;
    FVector Handle(double Side,double Lock) const;
    FVector PedalPoint(double Side) const;
    void Place(double Lock,double Opening,double Roll);
};

struct FAnzuLane
{
    TArray<FVector> Points;
    double HalfWidth=0.;
};

struct FAnzuDriverInput
{
    double Throttle=0.,Turn=0.;
    float X=0.f,Y=0.f;
    bool bBrake=false,bBoost=false,bAuto=false,bView=false,bExit=false,bRecover=false,bRecenter=false;
};

struct FAnzuDrive
{
    TArray<FAnzuVehicle> Cars;
    TArray<FAnzuLane> Lanes;
    TArray<FBox> CameraHedges;
    EAnzuDriveState Phase=EAnzuDriveState::Walk;
    EAnzuView View=EAnzuView::Chase;
    int32 Selected=INDEX_NONE;
    double Speed=0.,Lock=0.,Age=0.,Tilt=0.,Nitro=0.,Energy=1.,Gaze=0.,Pitch=0.,Opening=0.,DoorLimit=0.;
    bool bAuto=false,bStopping=false,bObstructed=false,bCooling=false;
    FVector Outside=FVector::ZeroVector;
    float OutsideHeading=0.f;
    double Transfer=1.,Sprint=0.,Pedaling=0.,GasPress=0.,BrakePress=0.;
    static double ShoePitch(double Pressure) { return 1.12-.15*Pressure; }
    double Standing() const { return FMath::SmoothStep(0.,1.,Sprint); }
    FTransform OnFoot=FTransform::Identity;
    float WalkingFOV=84.f;
    FTransform LeaveView=FTransform::Identity;
    float LeaveFOV=84.f;
    bool Active() const { return Phase!=EAnzuDriveState::Walk && Cars.IsValidIndex(Selected); }
    FAnzuVehicle& Car() { return Cars[Selected]; }
    const FAnzuVehicle& Car() const { return Cars[Selected]; }
    void Create(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Plan);
    void Budget(int32 Quality);
    int32 Find(const AAnzuWalker& Walker) const;
    bool Board(AAnzuWalker& Walker);
    void Update(AAnzuWalker& Walker,FAnzuDriverInput Input,float Dt);
    void StepPhysics(AAnzuWalker& Walker,FAnzuDriverInput& Input,double Step);
    void Finish(AAnzuWalker& Walker);
    void Audio(AAnzuWalker& Walker,double Power);
    static constexpr int32 AudioRate=24000;
    double RenderAudio(TArrayView<int16> Samples,double Power);
    void Quiet();
    void Camera(AAnzuWalker& Walker,const FAnzuDriverInput& Input,double Weight,double Dt);
    void Driver(AAnzuWalker& Walker,double Weight,double Dt);
    bool GetExit(const AAnzuWalker& Walker,FVector& Foot) const;
    bool Advance(const AAnzuWalker& Walker,double Delta,double Angle,double Dt);
    double Lateral=0.,YawImpulse=0.,Rebound=0.;
    bool Recover(const AAnzuWalker& Walker);
    bool Route();
    bool Navigate(FAnzuDriverInput& Input);
    double DoorSpace(const AAnzuWalker& Walker) const;
    double BoostEffect() const;
    int32 Gear() const;
    double Revs() const;
private:
    FVector ContactNormal=FVector::ZeroVector,ContactArm=FVector::ZeroVector;
    void Deflect(double Dt);
    bool DoorPath(const AAnzuWalker& Walker);
    bool Approach(AAnzuWalker& Walker,bool bCancel,double Step);
    void Dashboard();
    void Headlights(bool bEnabled);
    TWeakObjectPtr<USpotLightComponent> Beams[2];
    TWeakObjectPtr<UProceduralMeshComponent> Instruments;
    double NextRefresh=0.;
    TArray<FVector> Path;
    int32 Waypoint=0,LoopStart=INDEX_NONE,LoopEnd=INDEX_NONE;
    double BlockedTime=0.;
    struct FPlayback
    {
        double Cycles=0.,ShiftCut=0.,BoostPhase=0.;
        int32 LastGear=1;
        double Latch=-1.,Shut=-1.,Ignition=-1.,Rev=0.,Load=0.,Filter=0.,Fade=0.;
        bool bLeft=false;
    } Playback;
    TWeakObjectPtr<USoundWaveProcedural> Wave;
    TWeakObjectPtr<UAudioComponent> Motor;
};
