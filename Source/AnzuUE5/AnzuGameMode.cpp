#include "AnzuGameMode.h"
#include "AnzuDrive.h"
#include "AnimeCharacterLighting.h"
#include "Misc/ScopeExit.h"
#include "Materials/MaterialParameterCollection.h"
#include "AnzuVending.h"
#include "AnzuRig.h"
#include "AnzuRest.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "AnzuSurvey.h"
#include "AnzuCoast.h"
#include "AnzuQuarter.h"
#include "AnzuHands.h"
#include "AnzuDistrict.h"
#include "AnzuCrane.h"
#include "AnzuFountain.h"
#include "AnzuGarden.h"
#include "AnzuHorizon.h"
#include "AnzuHedges.h"
#include "AnzuLamps.h"
#include "AnzuHome.h"
#include "AnzuEffects.h"
#include "Components/RectLightComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Scalability.h"
#include "RenderUtils.h"
#include "HAL/IConsoleManager.h"
#include "DLSSLibrary.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "ProceduralMeshComponent.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#include "UnrealClient.h"
#include "AnzuEnvironment.inl"

namespace
{
    const FVector AnzuSpawnYard(204,-816,-84),AnzuSpawnCape(2752,253,12),AnzuSpawnGate(-4820,-815,68),AnzuSpawnBack(2600,-435,0),AnzuSpawnTower(16000,0,648);

}

AAnzuGameMode::AAnzuGameMode()
{
    DefaultPawnClass=AAnzuWalker::StaticClass();
    HUDClass=AAnzuHUD::StaticClass();
}

void AAnzuGameMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage)
{
    Super::InitGame(MapName,Options,ErrorMessage);
    GetWorld()->SpawnActor<APlayerStart>(AnzuSpawnYard+FVector(0,0,90),FRotator::ZeroRotator);
}

AAnzuWalker::AAnzuWalker()
{
    PrimaryActorTick.bCanEverTick=true;
    bUseControllerRotationYaw=false;
    bUseControllerRotationPitch=false;
    GetCapsuleComponent()->InitCapsuleSize(20.5,73.5);
    auto* Motor=GetCharacterMovement();
    Motor->JumpZVelocity=505;
    Motor->AirControl=.64f;
    Motor->MaxStepHeight=39;
    Motor->SetWalkableFloorAngle(56);
    Motor->MaxAcceleration=2190;
    Motor->BrakingDecelerationWalking=1830;
    JumpMaxCount=2;
    Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("Orbit"));
    Boom->SetupAttachment(GetRootComponent());
    Boom->SetUsingAbsoluteRotation(true);
    Boom->ProbeSize=7;
    Boom->TargetArmLength=340;
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    View->SetupAttachment(Boom,USpringArmComponent::SocketName);
    View->SetFieldOfView(84);
    auto& Grade=View->PostProcessSettings;
    Grade.bOverride_AutoExposureBias=true;
    Grade.AutoExposureBias=.02f;
    Grade.bOverride_AutoExposureSpeedUp=true;
    Grade.AutoExposureSpeedUp=3.2f;
    Grade.bOverride_AutoExposureSpeedDown=true;
    Grade.AutoExposureSpeedDown=1.9f;
    Grade.bOverride_LocalExposureHighlightContrastScale=true;
    Grade.LocalExposureHighlightContrastScale=.79f;
    Grade.bOverride_LocalExposureShadowContrastScale=true;
    Grade.LocalExposureShadowContrastScale=.80f;
    Grade.bOverride_BloomIntensity=true;
    Grade.BloomIntensity=.115f;
    Grade.bOverride_VignetteIntensity=true;
    Grade.VignetteIntensity=.165f;
    Grade.bOverride_WhiteTemp=true;
    Grade.WhiteTemp=6100.f;
    Grade.bOverride_ColorSaturation=true;
    Grade.ColorSaturation=FVector4(1.,1.,1.,.945);
    Grade.bOverride_LumenSceneLightingQuality=true;
    Grade.LumenSceneLightingQuality=2.f;
    Grade.bOverride_LumenSceneDetail=true;
    Grade.LumenSceneDetail=2.f;
    Grade.bOverride_LumenFinalGatherQuality=true;
    Grade.LumenFinalGatherQuality=2.f;
    Grade.bOverride_LumenReflectionQuality=true;
    Grade.LumenReflectionQuality=2.f;
    Grade.bOverride_LumenFrontLayerTranslucencyReflections=true;
    Grade.LumenFrontLayerTranslucencyReflections=true;
    Grade.bOverride_LumenReflectionsScreenTraces=true;
    Grade.LumenReflectionsScreenTraces=true;
    Figure=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Anzu"));
    Figure->SetupAttachment(GetRootComponent());
    Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Figure->SetRelativeLocation(FVector(0,0,-73.5));
    Mount=CreateDefaultSubobject<USceneComponent>(TEXT("Piglet"));
    Mount->SetupAttachment(GetRootComponent());
    Mount->SetRelativeScale3D(FVector(PigScale));
    Mount->SetRelativeLocation(FVector(0,0,-73.5));
}

