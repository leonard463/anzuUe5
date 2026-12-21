#include "AnzuGameMode.h"
#include "AnzuRig.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

bool AAnzuWalker::FindTimePath()
{
    // Reserve enough space for the full walk before committing to any animation.
    // Sample both the floor and a swept capsule, and use a narrower arch in lanes.
    TimeGate=FAnzuTimeGate{};
    auto& G=TimeGate;
    G.bPlanned=true;
    G.OriginYaw=Heading;
    const FVector Start=Feet();
    const auto Capsule=FCollisionShape::MakeCapsule(22.f,69.f);
    FCollisionQueryParams Probe(SCENE_QUERY_STAT(AnzuTimePath),false,this);
    auto* World=GetWorld();
    for (float Reach:{254.f,196.f,138.f})
    for (float Offset:{0.f,24.f,-24.f,49.f,-49.f,77.f,-77.f,105.f,-105.f,133.f,-133.f,158.f,-158.f,180.f})
    {
        const FVector Dir=FRotator(0.,Heading+180.f+Offset,0.).Vector();
        FVector Last=Start,Middle=Start;
        bool bSafe=true;
        for (int32 Step=1;Step<=8 && bSafe;++Step)
        {
            const FVector P=Start+Dir*(Reach*Step/8.f);
            FHitResult Hit;
            const FVector Floor(P.X,P.Y,Last.Z);
            if (!World->LineTraceSingleByChannel(Hit,Floor+FVector(0,0,26.),Floor-FVector(0,0,28.),ECC_Pawn,Probe) ||
                Hit.ImpactNormal.Z<.884 || FMath::Abs(Last.Z-Hit.ImpactPoint.Z)>13.5) { bSafe=false; break; }
            const FVector Next=Hit.ImpactPoint;
            const FVector Raise(0.,0.,76.);
            bSafe=!World->SweepTestByChannel(Last+Raise,Next+Raise,FQuat::Identity,ECC_Pawn,Capsule,Probe);
            Last=Next;
            if (Step==4) Middle=Next;
        }
        if (!bSafe) continue;
        const FVector Right=FVector::CrossProduct(FVector::UpVector,Dir);
        const FVector Mid=Middle+FVector(0.,0.,102.);
        for (float Width:{84.f,65.f,44.f})
        {
            if (World->SweepTestByChannel(Mid-Right*(Width-7.),Mid+Right*(Width-7.),FQuat::Identity,
                ECC_Pawn,FCollisionShape::MakeCapsule(8.f,90.f),Probe)) continue;
            G.Direction=Dir;
            G.Distance=Reach;
            G.Location=Mid;
            G.HalfWidth=Width;
            return true;
        }
    }
    return false;
}

void AAnzuWalker::OpenTimeGate()
{
    if (!FindTimePath()) return;
    if (!GateBody)
    {
        auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_YamateTimeGate.M_YamateTimeGate"));
        if (!Mat) return;
        GateInk=UMaterialInstanceDynamic::Create(Mat,this);
        GateBody=NewObject<UProceduralMeshComponent>(this);
        GateBody->SetMobility(EComponentMobility::Movable);
        GateBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GateBody->SetCanEverAffectNavigation(false);
        GateBody->SetCastShadow(false);
        GateBody->SetVisibleInRayTracing(false);
        GateBody->SetTranslucentSortPriority(4);
        GateBody->SetMaterial(0,GateInk);
        GateBody->RegisterComponent();
        GateLight=NewObject<UPointLightComponent>(this);
        GateLight->SetMobility(EComponentMobility::Movable);
        GateLight->SetCastShadows(false);
        GateLight->SetLightColor(FLinearColor(.46f,1.f,.687f));
        GateLight->SetIntensityUnits(ELightUnits::Lumens);
        GateLight->SetSourceRadius(41.f);
        GateLight->SetAttenuationRadius(346.f);
        GateLight->SetVisibility(false);
        GateLight->RegisterComponent();
    }
    GateBody->SetWorldLocation(TimeGate.Location);
    GateBody->SetVisibility(false);
    GateInk->SetScalarParameterValue(TEXT("Dial"),float(Menu->TargetHour));
    ClearPose();
    SetLow(false);
    GetCharacterMovement()->StopMovementImmediately();
    Reaction=-1.f;
    Climate.Begin(Menu->TargetHour,Menu->TargetWeather);
    Menu->bCanMeditate=false;
    Media->Say(TEXT("pray"));
}

