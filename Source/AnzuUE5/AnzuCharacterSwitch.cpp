#include "AnzuGameMode.h"
#include "AnzuVending.h"
#include "AnzuEffects.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "ProceduralMeshComponent.h"

void AAnzuWalker::SwitchCharacter()
{
    if (bSwitchPending) return;
    if (Vending) Vending->End();
    if (Pair)
    {
        LeavePair(false);
        if (Pair) { bSwitchPending=true; SwitchAge=-1.f; return; }
    }
    if (bScopeMode || (bPhoto && (SaveMode==MOVE_Falling || bRiding || Slide>=0 || ClimbAge>=0))) SwitchPhoto(false);
    bSwitchPending=true;
    SwitchAge=-1.f;
    if (Rest->Active()) Rest->Leave();
    if (bRiding) Dismount=.65f;
}

void AAnzuWalker::PrepareCharacterWalk(APlayerController* PC)
{
    auto* Motor=GetCharacterMovement();
    Motor->StopMovementImmediately();
    ConsumeMovementInputVector();
    SetLow(false);
    Motion=NAME_None;
    Zone=0;
    Reaction=-1.f;
    Rig->React(0,-1.f);
    Rig->LookAt(false,FVector::ZeroVector);
    if (Effects->bReady)
    {
        Aim(true,false,0.f);
        Effects->Hold=0.f;
        Rig->Throw(0.f,0.f);
    }
    SwitchAge=0.f;
    SwitchHeight=0.f;
    bReturning=false;
    OriginalCamera=View->GetComponentTransform();
    OriginalFOV=View->FieldOfView;
    View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    int32 W,H;
    PC->GetViewportSize(W,H);
    // Vertical framing stays the same on wide and narrow screens. Pick an
    // elevated sight line so even the top of the hair clears the bottom edge.
    constexpr float HalfAngle=22.5f;
    const float Aspect=(W>0 && H>0)?float(W)/H:16.f/9.f;
    SwitchFOV=2.f*FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HalfAngle))*Aspect));
    const FVector Start=Feet(),Focus=Start+FVector(0,0,85);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(AnzuSwitchSpace),false,this);
    const auto Walker=FCollisionShape::MakeCapsule(19.f,57.f);
    const auto Lens=FCollisionShape::MakeSphere(8.f);
    const float Azimuth=OriginalCamera.Rotator().Yaw;
    // Prefer walking towards the current camera. Try a steeper angle or a
    // nearby clear direction if furniture or walls occupy that path.
    for (float Offset:{0.f,33.f,-33.f,70.f,-70.f,112.f,-112.f,180.f})
    {
        for (float Elevation:{38.f,51.f,62.f})
        {
            const FRotator Angle(-Elevation,Azimuth+Offset,0);
            const FVector Eye=Focus-Angle.Vector()*(Elevation<45.f?292.f:230.f);
            if (GetWorld()->SweepTestByChannel(Focus,Eye,FQuat::Identity,ECC_Camera,Lens,Query)) continue;
            const FVector Axis=(Eye-Focus).GetSafeNormal2D();
            const float Distance=FVector::Dist2D(Eye,Focus)+(Elevation>55.f?36.f:16.f);
            const FVector End=Start+Axis*Distance;
            if (GetWorld()->SweepTestByChannel(Focus,Focus+Axis*Distance,FQuat::Identity,ECC_Pawn,Walker,Query)) continue;
            FHitResult Floor;
            if (!GetWorld()->LineTraceSingleByChannel(Floor,End+FVector(0,0,42),End-FVector(0,0,56),ECC_Visibility,Query)
                || Floor.ImpactNormal.Z<.65) continue;
            SwitchYaw=Angle.Yaw;
            ExitAxis=Axis;
            SwitchDistance=Distance;
            SwitchCamera=FTransform(Angle,Eye);
            SwitchDuration=Distance/182.f+.105f;
            return;
        }
    }
    const FRotator Tight(-65.f,Azimuth,0);
    SwitchYaw=Azimuth;
    ExitAxis=-FRotator(0,Azimuth,0).Vector();
    SwitchDistance=132.f;
    SwitchCamera=FTransform(Tight,Focus-Tight.Vector()*215.f);
    SwitchDuration=.80f;
}