void AAnzuWalker::BeginPlay()
{
    Super::BeginPlay();
    FParse::Value(FCommandLine::Get(),TEXT("AnzuDetail="),Detail);
    Detail=AnzuGraphics::Safe(Detail);
    auto* SkyActor=GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(SkyActor);
    SkyActor->SetRootComponent(Root);
    Root->RegisterComponent();
    Sun=NewObject<UDirectionalLightComponent>(SkyActor);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetAtmosphereSunLight(true);
    Sun->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
    Sun->SetLightSourceAngle(.72f);
    Sun->ContactShadowLengthInWS=true;
    Sun->ContactShadowLength=12.f;
    Sun->bCastCloudShadows=true;
    Sun->CloudShadowExtent=12.f;
    Sun->CloudShadowStrength=.43f;
    Sun->SetVolumetricScatteringIntensity(.78f);
    Sun->RegisterComponent();
    Moon=NewObject<UDirectionalLightComponent>(SkyActor);
    Moon->SetMobility(EComponentMobility::Movable);
    Moon->SetAtmosphereSunLight(true);
    Moon->SetAtmosphereSunLightIndex(1);
    Moon->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
    Moon->SetLightColor(FLinearColor(.458f,.587f,.873f));
    Moon->SetLightSourceAngle(1.26f);
    Moon->SetVolumetricScatteringIntensity(.58f);
    Moon->RegisterComponent();
    WeatherParameters=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/Anzu/Materials/MPC_YamateSky.MPC_YamateSky"));
    auto* Atmosphere=NewObject<USkyAtmosphereComponent>(SkyActor);
    Atmosphere->RegisterComponent();
    auto* Clouds=NewObject<UVolumetricCloudComponent>(SkyActor);
    Clouds->SetLayerBottomAltitude(1.8f);
    Clouds->SetLayerHeight(3.4f);
    Clouds->SetTracingMaxDistance(65.f);
    if (auto* SkyModel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
    {
        CloudSky=UMaterialInstanceDynamic::Create(SkyModel,this);
        Climate.BaseCover=CloudSky->K2_GetScalarParameterValue(TEXT("Cloud_GlobalCoverage"));
        Climate.BaseDensity=CloudSky->K2_GetScalarParameterValue(TEXT("Cloud_GlobalDensity"));
        Clouds->SetMaterial(CloudSky);
    }
    Clouds->RegisterComponent();
    SkyLight=NewObject<USkyLightComponent>(SkyActor);
    SkyLight->SetMobility(EComponentMobility::Movable);
    SkyLight->SetRealTimeCapture(true);
    SkyLight->bCloudAmbientOcclusion=true;
    SkyLight->CloudAmbientOcclusionStrength=.52f;
    SkyLight->RegisterComponent();
    auto* Fog=NewObject<UExponentialHeightFogComponent>(SkyActor);
    Mist=Fog;
    Fog->SetFogDensity(.011f);
    Fog->SetFogHeightFalloff(.19f);
    Fog->SetStartDistance(1800);
    Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogScatteringDistribution(.42f);
    Fog->SetVolumetricFogExtinctionScale(.48f);
    Fog->SetVolumetricFogDistance(14500.f);
    Fog->RegisterComponent();
    Sky();
    Fill=NewObject<UPointLightComponent>(this);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetLightColor(FLinearColor(1.f,.942f,.896f));
    Fill->SetIntensityUnits(ELightUnits::Lumens);
    Fill->SetIntensity(56000.f);
    Fill->SetAttenuationRadius(420);
    Fill->SetSourceRadius(72.f);
    Fill->SetCastShadows(false);
    Fill->SetVisibility(false);
    if (FAnimeCharacterLighting::Enabled()) FAnimeCharacterLighting::Configure(Fill);
    Fill->RegisterComponent();
    if (FAnimeCharacterLighting::Enabled() && !FParse::Param(FCommandLine::Get(),TEXT("NoNightWalk")))
    {
        StreetFill=NewObject<USpotLightComponent>(this,TEXT("NightWalkFill"));
        FAnimeCharacterLighting::ConfigureStreet(StreetFill);
        StreetFill->RegisterComponent();
    }
    BootFrame=FParse::Param(FCommandLine::Get(),TEXT("AnzuCheckBoot"))?1:0;
    UE_LOG(LogTemp,Display,TEXT("Anzu walker initialized"));
#if !UE_BUILD_SHIPPING
    ReviewStep=FParse::Param(FCommandLine::Get(),TEXT("AnzuReview"))?1:0;
#endif
    if (AnzuEnvironment::Enabled()) ReviewStep=1;
    InitJourney();
    if (Menu->InTitle())
    {
        GetCharacterMovement()->DisableMovement();
        StartLoading(EAnzuEntry::Title);
    }
    else
    {
        Scene=AnzuData::Read(TEXT("scene.json"));
        OpenDistrict(false,false);
    }
}

void AAnzuWalker::ApplyTracing()
{
    // Capability is independent of the current r.RayTracing.Enable switch in 5.9.
    if (!Menu->bRTSupported) return;
    static IConsoleVariable* Active=IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing.Enable"));
    const int32 Enabled=!Menu->InTitle() && Menu->bHardwareRT && Menu->UsesLumen() ? 1 : 0;
    if (Active && Active->GetInt()!=Enabled) Active->Set(Enabled,ECVF_SetByGameOverride);
}

void AAnzuWalker::SetDetail(int32 Choice)
{
    // IDs 0,1,2 retain the original High / Ultra / Cinematic quality matrices.
    Detail=AnzuGraphics::Safe(Choice);
    const auto& Preset=AnzuGraphics::Profiles[Detail];
    auto& Options=Menu->Graphics;
    const int32 Indirect=Options.Get(Detail,AnzuGraphics::GI);
    const int32 Reflections=Options.Get(Detail,AnzuGraphics::Reflection);
    const int32 Shadows=Options.Get(Detail,AnzuGraphics::Shadow);
    const int32 Textures=Options.Get(Detail,AnzuGraphics::Texture);
    SceneQuality=Options.Get(Detail,AnzuGraphics::Scenery);
    AtmosphereQuality=Options.Get(Detail,AnzuGraphics::Effects);
    MirrorQuality=Reflections;
    bDynamicShadows=Shadows>0;
    auto Level=Scalability::GetQualityLevels();
    Level.SetFromSingleQualityLevel(Preset.Base);
    Level.AntiAliasingQuality=Preset.AA;
    Level.TextureQuality=Textures;
    Level.ViewDistanceQuality=SceneQuality;
    Level.FoliageQuality=SceneQuality;
    Level.GlobalIlluminationQuality=Indirect;
    Level.ReflectionQuality=Reflections;
    Level.ShadowQuality=Shadows;
    Level.EffectsQuality=AtmosphereQuality;
    if (Detail==AnzuGraphics::Cinema) Level.PostProcessQuality=4;

    const FIntPoint Size=GEngine->GameViewport->Viewport->GetSizeXY();
    Level.ResolutionQuality=Options.Scale>0?float(Options.Scale):float(Preset.Scale);
    if (!Options.Scale && (Detail==AnzuGraphics::Integrated || Detail==AnzuGraphics::Low))
    {
        // Preserve native HUD text. Only the 3D scene is capped on high DPI desktops.
        const float Height=Detail==AnzuGraphics::Integrated?540.f:720.f;
        Level.ResolutionQuality=FMath::Min(Level.ResolutionQuality,FMath::Max(25.f,100.f*Height/FMath::Max(1,Size.Y)));
    }
    Menu->bRTSupported=IsRayTracingAllowed();
    ApplyTracing();
    Menu->bDLSS=UDLSSLibrary::IsDLSSSupported();
    if (AnzuGraphics::IsDLSS(Menu->Upscale))
    {
        constexpr UDLSSMode Modes[]={UDLSSMode::Off,UDLSSMode::Quality,UDLSSMode::Balanced,UDLSSMode::Performance,UDLSSMode::DLAA};
        bool Supported=false,Fixed=false;
        float Optimal=0,Min=0,Max=0,Sharpness=0;
        if (Menu->bDLSS) UDLSSLibrary::GetDLSSModeInformation(Modes[Menu->Upscale],FVector2D(Size),Supported,Optimal,Fixed,Min,Max,Sharpness);
        if (Supported && Optimal>0.f) Level.ResolutionQuality=Optimal;
        else Menu->Upscale=0;
    }
    if (Menu->bDLSS) UDLSSLibrary::EnableDLSS(AnzuGraphics::IsDLSS(Menu->Upscale));
    if (AnzuEnvironment::Enabled() && FParse::Param(FCommandLine::Get(),TEXT("AnzuNative"))) Level.ResolutionQuality=100.f;
    Options.ActualScale=Level.ResolutionQuality;

    auto& Grade=View->PostProcessSettings;
    Grade.bOverride_DynamicGlobalIlluminationMethod=true;
    Grade.DynamicGlobalIlluminationMethod=Indirect?EDynamicGlobalIlluminationMethod::Lumen:EDynamicGlobalIlluminationMethod::None;
    Grade.bOverride_ReflectionMethod=true;
    Grade.ReflectionMethod=Reflections>=2?EReflectionMethod::Lumen:
        Reflections==1?EReflectionMethod::ScreenSpace:EReflectionMethod::None;
    Grade.LumenSceneLightingQuality=Grade.LumenSceneDetail=Grade.LumenFinalGatherQuality=Indirect<=1?.5f:2.f;
    Grade.LumenReflectionQuality=Reflections>=2?2.f:.5f;
    Grade.LumenFrontLayerTranslucencyReflections=Reflections>=2;
    Grade.LumenReflectionsScreenTraces=Reflections>=2;
    Grade.bOverride_AmbientOcclusionIntensity=Indirect==0 && Preset.Base==0;
    Grade.AmbientOcclusionIntensity=Grade.bOverride_AmbientOcclusionIntensity?0.f:.5f;
    const int32 AA=Menu->Upscale==6?1:Menu->Upscale==5?2:4;
    if (AA==4) Level.AntiAliasingQuality=FMath::Max(2,Level.AntiAliasingQuality);
    Scalability::SetQualityLevels(Level);
    // All tier-specific overrides are written in both directions. Restoring Cinema
    // must not inherit the previous tier's VSM, sample count or texture restrictions.
    auto SetInt=[](const TCHAR* Key,int32 Value)
    {
        auto* Var=IConsoleManager::Get().FindConsoleVariable(Key);
        if (Var && Var->GetInt()!=Value) Var->Set(Value,ECVF_SetByGameOverride);
    };
    auto SetFloat=[](const TCHAR* Key,float Value)
    {
        auto* Var=IConsoleManager::Get().FindConsoleVariable(Key);
        if (Var && !FMath::IsNearlyEqual(Var->GetFloat(),Value)) Var->Set(Value,ECVF_SetByGameOverride);
    };
    SetInt(TEXT("r.AntiAliasingMethod"),AA);
    SetInt(TEXT("r.MaxAnisotropy"),Textures>=3?16:Textures==2?8:Textures==1?2:1);
    const bool bReconstruct=Menu->bDLSS && Menu->Upscale>=1 && Menu->Upscale<=3;
    const auto SampleBudget=[](bool bEnable,const TCHAR* Key,int32 Value)
    {
        if (auto* Var=IConsoleManager::Get().FindConsoleVariable(Key))
        {
            if (bEnable) { Var->Set(Value,ECVF_SetByGameOverride); }
            else if ((Var->GetFlags()&ECVF_SetByMask)==ECVF_SetByGameOverride) { Var->Unset(ECVF_SetByGameOverride); }
        }
    };
    const bool bProbe=bReconstruct && Indirect==4;
    const bool bSoft=bReconstruct && Shadows==4;
    SampleBudget(bProbe,TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),16);
    SampleBudget(bProbe,TEXT("r.Lumen.ScreenProbeGather.TracingOctahedronResolution"),5);
    SampleBudget(bSoft,TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"),8);
    SampleBudget(bSoft,TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional"),4);
    SampleBudget(bSoft,TEXT("r.VolumetricFog.GridPixelSize"),8);
    SampleBudget(bSoft,TEXT("r.VolumetricFog.HistoryMissSupersampleCount"),4);
    SetInt(TEXT("r.Shadow.Virtual.SMRT.AdaptiveRayCount"),bSoft || Shadows<2?1:0);
    SetFloat(TEXT("r.Nanite.MaxPixelsPerEdge"),SceneQuality==0?4.f:SceneQuality==1?2.6f:SceneQuality==2?1.55f:1.f);
    SetInt(TEXT("r.SkyLight.RealTimeReflectionCapture.VolumetricCloudResolutionDivider"),AtmosphereQuality<=1?4:2);
    SetInt(TEXT("r.SkyLight.RealTimeReflectionCapture.TimeSlice.SkyCloudCubeFacePerFrame"),AtmosphereQuality<=1?1:2);
    const int32 Limit=Options.Limit<0?Preset.FPS:Options.Limit;
    SetFloat(TEXT("t.MaxFPS"),float(Limit));
    if (Mist) Mist->SetVolumetricFog(AtmosphereQuality>=2 && Shadows>=2);
    if (Map) Map->SetRenderingBudget(SceneQuality,MirrorQuality);
    if (Fountain) Fountain->WaterQuality=AtmosphereQuality;
    if (Sun && SkyLight) RefreshSky();
    UE_LOG(LogTemp,Display,TEXT("Anzu graphics: quality=%d GI=%d reflection=%d shadows=%d surfaces=%d scenery=%d effects=%d AA=%d FPS=%d"),
        Detail,Indirect,Reflections,Shadows,Textures,SceneQuality,AtmosphereQuality,AA,Limit);
    UE_LOG(LogTemp,Display,TEXT("Anzu screen: supported=%d DLSS mode=%d active=%d percentage=%.2f"),
        int32(Menu->bDLSS),Menu->Upscale,int32(Menu->bDLSS && UDLSSLibrary::IsDLSSEnabled()),Level.ResolutionQuality);
}

FVector AAnzuWalker::Feet() const { return GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

void AAnzuWalker::OpenDistrict(bool bCape,bool bSwitch)
{
    if (InVehicle()) { Map->Fleet->Finish(*this); }
    if (Map && bSeaside) bTowerOpen=Map->TowerOpen();
    if (Map && !bSeaside && bSwitch) OpenDoors=Map->Opened();
    Vending.Reset();
    Rest.Reset();
    bSeaside=bCape;
    Slide=Flip=Dismount=-1;
    AirSteps=0;
    SetLow(false);
    Ride(false);
    if (Cabinet)
    {
        Winnings[0]=Cabinet->Awards[0];
        Winnings[1]=Cabinet->Awards[1];
        RemoveTickPrerequisiteActor(Cabinet);
        Hands.Reset();
        Cabinet->Destroy();
        Cabinet=nullptr;
    }
    Climate.Lamps.Reset();
    RainGrid.Reset();
    Climate.CanopyAge=1.f;
    Gaslights.Reset();
    DeckLens=nullptr;
    Clerestory.Reset();
    Galaxy=nullptr;
    if (Fountain) { Fountain->Destroy(); Fountain=nullptr; }
    if (Garden) { Garden->Destroy(); Garden=nullptr; }
    if (Horizon) { Horizon->Destroy(); Horizon=nullptr; }
    if (Map) { Map->Destroy(); }
    Map=GetWorld()->SpawnActor<AAnzuDistrict>();
    if (!bCape) Map->StreetPlan=MoveTemp(PendingStreets);
    Map->SetRenderingBudget(SceneQuality,MirrorQuality);
    Map->Assemble(bCape,Mount,Scene);
    if (!bCape && bSwitch) Map->RestoreDoors(OpenDoors);
    if (bCape) { Map->SetTowerOpen(bTowerOpen); AnzuCoast::Dress(Map,Scene); }
    Vending=MakeShared<FAnzuVending>();
    Rest=MakeShared<FAnzuRest>();
    Rest->Initialize(Map,Figure,bCape);
    Rest->SetResident(bAnri);
    PrepareEffects();
    Mount->SetVisibility(false,true);
    {
        Galaxy=NewObject<UProceduralMeshComponent>(Map);
        Galaxy->SetupAttachment(Map->GetRootComponent());
        Galaxy->SetCastShadow(false);
        Galaxy->SetVisibleInRayTracing(false);
        Galaxy->SetCanEverAffectNavigation(false);
        Galaxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Galaxy->SetTranslucentSortPriority(-100);
        TArray<FVector> Points;
        for (int32 I=0;I<8;++I)
        {
            Points.Add(FVector((I&1)?1:-1,(I&2)?1:-1,(I&4)?1:-1)*190000.);
        }
        const TArray<int32> Faces={0,1,3,0,3,2,4,7,5,4,6,7,0,4,1,1,4,5,2,3,6,6,3,7,0,2,4,4,2,6,1,5,3,5,7,3};
        Galaxy->CreateMeshSection(0,Points,Faces,TArray<FVector>(),TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        auto* SkyDome=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_IzuJune.M_IzuJune")),Map);
        SkyDome->SetScalarParameterValue(TEXT("City"),bCape?0.f:1.f);
        Galaxy->SetMaterial(0,SkyDome);
        Galaxy->SetVisibility(bNight);
        Galaxy->RegisterComponent();
    }
    if (bCape)
    {
        for (int32 I=0;I<2;++I)
        {
            auto* Lamp=NewObject<UPointLightComponent>(Map);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetWorldLocation(I==0?FVector(15340,-295,1270):FVector(16000,0,2200));
            Lamp->SetLightColor(I==0?FLinearColor(1.f,.86f,.70f):FLinearColor(.68f,.84f,1.f));
            Lamp->SetIntensityUnits(ELightUnits::Lumens);
            Lamp->SetIntensity(I==0?1930.f:560.f);
            Lamp->SetAttenuationRadius(I==0?1690.f:880.f);
            Lamp->SetSourceRadius(21.f);
            Lamp->SetCastShadows(false);
            Lamp->SetVisibility(bNight);
            Lamp->RegisterComponent();
            Gaslights.Add(Lamp);
        }
    }
    if (!bCape)
    {
        Fountain=GetWorld()->SpawnActor<AAnzuFountain>();
        Fountain->WaterQuality=AtmosphereQuality;
        Fountain->Setup(Map,Scene);
        Garden=GetWorld()->SpawnActor<AAnzuGarden>();
        Garden->Setup(Map,Scene);
        Horizon=GetWorld()->SpawnActor<AAnzuHorizon>();
        Horizon->Build(Map);
        AnzuHedges::Dress(Map,Scene);
        AnzuSurvey::Dress(Map,Scene);
        AnzuQuarter::Fill(Map);
        Vending->Setup(Map);
        auto LocalLight=[&](FVector Position,FLinearColor Color,float Power,float Radius,
                            float Source=9.f,bool bDusk=true,bool bShadows=false,float Distance=4200.f)
        {
            auto* Lamp=NewObject<UPointLightComponent>(Map);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetWorldLocation(Position);
            Lamp->SetLightColor(Color);
            Lamp->SetIntensityUnits(ELightUnits::Lumens);
            Lamp->SetIntensity(Power);
            Lamp->SetAttenuationRadius(Radius);
            Lamp->SetSourceRadius(Source);
            Lamp->SetCastShadows(bShadows);
            Lamp->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
            Lamp->SetMaxDrawDistance(Distance);
            Lamp->SetMaxDistanceFadeRange(480.f);
            Lamp->SetVolumetricScatteringIntensity(.12f);
            Lamp->SetVisibility(!bDusk || bNight);
            Lamp->RegisterComponent();
            if (bDusk) Gaslights.Add(Lamp);
            else if (Position.Y< -29700. && Map->Home) { Map->Home->Track(Lamp); }
        };
        for (const auto& P:Map->AvenueLights)
            LocalLight(P,FLinearColor(.943f,.91f,.746f),6880.f,1260.f,16.f,true,false,5330.f);
        for (const auto& P:Map->RoadLights)
            LocalLight(P,FLinearColor(.86f,.92f,1.f),7270.f,1080.f,23.f,true,false,4260.f);
        for (const FVector& P:Map->StreetLights)
        {
            LocalLight(P,FLinearColor(1.f,.741f,.457f),2560.f,637.f,13.f,true,false,2430.f);
        }
        DeckLens=UMaterialInstanceDynamic::Create(Map->MaterialAt(81),Map);
        DeckLens->SetVectorParameterValue(TEXT("Tint"),FLinearColor(1.f,.805f,.56f));
        UStaticMesh* Diffuser=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        for (const FVector& P:AnzuLamps::Deck)
        {
            auto* Lens=NewObject<UStaticMeshComponent>(Map);
            Lens->SetStaticMesh(Diffuser);
            Lens->SetMaterial(0,DeckLens);
            Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Lens->SetCastShadow(false);
            Lens->SetWorldLocation(P-FVector(0,0,39.7));
            Lens->SetWorldScale3D(FVector(.554,.554,.021));
            Lens->RegisterComponent();
            LocalLight(P-FVector(0,0,46),FLinearColor(1.f,.78f,.55f),2980.f,715.f,21.f);
        }
        for (const auto& Lamp:AnzuLamps::House)
        {
            const bool bPendant=Lamp.Lumens>760;
            const bool bCheval=Lamp.Radius==10.f && Lamp.Center.Y< -30900. && Lamp.Center.X> -6000.;
            LocalLight(Lamp.Center-FVector(bCheval?9.:0.,0,bPendant?Lamp.Radius*.62:7.),FLinearColor(1.f,.754f,.526f),
                       Lamp.Lumens,bPendant?605.f:(bCheval?267.f:205.f),Lamp.Radius*.65f,false,bPendant,2350.f);
            if (bPendant)
                LocalLight(Lamp.Center+FVector(0,0,15),FLinearColor(1.f,.816f,.652f),
                           Lamp.Lumens*.24f,494.f,76.f,false,false,1870.f);
        }
        LocalLight(FVector(-7750,-31712,-504),FLinearColor(1.f,.85f,.694f),640.f,372.f,89.f,false,false,1530.f);
        LocalLight(FVector(-6399,-31950,-474),FLinearColor(1.f,.86f,.716f),590.f,403.f,85.f,false,false,1530.f);
        for (int32 Bay=0;Bay<7;++Bay)
        {
            for (int32 Side:{-1,1})
            {
                const FVector Wall=AnzuLamps::Sconce(Bay,Side);
                LocalLight(Wall-FVector(0,17*Side,5),FLinearColor(1.f,.675f,.39f),590.f,510.f,13.f,false);
                auto* Pane=NewObject<URectLightComponent>(Map);
                Pane->SetMobility(EComponentMobility::Movable);
                Pane->SetWorldLocationAndRotation(Wall+FVector(-138.,22.*Side,61.),FVector(Bay==6?.39:0.,-Side,-.61).Rotation());
                Pane->SetSourceWidth(145.f);
                Pane->SetSourceHeight(283.f);
                Pane->SetIntensityUnits(ELightUnits::Lumens);
                Pane->SetAttenuationRadius(945.f);
                Pane->SetCastShadows(false);
                Pane->SetMaxDrawDistance(3860.f);
                Pane->SetMaxDistanceFadeRange(600.f);
                Pane->SetVolumetricScatteringIntensity(.16f);
                Pane->RegisterComponent();
                Clerestory.Add(Pane);
            }
        }
        for (int32 I=0;I<3;++I)
        {
            const double A=(I+.33)*2.*PI/3.;
            LocalLight(FVector(440.+170.*FMath::Cos(A),-1680.+170.*FMath::Sin(A),-20.),
                       FLinearColor(.69f,.86f,1.f),365.f,490.f);
        }
        Cabinet=GetWorld()->SpawnActor<AAnzuCrane>();
        Cabinet->Setup(Map);
        Cabinet->Awards[0]=Winnings[0];
        Cabinet->Awards[1]=Winnings[1];
        AddTickPrerequisiteActor(Cabinet);
        Hands=MakeShared<FAnzuHands>();
        Hands->Initialize(Map,Scene);
        Hands->Show(false,bUniform,bAnri);
    }
    if (!Rig)
    {
        Rig=MakeShared<FAnzuRig>();
        Rig->Initialize(Figure,Map,Scene);
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    GetCharacterMovement()->StopMovementImmediately();
    RefreshSky();
    const FVector Spawn=bCape?AnzuSpawnCape:(bSwitch?FVector(-4720,-815,108):AnzuSpawnYard);
    SetActorLocation(Spawn+FVector(0,0,76.5),false,nullptr,ETeleportType::TeleportPhysics);
    Yaw=bCape?19.65f:(bSwitch?180.f:-91.85f);
    Pitch=-6;
    Heading=Yaw+180;
    Range=bCape?520:340;
    Motion=NAME_None;
    UpdateView();
}

bool AAnzuWalker::Indoors(FVector Point) const
{
    return bSeaside?FVector::Dist2D(Point,AnzuSpawnTower)<245:
        ((FMath::Abs(Point.Y+1680)<732 && Point.X< -5436 && Point.X> -8149) ||
        (FMath::Abs(Point.Y+31684)<800 && FMath::Abs(Point.X+7310)<1471));
}

void AAnzuWalker::Ride(bool bOn)
{
    const auto P=Feet();
    if (bOn)
    {
        const bool bInside=Indoors(P);
        if (bInside || !GetCharacterMovement()->IsMovingOnGround()) { return; }
    }
    Motion=NAME_None;
    bRiding=bOn;
    if (Rig) Rig->Saddle(FTransform::Identity,0,0);
    MountAge=Stride=Incline=Steer=0;
    OldAngle=Yaw;
    Mount->SetRelativeScale3D(FVector(PigScale));
    JumpMaxCount=bOn?3:2;
    Dismount=0;
    OrbitPitch=0;
    bLook=false;
    OrbitYaw=0;
    Mount->SetVisibility(bOn,true);
    const float Half=bOn?RideHalfHeight:73.5f;
    GetCapsuleComponent()->SetCapsuleSize(bOn?56.f*PigScale:20.5f,Half);
    SetActorLocation(P+FVector(0,0,Half));
    Mount->SetRelativeLocation(FVector(0,0,-Half));
    Heading=Yaw+180;
}

void AAnzuWalker::SetCrane(bool bOn)
{
    bMachine=bOn;
    Lean=FVector2D::ZeroVector;
    Hands->Show(bOn,bUniform,bAnri);
    Figure->SetVisibility(!bOn);
    CarryGear(0.f);
    GetCharacterMovement()->StopMovementImmediately();
    if (bOn)
    {
        View->AttachToComponent(Map->MachineRoot(),FAttachmentTransformRules::SnapToTargetNotIncludingScale);
        const FVector Eye(-124,10.1,158);
        View->SetRelativeLocationAndRotation(Eye,(FVector(0,4.5,90)-Eye).Rotation());
        View->SetFieldOfView(94);
    }
    else
    {
        Cabinet->Drive(FVector2D::ZeroVector,false);
        View->AttachToComponent(Boom,FAttachmentTransformRules::SnapToTargetNotIncludingScale,USpringArmComponent::SocketName);
        View->SetFieldOfView(84);
    }
}

void AAnzuWalker::Interact()
{
    const FVector P=Feet();
    if (bRiding) { return; }
    if (Rest->Active()) { Rest->Use(TEXT("F"),P,Heading); return; }
    ClearPose();
    if (Map->Fleet && Changing<0.f && GetCharacterMovement()->IsMovingOnGround() && Map->Fleet->Board(*this)) { return; }
    if (GetCharacterMovement()->IsMovingOnGround() && Changing<0 && Vending->Start(P,Heading,bAnri))
    {
        GetCharacterMovement()->StopMovementImmediately();
        ConsumeMovementInputVector();
        return;
    }
    if (Cabinet)
    {
        const auto Local=Map->MachineRoot()->GetComponentTransform().InverseTransformPosition(P);
        if (FMath::Abs(Local.Y)<112 && Local.X> -216 && Local.X< -44 && FMath::Abs(Local.Z)<52)
        {
            SetCrane(true);
            return;
        }
    }
    if (!Rest->BesideFixture(P) && Map->ToggleDoor(P))
    {
        if (Map->IsGivingWay()) GetCharacterMovement()->StopMovementImmediately();
        return;
    }
    if (FVector::Dist2D(P,bSeaside?AnzuSpawnBack:AnzuSpawnGate)<312) { Passing=0; bTravelled=false; GetCharacterMovement()->StopMovementImmediately(); return; }
    if (bSeaside && FVector::Dist2D(P,AnzuSpawnTower)<290 && P.X>15900 && (Map->TowerOpen() || P.Z>1500))
    {
        bUpper=P.Z>1500;
        StartClimb=P;
        ClimbAge=0;
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Motion=TEXT("ladder");
        return;
    }
    if (Rest->Use(TEXT("F"),P,Heading))
    {
        GetCharacterMovement()->StopMovementImmediately();
        if (Rest->Activity()==TEXT("pray")) Media->Say(TEXT("pray"));
    }
}

void AAnzuWalker::Climb(float Dt)
{
    ClimbAge+=Dt;
    double Travel=FMath::Clamp(double(ClimbAge)-.52,0.,7.45);
    if (bUpper) { Travel=7.45-Travel; }
    const double U=FMath::Clamp((Travel-6.29)/1.16,0.,1.);
    Rig->ClimbOut(U);
    double Rise=FMath::SmoothStep(0.,.66,U);
    FVector Point(16113+12*Rise+81*FMath::SmoothStep(.23,.98,U),7.5*FMath::Sin(2*PI*U),648+1279*FMath::Min(1.,Travel/6.29)+65.4*Rise);
    Point=FMath::Lerp(StartClimb,Point,FMath::SmoothStep(0.,.52,double(ClimbAge)));
    if (bUpper) { Point=FMath::Lerp(Point,FVector(16018,0,650),FMath::SmoothStep(7.97,8.5,double(ClimbAge))); }
    SetActorLocation(Point+FVector(0,0,73.5));
    Heading=180;
    if (ClimbAge>=(bUpper?8.5f:7.97f))
    {
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Motion=NAME_None;
        ClimbAge=-1;
        Rig->ClimbOut(0);
    }
}

void AAnzuWalker::UpdateView()
{
    if (Rest && Rest->Activity()==TEXT("bath"))
    {
        // Aim from the open side of the tub, irrespective of where interaction started.
        Boom->SetWorldLocation(Rest->BathFocus());
        Boom->SetWorldRotation(FRotator(TubPitch,TubYaw,0));
        Boom->TargetArmLength=TubDistance;
        return;
    }
    TubYaw=31.f; TubPitch=-22.f; TubDistance=156.f;
    const float Height=bRiding?16.f:bLowPosture?17.f:33.f-(Vending?38.f*Vending->Crouch():0.f);
    Boom->SetRelativeLocation(FVector(0,0,Height)+(Rest?Rest->Offset():FVector::ZeroVector));
    Boom->SetWorldRotation(FRotator(Pitch+OrbitPitch,Yaw+OrbitYaw,0));
    Boom->TargetArmLength=Range+(bRiding?24:0);
    if (!Rest || !Rest->Active()) Figure->SetRelativeRotation(FRotator(0,Heading,0));
    if (!bRiding) Mount->SetRelativeRotation(FRotator(0,Yaw,0));
}

void AAnzuWalker::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    if (!PC || !Menu) return;
    Menu->Pad.Poll(PC,Dt,InVehicle(),bPhoto);
    ON_SCOPE_EXIT
    {
        if (!FAnimeCharacterLighting::Enabled() || !Fill) return;
        if (!Rig || !Figure || !Figure->IsVisible() || !Sun || !Moon || IsHidden())
        {
            Fill->SetVisibility(false);
            if (StreetFill) StreetFill->SetVisibility(false);
            return;
        }
        Rig->ClearStaleMotion();
        const auto Head=Rig->JointWorld(128);
        float Delta=Dt;
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("AnimeReview"))) Delta=1.f/30.f;
#endif
        auto* WalkLight=StreetFill.Get();
        if (WalkLight && InVehicle())
        {
            WalkLight->SetVisibility(false);
            WalkLight=nullptr;
        }
        FAnimeCharacterLighting::Update(Fill,WalkLight,Sun,Moon,Figure,Head,Guest,GuestHead(),
            View->GetComponentLocation(),Climate.Rain,Indoors(Head.GetLocation()),Delta);
    };
    if (AnzuEnvironment::Enabled())
    {
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("AnimeReview")))
        {
#include "AnzuPortraitReview.inl"
            return;
        }
        static const bool bCheckGate=FParse::Param(FCommandLine::Get(),TEXT("AnzuPassage"));
        if (bCheckGate)
        {
            static int32 Frame=0;
            static FString Folder;
            if (!Frame)
            {
                FParse::Value(FCommandLine::Get(),TEXT("AnzuOutput="),Folder);
                View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
                Figure->SetVisibility(false);
                View->SetFieldOfView(73);
            }
            const int32 K=Frame%204;
            if (K==95) { Passing=0.f; bTravelled=false; }
            if (Passing>=0.f) Transit(1.f/30.f);
            const FVector Target=bSeaside?FVector(2596,-442,193):FVector(-4828,-815,262);
            const FVector Eye=Target+(bSeaside?FVector(393,707,-54):FVector(788,80,-46));
            View->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
            if (K==49 || K==85 || K==108 || K==117 || K==124 || K==136 || K==145 || K==184)
                FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Portal%d.png"),Frame),true,false);
            if (++Frame==404) FPlatformMisc::RequestExit(false);
            return;
        }
        static const bool bActivities=FParse::Param(FCommandLine::Get(),TEXT("AnzuHomeMotion"));
        if (bActivities)
        {
#include "AnzuActivityViews.inl"
            return;
        }
        static const bool bCheckSeats=FParse::Param(FCommandLine::Get(),TEXT("AnzuSeats"));
        if (bCheckSeats)
        {
#include "AnzuSeating.inl"
            return;
        }
#endif
        AnzuEnvironment::Frame(View,Figure,Detail,Menu->Upscale,[this](int32 Preset)
        {
#if WITH_EDITOR
            Menu->TestOpen(TEXT("Walk"));
            if (Preset==6)
            {
                Menu->bCanMeditate=true;
                Menu->SkyName=TEXT("晴天");
                Menu->ClockHour=14.6f;
                Menu->TargetHour=18;
                Menu->TestOpen(TEXT("Meditation"));
            }
#endif
            Menu->Weather=Lighting=Preset>=6?0:Preset;
            Sky();
        });
        DrawRain(Dt);
        if (Figure->IsVisible())
        {
            const double Distance=FVector::Dist(GetActorLocation(),View->GetComponentLocation());
            Rig->ViewScale(Distance,Detail==2 && (Distance<190. || Menu->Upscale==4));
            PlayPose(Dt,false);
        }
#if !UE_BUILD_SHIPPING
        static const bool bLampCheck=FParse::Param(FCommandLine::Get(),TEXT("AnzuLampCheck"));
        if (bLampCheck)
        {
            static int32 Step=0;
            ++Step;
            if (Step==1)
            {
                SetActorLocation(FVector(-7730,-31681,-569));
                Heading=-90;
                Figure->SetVisibility(true);
            }
            const int32 Frame=(Step-1)%60;
            if (Step<=120)
            {
                Aim(Frame==6,Frame==19,1.f/30.f);
                AnimateEffects(1.f/30.f);
                if (Frame==18 || Frame==19 || Frame==36 || Frame==58)
                    UE_LOG(LogTemp,Display,TEXT("AnzuLamp test step=%d held=%d target=%d night=%d inFlight=%d"),Step,int32(Effects->bReady),Effects->Goal,int32(bNight),int32(Effects->Swing>=0));
            }
        }
#endif
        return;
    }
    if (Rig)
    {
        const double Distance=FVector::Dist(GetActorLocation(),View->GetComponentLocation());
        Rig->ViewScale(Distance,bPhoto || bVisiting || (Detail==2 && (Distance<190. || Menu->Upscale==4)));
    }
    if (Loading || (Menu->InTitle() && !BootFrame && !ReviewStep))
    {
        Media->Mix(false,Menu->Music,Menu->Voice,Menu->MenuVolume,Dt);
        if (Loading) PumpLoading();
        else Menu->Tick(PC,Dt);
        return;
    }
    if (Menu->bShowFPS)
    {
        const double Now=FPlatformTime::Seconds();
        if (FrameSampleStart==0.) { FrameSampleStart=Now; }
        else { ++FrameSampleCount; }
        const double Seconds=Now-FrameSampleStart;
        if (Seconds>=.33)
        {
            RealtimeFPS=FMath::RoundToInt32(FrameSampleCount/Seconds);
            FrameSampleStart=Now;
            FrameSampleCount=0;
        }
    }
    else { FrameSampleStart=0.; FrameSampleCount=RealtimeFPS=0; }
    if (!bMouseReady && PC->PlayerInput)
    {
        if (!Menu->Active()) { PC->SetInputMode(FInputModeGameOnly()); PC->SetShowMouseCursor(false); }
        bMouseReady=true;
    }
    if (BootFrame==1) Menu->TestOpen(TEXT("Title"));
    if (BootFrame==25) Menu->TestOpen(TEXT("Walk"));
    if (BootFrame>0 && ++BootFrame==121) { BootTime=FPlatformTime::Seconds(); }
    if (BootFrame==361)
    {
        const auto Size=GEngine->GameViewport->Viewport->GetSizeXY();
        const double Elapsed=FPlatformTime::Seconds()-BootTime;
        FString Result=FString::Printf(TEXT("Ground=%d Input=%d Sections=%d Cabinet=%d Fountain=%d Garden=%d Feet=%s Frames=240 Seconds=%.3f FPS=%.1f View=%dx%d UI=%d Sounds=%d DLSSMode=%d DLSSActive=%d RenderPct=%.2f"),
            int32(GetCharacterMovement()->IsMovingOnGround()),int32(bMouseReady),Figure->GetNumSections(),
            int32(Map->MachineRoot()!=nullptr),int32(Fountain!=nullptr),int32(Garden!=nullptr),*Feet().ToString(),
            Elapsed,240./Elapsed,Size.X,Size.Y,int32(Media->Image(TEXT("title_bg_1_base")) && Media->Image(TEXT("wish0")) && Media->Image(TEXT("cg0")) && Media->Font()),Media->SoundCount(),
            Menu->Upscale,int32(Menu->bDLSS && UDLSSLibrary::IsDLSSEnabled()),Scalability::GetQualityLevels().ResolutionQuality);
        FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("AnzuBoot.txt")));
        FPlatformMisc::RequestExit(false);
        return;
    }
