#include "AnzuClimate.h"
#include "AnzuGameMode.h"
#include "AnzuHorizon.h"
#include "AnzuDistrict.h"
#include "AnzuHome.h"
#include "AnzuMenu.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "ProceduralMeshComponent.h"

namespace AnzuClimate
{
    static double Wrap(double Hour)
    {
        return Hour-24.*FMath::FloorToDouble(Hour/24.);
    }

    static float Approach(float Source,float Target,double Duration,double Tau)
    {
        return Target+(Source-Target)*float(FMath::Exp(-Duration/Tau));
    }
}

void FAnzuClimate::Preset(int32 Index)
{
    static constexpr double Hours[]={14.6,12.7,17.72,22.,14.3,6.25};
    Hour=Hours[FMath::Clamp(Index,0,5)];
    Forecast=Index==4?Shower:(Index==1?Cloud:Clear);
    Clouds=Forecast==Clear?0.f:1.f;
    Rain=Ground=Fabric=Forecast==Shower?1.f:0.f;
}

void FAnzuClimate::Read(const TSharedPtr<FJsonObject>& Data)
{
    const float Cover=BaseCover, Density=BaseDensity;
    *this=FAnzuClimate{};
    BaseCover=Cover;
    BaseDensity=Density;
    Stream.GenerateNewSeed();
    if (!Data) return;
    int32 Legacy=0;
    Data->TryGetNumberField(TEXT("weather"),Legacy);
    Preset(FMath::Clamp(Legacy,0,3));
    int32 Seed=0;
    if (Data->TryGetNumberField(TEXT("forecastSeed"),Seed)) Stream.Initialize(Seed);
    Data->TryGetNumberField(TEXT("worldHour"),Hour);
    Data->TryGetNumberField(TEXT("skyNext"),HoursLeft);
    Data->TryGetNumberField(TEXT("skyState"),Forecast);
    Data->TryGetNumberField(TEXT("skyCover"),Clouds);
    Data->TryGetNumberField(TEXT("rain"),Rain);
    Data->TryGetNumberField(TEXT("groundWater"),Ground);
    Data->TryGetNumberField(TEXT("coatWater"),Fabric);
    Forecast=FMath::Clamp(Forecast,0,2);
    Hour=AnzuClimate::Wrap(Hour);
    HoursLeft=FMath::Clamp(HoursLeft,.01,8.);
    for (float* Amount:{&Clouds,&Rain,&Ground,&Fabric}) *Amount=FMath::Clamp(*Amount,0.f,1.f);
}

void FAnzuClimate::Write(FJsonObject& Data) const
{
    Data.SetNumberField(TEXT("forecastSeed"),Stream.GetCurrentSeed());
    Data.SetNumberField(TEXT("worldHour"),Hour);
    Data.SetNumberField(TEXT("skyNext"),HoursLeft);
    Data.SetNumberField(TEXT("skyState"),Forecast);
    Data.SetNumberField(TEXT("skyCover"),Clouds);
    Data.SetNumberField(TEXT("rain"),Rain);
    Data.SetNumberField(TEXT("groundWater"),Ground);
    Data.SetNumberField(TEXT("coatWater"),Fabric);
}

void FAnzuClimate::Pass(double Hours)
{
    // Subdivide at each change of weather and at most every in-game minute.
    // Fast-forward traverses the same forecast and drying as a normal walk.
    using AnzuClimate::Approach;
    Hour=AnzuClimate::Wrap(Hour+Hours);
    while (Hours>1.e-9)
    {
        if (HoursLeft<=1.e-9)
        {
            const float U=Stream.FRand();
            switch (Forecast)
            {
            case Clear: Forecast=U<.72f?Cloud:Shower; break;
            case Cloud: Forecast=U<.52f?Clear:Shower; break;
            default: Forecast=U<.79f?Cloud:Clear; break;
            }
            HoursLeft=Forecast==Shower?Stream.FRandRange(.82f,2.87f):
                (Forecast==Cloud?Stream.FRandRange(1.2f,3.48f):Stream.FRandRange(2.56f,5.53f));
        }
        const double H=FMath::Min3(Hours,HoursLeft,1./60.);
        HoursLeft-=H;
        Hours-=H;
        Clouds=Approach(Clouds,Forecast==Clear?0.f:1.f,H,.157);
        const float ShowerLevel=Forecast==Shower?FMath::SmoothStep(.42f,.94f,Clouds):0.f;
        Rain=Approach(Rain,ShowerLevel,H,.067);
        Ground=Approach(Ground,FMath::Sqrt(Rain),H,Rain>Ground?.124:(.66+Clouds*.73));
        const float Reaching=bOutside?Rain:0.f;
        Fabric=Approach(Fabric,Reaching,H,Reaching>Fabric?.15:(bOutside?.56:.32));
    }
}

