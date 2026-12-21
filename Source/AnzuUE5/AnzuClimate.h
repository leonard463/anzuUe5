#pragma once

#include "CoreMinimal.h"

class FJsonObject;

// Forecast time advances in world hours. The gate choreography uses real seconds.
struct FAnzuClimate
{
    double Hour=14.6, HoursLeft=2.25;
    enum ESky : int32 { Clear, Cloud, Shower };
    int32 Forecast=Clear;
    FRandomStream Stream;
    float Clouds=0.f, Rain=0.f, Ground=0.f, Fabric=0.f;
    float Age=-1.f;
    int32 PendingWeather=-1;
    static constexpr float Amen=1.504f, Enter=3.12f, Exit=4.44f, End=5.94f;
    double StartHour=0., JumpHours=0.;
    float SkyElapsed=.2f, RainClock=0.f, CanopyAge=.5f;
    bool bOutside=true;
    float BaseCover=.7f, BaseDensity=1.f;
    TArray<float> Lamps;
    void Read(const TSharedPtr<FJsonObject>& Data);
    void Write(FJsonObject& Data) const;
    void Preset(int32 Index);
    void Pass(double Hours);
    void Begin(int32 Target,int32 Weather);
    void Step(float Dt);
    bool Crossing() const { return Age>=0.f; }
};

struct FAnzuTimeGate
{
    FVector Direction=FVector::ForwardVector, Location=FVector::ZeroVector;
    FVector PrayerPoint=FVector::ZeroVector;
    float OriginYaw=0.f,Distance=0.f,Travelled=0.f,Speed=0.f,HalfWidth=72.f;
    bool bBlessed=false, bPlanned=false;
};

struct FAnzuShower
{
    // A camera-centred lattice stores world-space roof tops. Only newly
    // entered cells get a pair of traces when walking across the district.
    static constexpr int32 Radius=7, Width=Radius*2+1, Cell=154;
    struct FColumn
    {
        FIntPoint Key=FIntPoint(INT_MIN,INT_MIN);
        float Top=-1.e6f;
        float Floor=-1.e6f;
        bool bPaved=false;
    };
    FColumn Columns[Width*Width];
    float LastZ=-1.e6f;
    TArray<FVector> Points;
    TArray<int32> Triangles;
    TArray<FColor> Tint;
    TArray<FVector2D> UV;
};