#if !UE_BUILD_SHIPPING
    if (ReviewStep>0 && FParse::Param(FCommandLine::Get(),TEXT("AnzuDriveReview")))
    {
        DriveReview(ReviewStep++);
        return;
    }
    if (ReviewStep>0 && FParse::Param(FCommandLine::Get(),TEXT("AnzuVendingReview"))) Dt=1.f/30.f;
#endif
    if (ReviewStep>0) { ReviewFrame(); }
    if (!ReviewStep && !BootFrame) AdvanceClimate(Dt);
    Walk(PC,Dt);
    if (Map && Map->Home && Rig && Rest && !Loading && !Menu->InTitle() && !Menu->Active())
    {
        Map->Home->Water(Dt,Feet(),GetVelocity(),View->GetRightVector(),
                         Rest->Activity()==TEXT("bath"),Rest->ShowerRunning(),*Rig,Climate.Fabric);
    }
    if (!Loading && !Menu->InTitle()) DrawRain(Dt);
    if (Map && !bSeaside && !Menu->InTitle())
        Map->ReflectRoom(View->GetComponentLocation(),View->GetComponentRotation(),View->FieldOfView,Dt);
    if (Menu->InTitle() && !BootFrame && !ReviewStep)
    {
        GetWorld()->GetGameViewport()->bDisableWorldRendering=true;
        ApplyTracing();
    }
}