void AAnzuWalker::WalkTimeGate(APlayerController* PC,float Dt)
{
    auto& G=TimeGate;
    const float T=Climate.Age;
    float DX,DY;
    Menu->MouseDelta(PC,DX,DY);
    Yaw+=DX*.16f;
    Pitch=FRotator::NormalizeAxis(Pitch+DY*.16f);
    Range=FMath::Clamp(Range-PC->GetInputAnalogKeyState(EKeys::MouseWheelAxis)*34.f,55.f,1550.f);
    const float Face=float(G.Direction.Rotation().Yaw)+180.f;
    Heading=G.OriginYaw+FMath::FindDeltaAngleDegrees(G.OriginYaw,Face)*FMath::SmoothStep(0.f,.394f,T);
    const float U=FMath::Clamp((T-2.104f)/(FAnzuClimate::Enter-2.104f),0.f,1.f);
    const float V=FMath::Clamp((T-FAnzuClimate::Exit)/1.09f,0.f,1.f);
    const float Distance=G.Distance*.5f*(U*U*(2.f-U)+V*(1.f+V*(1.f-V)));
    const float Delta=FMath::Max(0.f,Distance-G.Travelled);
    G.Travelled=Distance;
    G.Speed=Delta/FMath::Max(Dt,.0001f);
    if (Delta>0.f)
    {
        // Slice movement along the walkable floor. Physics still sweeps and
        // resolves contacts if a door closes during the transition.
        FVector Offset=G.Direction*Delta;
        const FVector N=GetCharacterMovement()->CurrentFloor.HitResult.ImpactNormal;
        if (N.Z>.8) Offset.Z=-Offset.Dot(N)/N.Z;
        AddActorWorldOffset(Offset,true);
    }
    const bool Visible=T<FAnzuClimate::Enter || T>=FAnzuClimate::Exit;
    Figure->SetVisibility(Visible);
    PlayPose(Dt,false);
    AnimateEffects(Dt);
    DisplayTimeGate();
    if (T>=FAnzuClimate::End)
    {
        GateBody->SetVisibility(false);
        GateLight->SetVisibility(false);
        Figure->SetVisibility(true);
        Climate.Age=-1.f;
        Rig->PrayerTime=-1.f;
        GetCharacterMovement()->StopMovementImmediately();
        RefreshSky();
    }
}

void AAnzuWalker::DisplayTimeGate()
{
    const float T=Climate.Age;
    if (T<FAnzuClimate::Amen) return;
    auto& G=TimeGate;
    if (!G.bBlessed)
    {
        G.bBlessed=true;
        G.PrayerPoint=FMath::Lerp(Rig->JointWorld(244).GetLocation(),Rig->JointWorld(223).GetLocation(),.5);
        GateBody->SetVisibility(true);
        GateLight->SetVisibility(true);
        Media->Sound(TEXT("gearbell"));
    }
    const float Open=FMath::SmoothStep(FAnzuClimate::Amen,2.271f,T);
    const float Close=FMath::SmoothStep(5.12f,5.864f,T);
    const float Scale=FMath::Max(.006f,Open*(1.f-Close));
    const FVector Up=FVector::UpVector;
    const FVector Side=FVector::CrossProduct(Up,G.Direction);
    const FVector Source=G.PrayerPoint-G.Location;
    const FVector Center=Source*(1.f-Open)+Up*(24.f*FMath::Sin(UE_PI*Open)+17.f*Close);
    const float Power=FMath::SmoothStep(1.498f,1.716f,T)*(1.f-Close);
    GateInk->SetScalarParameterValue(TEXT("Seconds"),T);
    GateLight->SetWorldLocation(G.Location+Center-G.Direction*(26.*Open));
    GateLight->SetIntensity((bNight?670.f:26620.f)*Power*(.64f+.33f*Scale+.06f*FMath::Cos(8.2f*T)));
    TArray<FVector> P;
    TArray<FColor> Colors;
    TArray<FVector2D> UV;
    TArray<int32> Tri;
    const bool First=GateBody->GetNumSections()==0;
    constexpr int32 Seeds=104;
    P.Reserve((Seeds+3)*4);
    Colors.Reserve((Seeds+3)*4);
    auto Quad=[&](FVector Mid,FVector Right,FVector Vertical,float Kind,float A)
    {
        const int32 K=P.Num();
        P.Append({Mid-Right-Vertical,Mid+Right-Vertical,Mid+Right+Vertical,Mid-Right+Vertical});
        for (int32 J=0;J<4;++J) Colors.Emplace(255,255,255,uint8(255.f*FMath::Clamp(A,0.f,1.f)));
        if (!First) return;
        UV.Append({FVector2D(Kind,0),FVector2D(Kind+1,0),FVector2D(Kind+1,1),FVector2D(Kind,1)});
        Tri.Append({K,K+1,K+2,K,K+2,K+3});
    };
    Quad(Center,Side*(G.HalfWidth*1.21*Scale),Up*(139.*Scale),0,Power);
    Quad(-Up*100.38,Side*(G.HalfWidth*1.24*Scale),G.Direction*(67.*Scale),2,Power*.88f);
    const FVector Right=View->GetRightVector(),Vertical=View->GetUpVector();
    Quad(Center,Right*23.,Vertical*23.,4,Power*(1.f-Open));
    FRandomStream Random(7329);
    for (int32 I=0;I<Seeds;++I)
    {
        const float Theta=Random.FRandRange(0.f,UE_TWO_PI)+T*(I%2?-1.01f:1.16f);
        const float Lift=FMath::Frac(Random.FRand()+T*Random.FRandRange(.273f,.69f));
        const float Orbit=Random.FRandRange(.762f,1.113f);
        FVector A=Side*(G.HalfWidth*FMath::Cos(Theta))+Up*(108.f*FMath::Sin(Theta));
        A=A*Orbit+G.Direction*(Random.FRandRange(-24.f,24.f)+FMath::Sin(Theta*2.f+T)*13.);
        if (I%3==0) A.Z=Lift*218.-105.;
        const float Size=Random.FRandRange(1.42f,5.87f)*(I%9==0?1.76f:1.f);
        const float Flash=FMath::Sin(UE_PI*Lift);
        const FVector Location=Center+A*FMath::Max(.096f,Scale)+Up*(Close*Lift*59.);
        Quad(Location,Right*Size,Vertical*Size*1.24,4,Power*Flash);
    }
    if (First) GateBody->CreateMeshSection(0,P,Tri,{},UV,Colors,{},false);
    else GateBody->UpdateMeshSection(0,P,{},UV,Colors,{});
}
