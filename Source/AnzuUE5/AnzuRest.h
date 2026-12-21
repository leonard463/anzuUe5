#pragma once
#include "CoreMinimal.h"

class AAnzuDistrict;
class FAnzuRig;
class FJsonObject;
class USceneComponent;

class FAnzuRest
{
public:
    void Initialize(AAnzuDistrict* District,USceneComponent* Body,bool bSeaside);
    bool Use(FName Key,FVector Feet,float Heading);
    void Leave();
    void EndForTravel();
    void TurnAtMirror();
    bool Active() const { return !Action.IsNone(); }
    bool Tick(float Dt,bool bPhoto,bool bUniform,bool bNoShoes,FAnzuRig& Rig,float& Heading);
    FString Hint(FVector Feet) const;
    bool BesideFixture(FVector Feet) const;
    FVector BathFocus() const { return Place+FVector(0,0,9.5); }
    FVector Offset() const { return CameraOffset; }
    FName Activity() const { return Action; }
    void PhotoEnded() { DollLife=10.f; }
    void SuspendProps(bool bSuspend);
    bool TakeToast() { const bool Cue=bToast; bToast=false; return Cue; }
    bool HasDoll() const { return DollAge>=0.f; }
    bool DollFallen() const { return HasDoll() && bTopple && DollAge>=2.f; }
    void Save(const TSharedPtr<FJsonObject>& Object) const;
    void Load(const TSharedPtr<FJsonObject>& Object);
    int32 Album=0;
    bool bNightRequest=false;
    TWeakObjectPtr<USceneComponent> Textbook;

private:
    friend class FAnzuRig;
    struct FSpot
    {
        FName Type=NAME_None;
        FVector Surface=FVector::ZeroVector;
        FVector Face=FVector::ForwardVector;
        FName Chair=NAME_None;
        bool bRail=false;
        FString Label;
        bool Compact=false,LongSeat=false;
        FVector Pillow=FVector::ZeroVector;
        float Lip=22.f;
        double Detour=0.;
    };
    FSpot FindSpot(FName Key,FVector Feet) const;
    void Pose(FAnzuRig& Rig);
    void Approach(float& Heading);
    void SeatPath(FVector& Root,FQuat& Q);
    void Support(FAnzuRig& Rig);
    void ReclineHands(FAnzuRig& Rig,bool bUniform);
    void SeatLeg(FAnzuRig& Rig,int32 Leg,FVector3f Goal,FQuat4f Rotation,float Blend);
    void Finish();
    void DollTick(float Dt,bool bPhoto);
    void Cradle(FAnzuRig& Rig);
    void Drink(FAnzuRig& Rig);
    void EndDrink();
    void PrepareWine();
    float WineAge=-1.f,Blush=0.f;
    bool bWineChecked=false,bToast=false;
    TWeakObjectPtr<USceneComponent> Glass,Bottle;
    void Lift(FAnzuRig& Rig);
    void Book(bool bAnri);
    TWeakObjectPtr<AAnzuDistrict> Map;
    TWeakObjectPtr<USceneComponent> Figure,Chair,Lid,Toy,Pages;
    FName Action=NAME_None,Next=NAME_None;
    FVector Start=FVector::ZeroVector,Edge=FVector::ZeroVector,Place=FVector::ZeroVector,CameraOffset=FVector::ZeroVector;
    FVector Landing=FVector::ZeroVector,Corner=FVector::ZeroVector,Bypass=FVector::ZeroVector;
    float Lip=0,SurfaceZ=0,FloorZ=0,PathTime=0,ApproachTime=0,Clearance=0;
    bool bMattress=false,bBare=false,bSeatMotion=false,bAround=false;
    FQuat Initial=FQuat::Identity,Seat=FQuat::Identity,Bed=FQuat::Identity;
    FTransform ChairHome=FTransform::Identity,LidHome=FTransform::Identity;
    float Age=0,Phase=0,Duration=0,ToyAge=-1,ToyReach=0,NextToy=4,DollAge=-1,DollLife=0;
    float MirrorAngle=0.f,MirrorGoal=0.f;

    bool bCompact=false;
    bool bCape=false,bRail=false,bRising=false,bTopple=false,bPrayed=false,bPhotoLast=false;
};