void AAnzuWalker::ReviewFrame()
{
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(),TEXT("AnzuVendingReview")))
    {
        VendingReview(ReviewStep++-1);
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("AnzuControls")))
    {
        StoryReview(ReviewStep++-1);
        return;
    }
#if WITH_EDITOR
    if (ReviewStep==12 || ReviewStep==358 || ReviewStep==465 || ReviewStep==1740)
    {
        FAssetCompilingManager::Get().FinishAllCompilation();
    }
#endif
    const int32 Step=ReviewStep++;
    auto Capture=[&](const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("Anzu review %s at %s, on ground=%d, speed=%.1f"),Name,*Feet().ToString(),int32(GetCharacterMovement()->IsMovingOnGround()),GetVelocity().Size());
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Review")/(FString(Name)+TEXT(".png")),true,false);
    };
    switch (Step)
    {
        case 100: Capture(TEXT("Yamate")); break;
        case 111: bUniform=true; Yaw+=180; Range=212; break;
        case 162: Capture(TEXT("Uniform")); break;
        case 171: Yaw-=180; Range=360; Ride(true); break;
        case 210: Capture(TEXT("Ride")); break;
        case 223: Ride(false); SetCrane(true); break;
        case 263: Capture(TEXT("Crane")); break;
        case 266: Cabinet->Drive(FVector2D::ZeroVector,true); break;
        case 310: Capture(TEXT("Lower")); break;
        case 340: SetCrane(false); OpenDistrict(true,true); break;
        case 424: Capture(TEXT("Cape")); break;
        case 432: OpenDistrict(false,true); break;
        case 500: Capture(TEXT("Return")); break;
        case 1096: Map->ReviewDoors(true); break;
        case 1235: Map->ReviewDoors(false); break;
        default: break;
    }
    if (Step>=518)
    {
        struct FShot { const TCHAR* Name; bool CapeArea; FVector Eye,Aim; float VerticalFOV; int32 Preset; };
        static const FShot Shots[]={
            {TEXT("Plaza"),false,{-27,2.64,6.54},{-9,1.04,4.3},53,0},
            {TEXT("Street"),false,{-54.8,.87,-6.8625},{-55,1,-39.8625},59,0},
            {TEXT("Facade"),false,{-55.3,1.16,-20.8625},{-60,1.67,-24.8625},63,0},
            {TEXT("Church"),false,{-12.3,.744,-26.1},{-17.9,10.264,-55.9},49,0},
            {TEXT("Garden"),false,{-21.26,.524,-26.15},{-25.91,1.294,-31.95},55,0},
            {TEXT("Villa"),false,{-290.73,-6.24,-73.7825},{-296.403,-6.164,-69.6525},42,0},
            {TEXT("Foyer"),false,{-321.3984,-4.9,-63.6833},{-318.1168,-5.14,-63.9857},58,0},
            {TEXT("Twins"),false,{-322.9776,-.61,-73.6177},{-320.74992,-.82,-66.2593},56,0},
            {TEXT("SideChapel"),false,{-7.38,3.03,-55.96},{-11.1,5.1,-61.4},58,0},
            {TEXT("Outlook"),false,{-5.98,1.53,-1.1},{-2.18,2.02,4.35},61,0},
            {TEXT("Doorway"),false,{-299.8,-4.63,-70.5},{-309,-2.34,-70.86},56,0},
            {TEXT("Parterre"),false,{-336.8,-4.94,-70.4},{-336.8,-5.73,-84.2},47,0},
            {TEXT("Post"),false,{-294.4,-6.23,-17.86},{-280.7,-5.43,-17.86},52,0},
            {TEXT("Bridge"),false,{1.16,2.08,1.35},{620,58,0},46,0},
            {TEXT("BridgeTower"),false,{461,78,95},{620,86,230},53,0},
            {TEXT("District"),false,{-81,53,59},{-43,0,-21},58,1},
            {TEXT("Quarter"),false,{-114.8,13.2,-73.6},{-179.6,1.9,-61},50,0},
            {TEXT("Parking"),false,{-54.95,1.49,12.6},{-70.2,.06,27.4},53,0},
            {TEXT("Grove"),false,{-119.5,.66,-75.55},{-143.,2.15,-76.6},59,0},
            {TEXT("Bluff"),false,{-126,.5,-55.4},{-135,.085,-52.2},54,0},
            {TEXT("Yamashita"),false,{45,24,58},{161,17,458},35,0},
            {TEXT("Pier"),false,{50,31,242},{123,27,465},43,1},
            {TEXT("Honmoku"),false,{205,57,-134},{316,15,-344},41,0},
            {TEXT("Lane"),false,{-119.8,.63,-55.6},{-157.4,1.9,-55.4},58,0},
            {TEXT("Quay"),false,{278,68,226},{356,5,376},56,0},
            {TEXT("BayEvening"),false,{175,62,32},{620,53,205},49,3},
            {TEXT("Night"),false,{-27,2.64,6.54},{-9,1.04,4.3},53,3},
            {TEXT("Ocean"),true,{-7,67,182},{-53,-12,112},64,0},
            {TEXT("Coast"),true,{-46,1,194},{0,-2,153},57,0},
            {TEXT("Ridge"),true,{2.27,21.05,160},{53,5,145},64,0},
            {TEXT("Rock"),true,{-41,-6,127},{-14,-13,132},51,0},
            {TEXT("Tawara"),true,{-32,-6,161},{-17,-7,151},50,0},
            {TEXT("Narcissus"),true,{-3.8,6.6,143},{0,12,160},68,0},
            {TEXT("Lantern"),true,{-3.6,22.15,155.8},{0,22.1,160},53,0},
            {TEXT("Sunset"),true,{-2.7,5.62,141},{5.24,15.3,160},69,2},
            {TEXT("Galaxy"),true,{-2.7,5.62,141},{5.24,15.3,160},69,3}
        };
        constexpr int32 FramesPerShot=72;
        // Let the previous lighting history fade out at both day/night transitions.
        int32 LocalStep=Step-518;
        int32 Index=0,Duration=FramesPerShot;
        while (Index<int32(UE_ARRAY_COUNT(Shots)))
        {
            Duration=Shots[Index].Preset==3?210:FramesPerShot;
            if (LocalStep<Duration) { break; }
            LocalStep-=Duration;
            ++Index;
        }
        if (Index>=int32(UE_ARRAY_COUNT(Shots)))
        {
            StoryReview(LocalStep);
            return;
        }
        auto& Shot=Shots[Index];
        if (LocalStep==0)
        {
            if (Shot.CapeArea!=bSeaside) { OpenDistrict(Shot.CapeArea,false); }
            if (Lighting!=Shot.Preset) { Lighting=Shot.Preset; Sky(); }
            auto ToUE=[](FVector V){return FVector(V.Z,V.X,V.Y)*100.;};
            Figure->SetVisibility(false);
            View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
            View->SetWorldLocationAndRotation(ToUE(Shot.Eye),ToUE(Shot.Aim-Shot.Eye).Rotation());
            View->SetFieldOfView(2.f*FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(.5f*Shot.VerticalFOV))*16.f/9.f)));
        }
        if (LocalStep==Duration-5) { Capture(Shot.Name); }
    }
#endif
}


void AAnzuHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Walker=Cast<AAnzuWalker>(GetOwningPawn());
    if (AnzuEnvironment::Enabled() && !FParse::Param(FCommandLine::Get(),TEXT("AnzuPassage")) &&
        (!Walker || !Walker->Menu || !Walker->Menu->Active())) return;
    if (Walker && Canvas && Walker->Menu) Walker->RenderHUD(this,Canvas->SizeX,Canvas->SizeY);
}
