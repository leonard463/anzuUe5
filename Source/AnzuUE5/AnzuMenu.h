#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class AHUD;
class APlayerController;
class FAnzuMedia;
class FJsonObject;

class FAnzuMenu
{
public:
    FAnzuMedia* Media = nullptr;
    TFunction<TSharedPtr<FJsonObject>()> Snapshot;
    TFunction<void(TSharedPtr<FJsonObject>)> Apply;
    TFunction<void(FName)> Action;

    int32 Quality = 0;
    int32 Upscale = 1;
    bool bDLSS = false;
    bool bShowFPS = false;
    bool bHardwareRT = false;
    float LoadingFraction = -1.f;
    FString LoadingStage, LoadingCount;
    bool bRTSupported = false;
    float Sensitivity = 1.f;
    void MouseDelta(APlayerController* PC,float& X,float& Y) const;
    void ToggleWindow();
#if !UE_BUILD_SHIPPING
    bool ReviewDisplay(int32 Phase);
#endif
    int32 Weather = 0;
    int32 AlbumMask = 0;
    float Music = .48f;
    float Voice = .85f;
    float MenuVolume = .38f;
    bool bPhoto = false;
    bool bCanInvite = false;
    bool bGuestUniform = true;
    int32 PairPose = 0;
    int32 Equipment[2]={0,0};
    bool bStanding = true;
    bool bCoast = false;
    bool bUniform = false;
    bool bAnri = false;
    FName Motion = NAME_None;
    FVector Position = FVector::ZeroVector;
    int32 Destination = INDEX_NONE;
    float PassageTime = 0.f;

    void Init(bool bShowTitle);
    bool Tick(APlayerController* PC, float Dt);
    void Draw(AHUD* HUD, float W, float H);
    bool Active() const;
    bool InTitle() const;
    FKey Key(FKey Default) const;
    void Remember();
    void TestOpen(FName Page);
#if !UE_BUILD_SHIPPING
    bool ReviewSlot(bool bRead);
#endif

private:
    struct FState;
    TSharedPtr<FState> State;
};
