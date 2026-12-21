#include "AnimeCharacterLighting.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"

namespace
{
    TWeakObjectPtr<UMaterialInterface> FaceSettings;

    float LightStreet(USpotLightComponent* Light,const FVector& Ground,const FVector& Camera,
        const UDirectionalLightComponent* Sun,bool bInside,float Dt)
    {
        if (!Light) return 0.f;
        const float Night=bInside?0.f:FMath::SmoothStep(.012f,.105f,float(Sun->GetForwardVector().Z));
        constexpr float Peak=1.48f;
        if (Night<=0.f && !Light->IsVisible()) return 0.f;
        const bool bCut=!Light->IsVisible() || FVector::DistSquared(Ground+FVector(0,0,188),Light->GetComponentLocation())>FMath::Square(350.);
        const float Blend=bCut?1.f:1.f-FMath::Exp(-5.f*Dt);
        const float Strength=FMath::Lerp(Light->Intensity,Peak*Night,Blend);
        if (Strength<.002f && Night<=0.f)
        {
            Light->SetVisibility(false);
            Light->SetIntensity(0.f);
            return 0.f;
        }
        const FVector Flat=FVector(Camera.X-Ground.X,Camera.Y-Ground.Y,0.);
        const FVector Target=Ground+FVector(0,0,188.)+Flat*(74./FMath::Max(100.,Flat.Size()));
        const FVector Position=bCut?Target:FMath::Lerp(Light->GetComponentLocation(),Target,1.-FMath::Exp(-14.*Dt));
        const FVector Beam=Ground+FVector(0,0,18.)-Position;
        Light->SetWorldLocationAndRotation(Position,Beam.Rotation());
        if (FMath::Abs(Strength-Light->Intensity)>.0003f) Light->SetIntensity(Strength);
        if (!Light->IsVisible()) Light->SetVisibility(true);
        return Strength/Peak;
    }

    FVector WriteHead(UProceduralMeshComponent* Mesh,const FTransform& Head,const FVector& Light)
    {
        const FVector Ahead=Head.TransformVectorNoScale(FVector(-1,0,0));
        const FVector Up=Head.GetUnitAxis(EAxis::Z);
        const FVector Origin=Head.GetLocation();
        const float Values[]={
            float(Ahead.X),float(Ahead.Y),float(Ahead.Z),1,
            float(Up.X),float(Up.Y),float(Up.Z),1,
            float(Light.X),float(Light.Y),float(Light.Z),1,
            float(Origin.X),float(Origin.Y),float(Origin.Z),1};
        Mesh->SetCustomPrimitiveDataFloatArray(0,MakeArrayView(Values));
        return Origin+Ahead*9.+Up*5.6;
    }
}

bool FAnimeCharacterLighting::Enabled()
{
    static const bool bOn=!FParse::Param(FCommandLine::Get(),TEXT("AnimeLegacy"));
    return bOn;
}

void FAnimeCharacterLighting::Configure(UPointLightComponent* Lamp)
{
    Lamp->SetLightingChannels(false,true,false);
    Lamp->SetIntensityUnits(ELightUnits::Candelas);
    Lamp->SetIntensity(0.f);
    Lamp->SetInverseExposureBlend(.97f);
    Lamp->SetAttenuationRadius(165.f);
    Lamp->SetSourceRadius(5.f);
    Lamp->SetCastShadows(false);
    Lamp->SetIndirectLightingIntensity(0.f);
    Lamp->SetAffectGlobalIllumination(false);
    Lamp->SetAffectReflection(false);
    Lamp->SetVolumetricScatteringIntensity(0.f);
    Lamp->SetAffectTranslucentLighting(false);
    Lamp->SetSpecularScale(0.f);
}

void FAnimeCharacterLighting::ConfigureStreet(USpotLightComponent* Light)
{
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetVisibility(false);
    Light->SetLightingChannels(true,false,false);
    Light->SetUseInverseSquaredFalloff(false);
    Light->SetIntensityUnits(ELightUnits::Unitless);
    Light->SetLightFalloffExponent(1.85f);
    Light->SetInverseExposureBlend(.97f);
    Light->SetIntensity(0.f);
    Light->SetAttenuationRadius(285.f);
    Light->SetInnerConeAngle(24.f);
    Light->SetOuterConeAngle(66.f);
    Light->SetLightColor(FLinearColor(.77f,.855f,1.f));
    Light->SetCastShadows(false);
    Light->SetIndirectLightingIntensity(0.f);
    Light->SetAffectGlobalIllumination(false);
    Light->SetAffectReflection(false);
    Light->SetVolumetricScatteringIntensity(0.f);
    Light->SetAffectTranslucentLighting(false);
    Light->SetSpecularScale(0.f);
}

