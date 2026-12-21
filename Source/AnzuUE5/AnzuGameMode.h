#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "AnzuClimate.h"
#include "AnzuGameMode.generated.h"

class AAnzuDistrict;
class AAnzuCrane;
class AAnzuFountain;
class AAnzuGarden;
class AAnzuHorizon;
class FAnzuRig;
class FAnzuHands;
class FAnzuMedia;
class FAnzuMenu;
struct FAnzuVending;
struct FAnzuLoading;
struct FAnzuPair;
struct FStreamableHandle;
enum class EAnzuEntry : uint8 { Title, Walk, Visit, Excursion };
class FAnzuRest;
class FAnzuEffects;
class FJsonObject;
class UCameraComponent;
class USpringArmComponent;
class UProceduralMeshComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UPointLightComponent;
class USpotLightComponent;
class URectLightComponent;
class UMaterialParameterCollection;
class UMaterialInstanceDynamic;
class UExponentialHeightFogComponent;

UCLASS()
class ANZUUE5_API AAnzuGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AAnzuGameMode();
    virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
};

UCLASS()
class ANZUUE5_API AAnzuWalker : public ACharacter
{
    GENERATED_BODY()
public:
    AAnzuWalker();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class AAnzuHUD;
    friend struct FAnzuDrive;
    bool InVehicle() const;
    void TickVehicle(APlayerController* PC,float Dt);
#if !UE_BUILD_SHIPPING
    void DriveReview(int32 Step);
#endif
    void InitJourney();
    void StartLoading(EAnzuEntry Destination,TSharedPtr<FJsonObject> Data={});
    void PumpLoading();
    void ApplyTracing();
    TSharedPtr<FAnzuLoading> Loading;
    TSharedPtr<FStreamableHandle> TitleAssets;
    void RenderHUD(AHUD* HUD,float Width,float Height);
    FString Nearby() const;
    TSharedPtr<FJsonObject> Snapshot() const;
    void Restore(TSharedPtr<FJsonObject> Data);
    void Command(FName Name);
    void ClearPose();
    void SwitchPhoto(bool bOn,bool bScope=false);
    void TogglePhoto();
    void SelectPair(int32 Shot);
    void LeavePair(bool bExit);
    void ClearPair();
    void TickPair(APlayerController* PC,FVector2D Input,bool bRun,float Dt);
    FVector PairFocus() const;
    FTransform GuestHead() const;
    TSharedPtr<FAnzuPair> Pair;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Guest;
    void Fly(APlayerController* PC,FVector2D Stick,bool bRun,float Dt);
    void Shutter();
    void Visit(APlayerController* PC,float Dt);
    void Walk(APlayerController* PC,float Dt);
    void PlayPose(float Dt,bool bLow);
    void SoundStep(float Speed);
    bool JumpFromInput();
    int32 AirSteps=0;
    void SetLow(bool bOn);
    bool ByPool() const;
    void ChangeOutfit();
    void SwitchCharacter();
    bool TickCharacterSwitch(APlayerController* PC,float Dt);
    void PrepareCharacterWalk(APlayerController* PC);
    bool bAnri=false,bAnzuUniform=false,bAnriUniform=true,bOtherNoShoes=false;
    bool bSwitchPending=false,bReturning=false;
    float SwitchAge=-1.f,SwitchDuration=0.f,SwitchDistance=0.f,SwitchHeight=0.f;
    float SwitchFOV=0.f,OriginalFOV=0.f,SwitchYaw=0.f;
    FVector ExitAxis=FVector::ZeroVector;
    FTransform OriginalCamera,SwitchCamera;
    void Transit(float Dt);
    void ArriveAtStop();
    void PrepareEffects();
    void PrepareGear();
    void CarryGear(float Dt);
    void Aim(bool bToggle,bool bClick,float Dt);
    void AnimateEffects(float Dt);
    void ShowCard(bool bFortune);
    void StoryReview(int32 Step);
    void StoryReviewStep(int32 Step);
    UPROPERTY() TObjectPtr<UPointLightComponent> Fill;
    UPROPERTY() TObjectPtr<USpotLightComponent> StreetFill;
    TSharedPtr<FAnzuVending> Vending;
    void VendingReview(int32 Step);
    TSharedPtr<FAnzuRest> Rest;
    TSharedPtr<FAnzuMedia> Media;
    TSharedPtr<FAnzuMenu> Menu;
    TSharedPtr<FAnzuEffects> Effects;
    TArray<FString> OpenDoors;
    int32 Mood=0,Zone=0;
    float Reaction=-1,Slide=-1,Flip=-1,Changing=-1,Passing=-1,OrbitPitch=0;
    float Zoom=42,ShutterFade=0,Dismount=0;
    FVector SlideAxis=FVector::ZeroVector;
    FTransform PhotoStart;
    FVector2D Lean=FVector2D::ZeroVector;
    bool bScopeMode=false,bGaze=true,bGrid=false,bHiddenUI=false,bVisiting=false,bPoster=false,bCloseup=false;
    bool bLowPosture=false,bTravelled=false,bWardrobe=false,bTowerOpen=false;
    bool bCaptured=false,bForceVisit=false;
    int32 SaveMode=1;
    FVector FrozenSpeed=FVector::ZeroVector;
    void OpenDistrict(bool bCape,bool bSwitch);
    void Sky();
    void RefreshSky();
    void SetHour(double Hour);
    void AdvanceClimate(float Dt);
    void DrawRain(float Dt);
    FAnzuClimate Climate;
    FAnzuTimeGate TimeGate;
    bool FindTimePath();
    void OpenTimeGate();
    void WalkTimeGate(APlayerController* PC,float Dt);
    void DisplayTimeGate();
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> GateBody;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GateInk;
    UPROPERTY() TObjectPtr<UPointLightComponent> GateLight;
    TUniquePtr<FAnzuShower> RainGrid;
    UPROPERTY() TObjectPtr<UMaterialParameterCollection> WeatherParameters;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CloudSky;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Showers;
    void Interact();
    void Ride(bool bOn);
    bool Indoors(FVector Point) const;
    void Gait(float Dt);
    static constexpr float PigScale=.90482f*1.6f/3.f;
    static constexpr float RideHalfHeight=70.f;
    float MountAge=0,Stride=0,Incline=0,Steer=0,OldAngle=0;
    double FrameSampleStart=0.;
    int32 FrameSampleCount=0,RealtimeFPS=0;
    void SetCrane(bool bOn);
    void Climb(float Dt);
    float TubYaw=31.f,TubPitch=-22.f,TubDistance=156.f;
    void UpdateView();
    void SetDetail(int32 Choice);
    void ReviewFrame();
    int32 ReviewStep=0;
    int32 BootFrame=0;
    double BootTime=0.;
    int32 Winnings[2]={0,0};
    bool bMouseReady=false;
    FVector Feet() const;
    UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Figure;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Galaxy;
    UPROPERTY() TObjectPtr<USceneComponent> Mount;
    UPROPERTY() TObjectPtr<AAnzuDistrict> Map;
    UPROPERTY() TObjectPtr<AAnzuCrane> Cabinet;
    UPROPERTY() TObjectPtr<AAnzuFountain> Fountain;
    UPROPERTY() TObjectPtr<AAnzuGarden> Garden;
    UPROPERTY() TObjectPtr<AAnzuHorizon> Horizon;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Mist;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Gaslights;
    UPROPERTY() TArray<TObjectPtr<URectLightComponent>> Clerestory;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DeckLens;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PassageArt;
    TSharedPtr<FAnzuRig> Rig;
    TSharedPtr<FAnzuHands> Hands;
    TSharedPtr<FJsonObject> Scene,PendingStreets;
    float Yaw=-91.85f,Pitch=-6,Range=340,Heading=88.15f,Clock=0,OrbitYaw=0;
    float ClimbAge=-1;
    FVector StartClimb=FVector::ZeroVector;
    bool bUpper=false,bSeaside=false,bRiding=false,bLook=false,bMachine=false,bUniform=false,bNoShoes=false,bPhoto=false,bNight=false;

    int32 Lighting=0;
    int32 Detail=0;
    int32 SceneQuality=3,AtmosphereQuality=3,MirrorQuality=4;
    bool bDynamicShadows=true;
    float QualityNotice=0;
    FName Motion=NAME_None;
};

UCLASS()
class ANZUUE5_API AAnzuHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