void FAnzuClimate::Begin(int32 Target,int32 Weather)
{
    PendingWeather=FMath::Clamp(Weather,-1,2);
    StartHour=Hour;
    JumpHours=double(Target)-Hour;
    if (JumpHours<=0.) JumpHours+=24.;
    Age=0.f;
}

void FAnzuClimate::Step(float Dt)
{
    if (!Crossing()) { Pass(double(Dt)/60.); return; }
    const double Before=FMath::SmoothStep(Enter,Exit,Age);
    Age+=FMath::Min(Dt,.066f);
    const double After=FMath::SmoothStep(Enter,Exit,Age);
    Pass(JumpHours*(After-Before));
    if (After>=1.) Hour=AnzuClimate::Wrap(FMath::RoundToDouble(StartHour+JumpHours));
    if (PendingWeather>=0 && After>.15)
    {
        // During the passage bring in the selected sky. The forecast resumes
        // after a complete weather interval, even if the player crossed midnight.
        const float Transition=FMath::SmoothStep(.15f,.94f,float(After));
        Clouds=FMath::Lerp(Clouds,PendingWeather==Clear?0.f:1.f,Transition);
        Rain=FMath::Lerp(Rain,PendingWeather==Shower?1.f:0.f,Transition);
        if (PendingWeather==Shower)
        {
            Ground=FMath::Max(Ground,.87f*Transition);
            if (bOutside) Fabric=FMath::Max(Fabric,.67f*Transition);
        }
        if (After>=1.)
        {
            Forecast=PendingWeather;
            HoursLeft=Stream.FRandRange(2.41f,4.39f);
            PendingWeather=-1;
        }
    }
}

void AAnzuWalker::AdvanceClimate(float Dt)
{
    auto& C=Climate;
    if (!Menu->Active() && !bPhoto && !bVisiting && Passing<0.f)
    {
        C.CanopyAge+=Dt;
        if (C.CanopyAge>.26f || (C.Crossing() && C.Age<.15f))
        {
            const FVector Top=Feet()+FVector(0.,0.,142.);
            FCollisionQueryParams Trace(SCENE_QUERY_STAT(AnzuShelter),false,this);
            C.bOutside=!Indoors(Feet()) && !GetWorld()->LineTraceTestByChannel(Top,Top+FVector(0.,0.,2450.),ECC_Visibility,Trace);
            C.CanopyAge=0.f;
        }
        C.Step(Dt);
        C.SkyElapsed+=Dt;
        if (C.SkyElapsed>=(AtmosphereQuality==0?.36f:AtmosphereQuality==1?.24f:.135f) || C.Crossing()) RefreshSky();
    }
    if (Map && !bSeaside) Map->SetWheelClock(C.Hour,-1.f);
    Menu->ClockHour=float(C.Hour);
    Menu->SkyName=C.Rain>.14f?TEXT("雨天"):C.Clouds>.45f?TEXT("阴天"):TEXT("晴天");
}

// Presets are only for fixed reference views and compatibility with old saves.
void AAnzuWalker::Sky()
{
    const int32 Index=Lighting;
    Climate.Preset(Index);
    RefreshSky();
    Lighting=Index;
}

void AAnzuWalker::SetHour(double Hour)
{
    Climate.Hour=AnzuClimate::Wrap(Hour);
    RefreshSky();
}

