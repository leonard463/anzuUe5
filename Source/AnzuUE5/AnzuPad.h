#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;
class FJsonObject;

struct FAnzuPad
{
    FAnzuPad();
    float MoveDead=.15f,LookDead=.14f,TriggerDead=.05f,Sensitivity=1.f,Turn=1.f;
    bool bInvert=false,bSwap=false,bUsing=false,bDriving=false,bPhoto=false;
    FVector2D Move=FVector2D::ZeroVector,Look=FVector2D::ZeroVector;
    double Throttle=0.,Steer=0.;
    float Zoom=0.f;
    void Poll(APlayerController* PC,float Dt,bool Driving,bool Photo);
    void Axes(FVector2D Left,FVector2D Right,float LT,float RT,float Dt);
    void Load(const FJsonObject& Data);
    void Save(FJsonObject& Data) const;
    void Reset();
    void Assign(bool Drive,int32 Slot,FKey Button);
    static const TArray<FKey>& Buttons();
    static const TArray<FKey>& Actions(bool Drive);
    static FString Name(FKey Button);
    FKey Match(FKey Action) const;
    FKey Binding(bool Drive,int32 Slot) const;
    FKey Hit(APlayerController* PC) const;
private:
    TArray<FKey> Walk,Vehicle;
};