void FAnimeCharacterLighting::Bind(UProceduralMeshComponent* Mesh,int32 Index)
{
    auto* Old=Mesh->GetMaterial(Index);
    if (!Old) return;
    const FName Name=Old->GetFName();
    const TCHAR* Style=nullptr;
    if (Name==TEXT("MI_0273")) Style=TEXT("Face");
    else if (Name==TEXT("MI_0277")) Style=TEXT("Mouth");
    else if (Name==TEXT("M_AnriEyes")) Style=TEXT("Eye");
    else if (Name==TEXT("MI_0271") || Name==TEXT("MI_0272") || Name==TEXT("MI_0285")) Style=TEXT("Skin");
    if (!Style) return;
    const FString Path=FString::Printf(TEXT("/Game/Anzu/Anime/MI_Anime%s.MI_Anime%s"),Style,Style);
    if (auto* NewMaterial=LoadObject<UMaterialInterface>(nullptr,*Path))
    {
        Mesh->SetMaterial(Index,NewMaterial);
        if (Name==TEXT("MI_0273")) FaceSettings=NewMaterial;
    }
}

void FAnimeCharacterLighting::Update(UPointLightComponent* Lamp,USpotLightComponent* Street,UDirectionalLightComponent* Sun,UDirectionalLightComponent* Moon,
    UProceduralMeshComponent* Body,const FTransform& Head,UProceduralMeshComponent* Guest,const FTransform& Other,
    const FVector& Camera,float Rain,bool bInside,float Dt)
{
    const float Day=FMath::SmoothStep(0.f,5000.f,Sun->Intensity);
    const float High=Day*FMath::SmoothStep(.025f,.39f,float(-Sun->GetForwardVector().Z));
    const FVector Key=FMath::Lerp(-Moon->GetForwardVector(),-Sun->GetForwardVector(),double(Day)).GetSafeNormal();
    FVector Center=WriteHead(Body,Head,Key);
    FVector Face=Head.TransformVectorNoScale(FVector(-1,0,0));
    const bool bPair=Guest && Guest->IsVisible();
    if (bPair)
    {
        Center=(Center+WriteHead(Guest,Other,Key))*.5;
        Face=(Face+Other.TransformVectorNoScale(FVector(-1,0,0))).GetSafeNormal();
    }
    static const bool bSkip=FParse::Param(FCommandLine::Get(),TEXT("AnimeNoFill"));
    if (bSkip) return;
    const FVector Ground=bPair?(Body->GetComponentLocation()+Guest->GetComponentLocation())*.5:Body->GetComponentLocation();
    const float Night=LightStreet(Street,Ground,Camera,Sun,bInside,Dt);
    const FVector ToView=(Camera-Center).GetSafeNormal();
    const FVector Aim=(Face*(bPair?.32:.76)+ToView*(bPair?.68:.24)+FVector(0,0,.115)).GetSafeNormal();
    const FVector Desired=Center+Aim*84.;
    const float KeyFacing=FMath::SmoothStep(-.12f,.68f,float(Face.Dot(Key)));
    const float DayPower=FMath::Lerp(1.73f,.99f,KeyFacing*(1.f-.8f*Rain));
    float Minimum=.55f;
    if (auto* Settings=FaceSettings.Get())
    {
        static const FHashedMaterialParameterInfo Param(TEXT("FaceMinLight"));
        Settings->GetScalarParameterValue(Param,Minimum);
    }
    const float Scale=FMath::Clamp(Minimum,0.f,1.f)/.55f;
    const float Power=Scale*FMath::Lerp(.42f+.32f*Night,FMath::Lerp(1.39f,DayPower,High),Day)
        *(bInside?.52f:1.f)*(1.f-.24f*Rain)*(bPair?1.18f:1.f);
    const FLinearColor Dusk(1.f,.71f,.53f),Noon(1.f,.94f,.884f),Dark(.61f,.713f,1.f);
    const auto NightTint=FMath::Lerp(Dark,FLinearColor(.79f,.853f,1.f),Night);
    const auto Color=FMath::Lerp(NightTint,FMath::Lerp(Dusk,Noon,High),Day);
    const bool bJump=!Lamp->IsVisible() || FVector::DistSquared(Desired,Lamp->GetComponentLocation())>FMath::Square(210.);
    const float Ease=bJump?1.f:1.f-FMath::Exp(-11.f*Dt);
    const float Follow=bJump?1.f:1.f-FMath::Exp(-28.f*Dt);
    const FVector Offset=FMath::Lerp(Lamp->GetComponentLocation(),Desired,double(Follow))-Center;
    Lamp->SetWorldLocation(Center+Offset.GetSafeNormal(UE_SMALL_NUMBER,Aim)*84.);
    const float Next=FMath::Lerp(Lamp->Intensity,Power,Ease);
    if (FMath::Abs(Next-Lamp->Intensity)>.00025f) Lamp->SetIntensity(Next);
    if (!Lamp->GetLightColor().Equals(Color,.01f)) Lamp->SetLightColor(FMath::Lerp(Lamp->GetLightColor(),Color,FMath::Max(Ease,.18f)));
    Lamp->SetVisibility(true);
}