bool AAnzuWalker::TickCharacterSwitch(APlayerController* PC,float Dt)
{
    if (Pair)
    {
        TickPair(PC,FVector2D::ZeroVector,false,Dt);
        if (!Pair)
        {
            bSwitchPending=false;
            SwitchCharacter();
        }
        return true;
    }
    if (SwitchAge<0.f)
    {
        if (ClimbAge>=0 || Slide>=0 || Changing>=0 || bRiding || GetCharacterMovement()->IsFalling()) return false;
        if (Rest->Active())
        {
            Rest->Leave();
            PlayPose(Dt,false);
            AnimateEffects(Dt);
            return true;
        }
        PrepareCharacterWalk(PC);
    }
    constexpr float Turn=.38f,Pause=.10f;
    const float Mid=Turn+SwitchDuration+Pause*.5f;
    const float Total=Mid*2.f;
    SwitchAge=FMath::Min(Total,SwitchAge+FMath::Min(Dt,.06f));
    const float Elapsed=FMath::Min(SwitchAge,Total-SwitchAge);
    const float Frame=FMath::SmoothStep(0.f,Turn,Elapsed);
    FTransform Camera;
    Camera.Blend(OriginalCamera,SwitchCamera,Frame);
    View->SetWorldLocationAndRotation(Camera.GetLocation(),Camera.GetRotation());
    View->SetFieldOfView(FMath::Lerp(OriginalFOV,SwitchFOV,Frame));

    // The capsule stays at the player's position. Change complete mesh sets
    // once, during the interval when both walks are outside the frame.
    if (!bReturning && SwitchAge>=Mid)
    {
        bReturning=true;
        if (bAnri) bAnriUniform=bUniform;
        else bAnzuUniform=bUniform;
        bAnri=!bAnri;
        bUniform=bAnri?bAnriUniform:bAnzuUniform;
        Swap(bNoShoes,bOtherNoShoes);
        Rig->SetAnri(bAnri);
        Rest->SetResident(bAnri);
        Rig->Equipped=Menu->Equipment[bAnri?1:0];
        Media->SetAnri(bAnri);
        Menu->bAnri=bAnri;
        Menu->bUniform=bUniform;
    }

    // A short acceleration ramp joins the turn to the constant-speed walk.
    const float T=FMath::Clamp(Elapsed-Turn,0.f,SwitchDuration);
    constexpr float Ramp=.21f;
    const float Rate=SwitchDistance/(SwitchDuration-.5f*Ramp);
    const float Distance=Rate*(T<Ramp?.5f*T*T/Ramp:T-.5f*Ramp);
    const float Speed=Rate*FMath::Min(T/Ramp,1.f);
    const float TravelYaw=SwitchYaw+(bReturning?180.f:0.f);
    const float Facing=Heading+FMath::FindDeltaAngleDegrees(Heading,TravelYaw)*Frame;
    FVector Point=Feet()+ExitAxis*Distance;
    FHitResult Ground;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(AnzuSwitchGround),false,this);
    if (GetWorld()->LineTraceSingleByChannel(Ground,Point+FVector(0,0,42),Point-FVector(0,0,56),ECC_Visibility,Query)
        && Ground.ImpactNormal.Z>.65)
    {
        const float Rise=Ground.ImpactPoint.Z-Point.Z+GetCharacterMovement()->CurrentFloor.GetDistanceToFloor();
        SwitchHeight=FMath::FInterpTo(SwitchHeight,Rise,Dt,22.f);
    }
    Point.Z+=SwitchHeight*FMath::SmoothStep(0.f,18.f,Distance);
    Figure->SetWorldLocationAndRotation(Point,FRotator(0,Facing,0));
    Rig->Locomotion(ExitAxis*(bReturning?-Speed:Speed),Facing,false,-1.f,Dt);
    Rig->Pose(Speed>10.f?TEXT("walk"):TEXT("idle"),Dt,bUniform,bNoShoes);
    SoundStep(Speed);
    AnimateEffects(Dt);
    if (SwitchAge>=Total)
    {
        bSwitchPending=false;
        SwitchAge=-1.f;

        if (!bPhoto && !bVisiting)
        {
            UpdateView();
            View->AttachToComponent(Boom,FAttachmentTransformRules::SnapToTargetNotIncludingScale,USpringArmComponent::SocketName);
        }
    }
    return true;
}
