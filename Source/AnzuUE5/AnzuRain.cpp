#include "AnzuGameMode.h"
#include "AnzuGraphics.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace AnzuRain
{
    static int32 CellSlot(int32 I)
    {
        const int32 N=FAnzuShower::Width;
        return (I%N+N)%N;
    }
}

void AAnzuWalker::DrawRain(float Dt)
{
    const float Strength=Climate.Rain;
    if (Strength<.018f)
    {
        if (Showers && Showers->IsVisible()) Showers->SetVisibility(false);
        return;
    }
    if (!Showers)
    {
        auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_YamateRain.M_YamateRain"));
        if (!M) return;
        Showers=NewObject<UProceduralMeshComponent>(this);
        Showers->SetMobility(EComponentMobility::Movable);
        Showers->SetCastShadow(false);
        Showers->SetCanEverAffectNavigation(false);
        Showers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Showers->SetVisibleInRayTracing(false);
        Showers->SetMaterial(0,M);
        Showers->RegisterComponent();
    }
    Showers->SetVisibility(true);
    const FVector Eye=View->GetComponentLocation();
    const FVector Across=View->GetRightVector();
    const FVector Forward=View->GetForwardVector();
    if (!RainGrid || FMath::Abs(Eye.Z-RainGrid->LastZ)>267.f)
    {
        RainGrid=MakeUnique<FAnzuShower>();
        RainGrid->LastZ=Eye.Z;
    }
    auto& G=*RainGrid;
    constexpr int32 Cell=FAnzuShower::Cell, Count=FAnzuShower::Width;
    const int32 Radius=AtmosphereQuality==0?4:AtmosphereQuality==1?5:FAnzuShower::Radius;
    const int32 Span=Radius*2+1;
    const int32 I0=FMath::FloorToInt32(Eye.X/Cell), J0=FMath::FloorToInt32(Eye.Y/Cell);
    const int32 Drops=AtmosphereQuality==0?5:AtmosphereQuality==1?8:AtmosphereQuality==2?12:
        Detail==AnzuGraphics::Cinema?23:17;
    const int32 Splashes=AtmosphereQuality==0?1:AtmosphereQuality==1?2:3;
    const int32 Quads=Span*Span*(Drops+Splashes);
    const bool Rebuild=G.Points.Num()!=4*Quads;
    G.Points.SetNumUninitialized(Quads*4);
    G.Tint.SetNumUninitialized(Quads*4);
    if (Rebuild)
    {
        G.UV.Reset(4*Quads);
        G.Triangles.Reset(6*Quads);
        for (int32 I=0;I<Quads;++I)
        {
            int32 K=I*4;
            G.Triangles.Append({K,K+1,K+2,K,K+2,K+3});
            G.UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
        }
    }
    FCollisionQueryParams Params(SCENE_QUERY_STAT(AnzuDownpour),false,this);
    const FVector Origin(double(I0)*Cell,double(J0)*Cell,G.LastZ);
    Showers->SetWorldLocation(Origin);
    int32 Vertex=0;
    auto Streak=[&](const FVector& Lower,const FVector& Upper,double Size,float Alpha)
    {
        const FVector Extent=Across*Size;
        const auto Color=FColor(210,226,255,uint8(FMath::Clamp(Alpha*255.f,0.f,255.f)));
        G.Points[Vertex]=Lower-Extent;
        G.Points[Vertex+1]=Lower+Extent;
        G.Points[Vertex+2]=Upper+Extent*.72;
        G.Points[Vertex+3]=Upper-Extent*.72;
        for (int32 I=0;I!=4;++I) G.Tint[Vertex++]=Color;
    };
    Climate.RainClock=FMath::Fmod(Climate.RainClock+Dt,1440.f);
    const float T=Climate.RainClock;
    const float Gust=FMath::Sin(.81f*T)*.046f;
    const FVector WindAxis(-.126-Gust,.037+Gust*.74,1.);
    for (int32 J=J0-Radius;J<=J0+Radius;++J)
    for (int32 I=I0-Radius;I<=I0+Radius;++I)
    {
        auto& S=G.Columns[AnzuRain::CellSlot(I)+Count*AnzuRain::CellSlot(J)];
        const FVector Mid((I+.5)*Cell,(J+.5)*Cell,G.LastZ);
        if (S.Key!=FIntPoint(I,J))
        {
            S.Key=FIntPoint(I,J);
            FHitResult Hit;
            S.bPaved=GetWorld()->LineTraceSingleByChannel(Hit,Mid+FVector(0,0,2450),Mid-FVector(0,0,1550),ECC_Visibility,Params);
            S.Top=S.bPaved?float(Hit.ImpactPoint.Z):G.LastZ-1560.f;
            S.bPaved&=Hit.ImpactNormal.Z>.8;
        }
        const float Distance=float(FVector::Dist2D(Mid,Eye));
        const float Fade=1.f-FMath::SmoothStep(FMath::Min(645.f,.6f*Cell*Radius),Cell*float(Radius),Distance);
        const float Floor=FMath::Max(-654.f,S.Top-G.LastZ);
        const float Depth=FMath::Max(1.f,638.f-Floor);
        const float Visibility=Fade*FMath::SmoothStep(1.f,188.f,Depth);
        FRandomStream Random(int32(uint32(I)*78112943u ^ uint32(J)*43828931u));
        for (int32 D=0;D<Drops;++D)
        {
            const float Phase=Random.FRand();
            const float Velocity=Random.FRandRange(731.f,1067.f);
            const float X=Random.FRandRange(-.5f,.5f)*Cell;
            const float Y=Random.FRandRange(-.5f,.5f)*Cell;
            const float Height=FMath::Frac(Phase+T*Velocity/Depth)*Depth;
            const FVector P=Mid-Origin+FVector(X,Y,638.)-WindAxis*Height;
            const float Close=FMath::SmoothStep(46.f,158.f,float((P+Origin-Eye).Dot(Forward)));
            const float Tail=Random.FRandRange(14.6f,31.4f);
            Streak(P,P+WindAxis*Tail,.218+Distance*.00068,
                Visibility*Close*Random.FRandRange(.38f,.86f)*(1.f-FMath::SmoothStep(337.f,637.f,float(P.Z))));
        }
        for (int32 D=0;D<Splashes;++D)
        {
            const float X=Random.FRandRange(-.5f,.5f)*Cell;
            const float Y=Random.FRandRange(-.5f,.5f)*Cell;
            const float U=FMath::Min(1.f,FMath::Frac(Random.FRand()+T*1.97f)*3.8f);
            const FVector P=Mid-Origin+FVector(X,Y,Floor+.35f+U*(1.f-U)*18.f);
            const float Alpha=S.bPaved && Floor> -642.f?(1.f-U)*Fade*.65f:0.f;
            Streak(P,P+FVector((D-1)*1.27,1.1,1.94-3.7*U),.235,Alpha);
        }
    }
    if (Rebuild)
        Showers->CreateMeshSection(0,G.Points,G.Triangles,{},G.UV,G.Tint,{},false);
    else
        Showers->UpdateMeshSection(0,G.Points,{},G.UV,G.Tint,{});
}