void AAnzuWalker::RefreshSky()
{
    auto& C=Climate;
    C.SkyElapsed=0.f;
    const float Cover=C.Clouds, Rain=C.Rain;
    const float Hour=float(C.Hour);
    const float Alt=44.f*FMath::Cos((Hour-12.f)*UE_PI/12.f)+3.2f;
    const float Azimuth=180.f+15.f*(Hour-12.f)+(bSeaside?-87.f:6.9f);
    const float Day=FMath::SmoothStep(-5.2f,2.3f,Alt);
    const float Lamps=1.f-FMath::SmoothStep(-2.f,3.1f,Alt);
    const float Noon=FMath::SmoothStep(0.f,34.f,Alt);
    const float Sunset=1.f-FMath::SmoothStep(4.f,29.f,Alt);
    const float Warm=(1.f-Cover)*Sunset;
    const float Shadow=Day*FMath::SmoothStep(-4.6f,6.7f,Alt);
    const float Base=bSeaside?56800.f:62500.f;
    const float Lux=Shadow*FMath::Lerp(14500.f,Base,Noon)*FMath::Lerp(1.f,.304f-.141f*Rain,Cover);
    const auto SunColor=FMath::Lerp(
        FMath::Lerp(FLinearColor(1.f,.579f,.327f),bSeaside?FLinearColor(1.f,.94f,.882f):FLinearColor(1.f,.863f,.721f),1.f-Sunset),
        FLinearColor(.798f,.873f,1.f),Cover);
    Sun->SetWorldRotation(FRotator(-Alt,Azimuth,0.));
    Sun->SetIntensity(Lux);
    Sun->SetLightColor(SunColor);
    Sun->SetLightSourceAngle(FMath::Lerp(bSeaside?.64f:1.21f,9.6f,Cover));
    Sun->SetCastShadows(Lux>2.f && bDynamicShadows);
    Moon->SetWorldRotation(FRotator(FMath::Min(-9.f,Alt),Azimuth+180.f,0.));
    Moon->SetIntensity((1.f-Day)*(1.59f-.39f*Cover));
    Moon->SetCastShadows(Day<.96f && bDynamicShadows);
    SkyLight->SetIntensity(FMath::Lerp(.92f+Cover*.56f,1.16f+.85f*Cover+.18f*Rain,Day));
    const float Haze=AtmosphereQuality==0?Cover*.024f:0.f;
    Mist->SetFogDensity(FMath::Lerp(.014f,bSeaside?.0145f:.022f,Day)+Cover*.0126f+Rain*.027f+Haze);
    Mist->SetStartDistance(1770.f-1300.f*Rain);
    Mist->SetVolumetricFogExtinctionScale(.45f+.35f*Cover+.27f*Rain);
    if (CloudSky)
    {
        CloudSky->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"),C.BaseCover+Cover*.359f+Rain*.111f);
        CloudSky->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"),C.BaseDensity*(1.f+Cover*.76f+Rain*.52f));
    }
    bNight=Alt<.7f;
    Lighting=bNight?3:Cover>.5f?1:Sunset>.63f?2:0;
    if (Galaxy) Galaxy->SetVisibility(Alt< -3.f && Cover<.5f);
    if (Horizon) Horizon->SetNight(bNight);
    if (Map && !bSeaside) Map->SetWheelClock(C.Hour,Day*(1.f-.65f*Cover));
    auto& Grade=View->PostProcessSettings;
    Grade.AutoExposureBias=FMath::Lerp(.02f,bSeaside?.02f:-.07f,Day)-Cover*.15f-Rain*.26f;
    Grade.BloomIntensity=FMath::Lerp(.122f,bSeaside?.138f:.244f,Day*(1.f-Cover));
    Grade.WhiteTemp=FMath::Lerp(6100.f,6460.f,Day)-Cover*170.f;
    Grade.bOverride_AutoExposureMinBrightness=true;
    Grade.bOverride_AutoExposureMaxBrightness=true;
    Grade.AutoExposureMinBrightness=FMath::Lerp(bSeaside?2.75f:4.39f,1.5f,Day);
    Grade.AutoExposureMaxBrightness=FMath::Lerp(bSeaside?4.6f:6.2f,16.f,FMath::SmoothStep(-5.f,.4f,Alt));
    Grade.AutoExposureSpeedUp=C.Crossing()?36.f:3.2f;
    Grade.AutoExposureSpeedDown=C.Crossing()?31.f:1.9f;
    if (Gaslights.Num()!=C.Lamps.Num())
    {
        C.Lamps.Reset();
        for (const auto& Light:Gaslights) C.Lamps.Add(Light->Intensity);
    }
    for (int32 I=0;I<Gaslights.Num();++I)
    {
        Gaslights[I]->SetVisibility(Lamps>.005f);
        Gaslights[I]->SetIntensity(C.Lamps[I]*Lamps);
    }
    if (Map && Map->Home) { Map->Home->Illuminate(Lamps,Shadow,Cover,Warm,Sun->GetForwardVector()); }
    if (Map && Map->LanternGlass) Map->LanternGlass->SetScalarParameterValue(TEXT("Power"),1.f+178.f*Lamps);
    if (Map && Map->ParkGlass) Map->ParkGlass->SetScalarParameterValue(TEXT("Fill"),173.f*Lamps);
    if (DeckLens) DeckLens->SetScalarParameterValue(TEXT("Fill"),191.f*Lamps);
    for (auto& Light:Clerestory)
    {
        Light->SetIntensity(Shadow*(6190.f-2510.f*Cover-3310.f*Warm));
        Light->SetLightColor(FMath::Lerp(FLinearColor(.83f,.91f,1.f),FLinearColor(1.f,.69f,.46f),Warm));
        Light->SetVisibility(Shadow>.01f);
    }
    if (WeatherParameters)
    {
        auto* MaterialState=GetWorld()->GetParameterCollectionInstance(WeatherParameters);
        MaterialState->SetScalarParameterValue(TEXT("SurfaceWet"),C.Ground);
        MaterialState->SetScalarParameterValue(TEXT("AvatarWet"),C.Fabric);
        MaterialState->SetScalarParameterValue(TEXT("Rain"),C.Rain);
        MaterialState->SetScalarParameterValue(TEXT("Daylight"),Day);
        MaterialState->SetScalarParameterValue(TEXT("LampPower"),Lamps);
        MaterialState->SetScalarParameterValue(TEXT("WorldHour"),Hour);
    }
}
