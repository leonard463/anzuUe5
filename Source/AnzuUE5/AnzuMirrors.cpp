#include "AnzuDistrict.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
    struct FRoomMirror
    {
        double X,Height,Depth,Width,Tall,Across,ToGarden;
        FVector Center() const { return FVector(X*112.-7086.25,-30900.-Depth*112.,Height*100.-645.); }
        FVector Normal() const { return FVector(Across,-ToGarden,0); }
    };

    // Dining overmantel, stair console, washstand and entrance dressing mirror.
    // The residence has 1.12 horizontal scale, but the vertical scale is 1.
    constexpr FRoomMirror Mirrors[]={
        {-9.208,1.641,9.99,1.630,.564,1.,0.},
        { 6.700,1.711,2.640,.749,1.077,0.,1.},
        {-14.687,6.056,.975,.575,.711,1.,0.},
        {10.324,1.122,1.021,.887,1.868,-1.,0.}
    };
}

void AAnzuDistrict::ReflectRoom(FVector Eye,FRotator View,double HorizontalFOV,float Dt)
{
    if (MirrorQuality==0) return;
    const bool bBudget=MirrorQuality==1;
    int32 Found=INDEX_NONE;
    double Best=bBudget?540.:1175.;
    if (Eye.Y< -29800. && Eye.Y> -33600.)
    {
        for (int32 I=0;I<UE_ARRAY_COUNT(Mirrors);++I)
        {
            const auto& M=Mirrors[I];
            const FVector D=Eye-M.Center();
            const double Distance=D.Length();
            if (D.Dot(M.Normal())<5. || Distance>=Best || FMath::Abs(D.Z)>255.) continue;
            const double Angle=FMath::DegreesToRadians(HorizontalFOV*.5+9.)+
                FMath::Atan2(FMath::Max(M.Width*56.,M.Tall*50.),Distance);
            if (-D.Dot(View.Vector())<Distance*FMath::Cos(Angle)) continue;
            FHitResult Hit;
            // A wall or a closed door between rooms must suppress off-screen captures.
            FCollisionQueryParams Sight(SCENE_QUERY_STAT(AnzuMirrorSight),false,UGameplayStatics::GetPlayerPawn(this,0));
            if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,M.Center()+M.Normal()*2.,ECC_Visibility,Sight)
                && Hit.Distance<Distance-12.) continue;
            Best=Distance;
            Found=I;
        }
    }
    if (Found==INDEX_NONE)
    {
        if (CurrentMirror!=INDEX_NONE) MirrorSurface->SetVisibility(false);
        CurrentMirror=INDEX_NONE;
        return;
    }
    if (!ReflectionView)
    {
        auto* Buffer=NewObject<UTextureRenderTarget2D>(this);
        Buffer->ClearColor=FLinearColor::Black;
        Buffer->InitCustomFormat(768,512,PF_FloatRGBA,true);
        Buffer->UpdateResourceImmediate(true);
        MirrorSurface=NewObject<UProceduralMeshComponent>(this);
        MirrorSurface->SetupAttachment(GetRootComponent());
        MirrorSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MirrorSurface->SetCastShadow(false);
        MirrorSurface->SetCanEverAffectNavigation(false);
        MirrorSurface->SetVisibleInRayTracing(false);
        MirrorSurface->RegisterComponent();
        auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_HouseReflection.M_HouseReflection"));
        auto* Instance=UMaterialInstanceDynamic::Create(Material,this);
        Instance->SetTextureParameterValue(TEXT("ReflectedRoom"),Buffer);
        MirrorSurface->SetMaterial(0,Instance);

        ReflectionView=NewObject<USceneCaptureComponent2D>(this);
        ReflectionView->SetupAttachment(GetRootComponent());
        ReflectionView->bCaptureEveryFrame=false;
        ReflectionView->bCaptureOnMovement=false;
        ReflectionView->bAlwaysPersistRenderingState=true;
        ReflectionView->bUseRayTracingIfEnabled=false;
        ReflectionView->bUseCustomProjectionMatrix=true;
        ReflectionView->FOVAngle=155.f;
        ReflectionView->LODDistanceFactor=1.25f;
        ReflectionView->CaptureSource=SCS_SceneColorHDRNoAlpha;
        auto& Grade=ReflectionView->PostProcessSettings;
        Grade.bOverride_DynamicGlobalIlluminationMethod=true;
        Grade.DynamicGlobalIlluminationMethod=EDynamicGlobalIlluminationMethod::Lumen;
        Grade.bOverride_LumenSurfaceCacheResolution=true;
        Grade.LumenSurfaceCacheResolution=.5f;
        Grade.bOverride_LumenFinalGatherQuality=true;
        Grade.LumenFinalGatherQuality=1.f;
        Grade.bOverride_AutoExposureMethod=true;
        Grade.AutoExposureMethod=AEM_Manual;
        Grade.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Grade.AutoExposureApplyPhysicalCameraExposure=false;
        Grade.bOverride_AutoExposureBias=true;
        Grade.AutoExposureBias=0.f;
        ReflectionView->ShowFlags.SetEyeAdaptation(false);
        ReflectionView->ShowFlags.SetGlobalIllumination(true);
        ReflectionView->ShowFlags.SetLumenGlobalIllumination(true);
        ReflectionView->ShowFlags.SetTranslucency(true);
        ReflectionView->TextureTarget=Buffer;
        ReflectionView->ShowFlags.SetMotionBlur(false);
        ReflectionView->ShowFlags.SetScreenSpaceReflections(false);
        ReflectionView->ShowFlags.SetTemporalAA(false);
        ReflectionView->ShowFlags.SetDynamicShadows(true);
        ReflectionView->ShowFlags.SetVolumetricFog(false);
        ReflectionView->HideComponent(MirrorSurface);
        ReflectionView->RegisterComponent();
    }
    MirrorAge+=Dt;
    if (CurrentMirror==Found && MirrorAge<(bBudget?1./10.:Best>420.?1./20.:1./50.)) return;
    MirrorAge=0.;
    const auto& M=Mirrors[Found];
    const FVector N=M.Normal(),C=M.Center(),Up=FVector::UpVector,Side=Up.Cross(N);
    const double W=M.Width*56.,H=M.Tall*50.;
    if (CurrentMirror!=Found)
    {
        const bool bPortrait=M.Tall>1.5;
        // The recessed wardrobe has no direct view of the sky from behind
        // the glass. Calibrate only its receiver, leaving open rooms alone.
        if (auto* Surface=Cast<UMaterialInstanceDynamic>(MirrorSurface->GetMaterial(0)))
            Surface->SetScalarParameterValue(TEXT("GlassGain"),bPortrait?4.85f:1.f);
        auto* Target=ReflectionView->TextureTarget.Get();
        const int32 Width=(bPortrait?544:768)/(bBudget?2:1),Height=(bPortrait?1024:512)/(bBudget?2:1);
        ReflectionView->PostProcessSettings.DynamicGlobalIlluminationMethod=bBudget?EDynamicGlobalIlluminationMethod::None:EDynamicGlobalIlluminationMethod::Lumen;
        ReflectionView->ShowFlags.SetLumenGlobalIllumination(!bBudget);
        ReflectionView->ShowFlags.SetDynamicShadows(!bBudget);
        if (Target->SizeX!=Width || Target->SizeY!=Height) { Target->ResizeTarget(Width,Height); }
        ReflectionView->bCameraCutThisFrame=true;
        CurrentMirror=Found;
        MirrorSurface->SetWorldLocation(C);
        MirrorSurface->CreateMeshSection(0,
            {-Side*W+Up*H,Side*W+Up*H,Side*W-Up*H,-Side*W-Up*H},
            {0,1,2,0,2,3},{N,N,N,N},{{0,0},{1,0},{1,1},{0,1}},
            TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        MirrorSurface->SetVisibility(true);
    }
    // Reflect the eye, not its yaw. Project through the four edges of the
    // physical frame. The near plane rejects the entire wall behind the glass.
    const double Distance=(Eye-C).Dot(N);
    const FVector VirtualEye=Eye-2.*Distance*N;
    FMatrix P=FMatrix::Identity;
    P.M[0][0]=Distance/W;
    P.M[1][1]=Distance/H;
    P.M[2][0]=(Eye-C).Dot(Side)/W;
    P.M[2][1]=(Eye-C).Dot(Up)/H;
    P.M[2][2]=0.;
    P.M[2][3]=1.;
    P.M[3][2]=Distance+.35;
    P.M[3][3]=0.;
    ReflectionView->SetWorldLocationAndRotation(VirtualEye,N.Rotation());
    ReflectionView->CustomProjectionMatrix=P;
    ReflectionView->CaptureScene();
}
