#include "AnzuGameMode.h"
#include "AnzuVending.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "AnzuHands.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "AnzuCrane.h"
#include "AnzuDistrict.h"
#include "AnzuFountain.h"
#include "AnzuHome.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "ProceduralMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

#include "AnzuEffects.h"
#include "Components/PointLightComponent.h"

bool AAnzuWalker::ByPool() const
{
    return !bSeaside && FMath::Abs(FVector::Dist2D(Feet(),FVector(440,-1680,-86.6))-360)<120 && FMath::Abs(Feet().Z+86.6)<125;
}

void AAnzuWalker::SetLow(bool bOn)
{
    if (bLowPosture==bOn || bRiding) return;
    bLowPosture=bOn;
    const auto P=Feet();
    const float Half=bOn?48.f:73.5f;
    GetCapsuleComponent()->SetCapsuleHalfHeight(Half);
    SetActorLocation(P+FVector(0,0,Half));
}

bool AAnzuWalker::JumpFromInput()
{
    auto* Motor=GetCharacterMovement();
    const bool bGround=Motor->IsMovingOnGround();
    if (bRiding && (MountAge<.64f || Dismount>0)) return false;
    if (!bGround && (!Motor->IsFalling() || AirSteps>=JumpMaxCount-1)) return false;
    ClearPose();
    SetLow(false);
    const bool bSliding=Slide>=0.f;
    if (bSliding) { Motor->Velocity=SlideAxis*755.; Slide=-1.f; }
    AirSteps=bGround?0:AirSteps+1;
    Motor->SetMovementMode(MOVE_Falling);
    Motor->Velocity.Z=bSliding?573.f:bGround?505.f:535.f;
    if (!bGround && !bRiding)
    {
        const FVector Forward=FRotator(0,Heading+180.f,0).Vector();
        const double Speed=FMath::Clamp(Motor->Velocity.Size2D()+75.,315.,675.);
        Motor->Velocity.X=Forward.X*Speed;
        Motor->Velocity.Y=Forward.Y*Speed;
        Flip=0.f;
        Media->Say(TEXT("double"));
    }
    Motor->UpdateComponentVelocity();
    return true;
}

static EAnzuFloor AnzuContactFloor(const AActor& Walker,FVector P,bool bInterior,FVector* Contact=nullptr)
{
    EAnzuFloor Floor=bInterior?EAnzuFloor::Boards:EAnzuFloor::Paving;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AnzuStepFloor),true,&Walker);
    Query.bReturnFaceIndex=true;
    FHitResult Hit;
    // One short ray per contact. Adjacent triangles in the same street mesh
    // carry different materials, so neither a volume nor the actor name suffices.
    if (Walker.GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,11),P-FVector(0,0,55),ECC_Visibility,Query))
    {
        if (Contact) *Contact=Hit.ImpactPoint;
        if (const auto* Component=Hit.GetComponent())
        {
            int32 Section=INDEX_NONE;
            const auto* Mat=Hit.FaceIndex==INDEX_NONE?nullptr:Component->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex,Section);
            const FString Name=Mat?Mat->GetName():FString();
            if (Component->ComponentHasTag(TEXT("AnzuTurf")) || Name.StartsWith(TEXT("MI_Bluff_Moss")) ||
                Name.StartsWith(TEXT("MI_Bluff_Bank")) || Name.StartsWith(TEXT("MI_Bluff_Understory")) ||
                Name.StartsWith(TEXT("MI_Bluff_BluffGrass")) || Name.StartsWith(TEXT("MI_0103")) ||
                Name.StartsWith(TEXT("MI_0104")) || Name.StartsWith(TEXT("MI_0175")))
                Floor=EAnzuFloor::Grass;
            else if (Component->ComponentHasTag(TEXT("AnzuTile")) || Name.StartsWith(TEXT("MI_0089")) || Name.StartsWith(TEXT("MI_0098")))
                Floor=EAnzuFloor::Paving;
            else if (Name.StartsWith(TEXT("MI_0142"))) Floor=EAnzuFloor::Boards;
        }
    }
    return Floor;
}

void AAnzuWalker::SoundStep(float Speed)
{
    const int32 Side=Rig->HeelStrike();
    if (Side==INDEX_NONE || !Media) return;
    const FVector P=Rig->JointWorld(Side==0?7:11).GetLocation();
    const bool bInterior=Indoors(P);
    FVector Contact(P.X,P.Y,Feet().Z);
    const EAnzuFloor Floor=AnzuContactFloor(*this,P,bInterior,&Contact);
    float Depth=0.f;
    if (!Climate.Crossing())
    {
        // Resolve at the supporting surface, not the ankle or the capsule centre.
        if (Map && Map->Home) Depth=Map->Home->WaterDepthAt(Contact);
        if (Depth<=0.f && Fountain) Depth=Fountain->WaterDepthAt(Contact);
        // Mean sea levels in AnzuCoast and AnzuHorizon, converted to world cm.
        const double Tide=(bSeaside?-1931.:-1050.)-Contact.Z;
        if (!bInterior && Tide>0. && Tide<120.) Depth=float(Tide);
    }
    const float Wet=Climate.bOutside && !bInterior?FMath::Max(Climate.Rain,.56f*Climate.Ground):0.f;
    Media->Footstep(Side,Speed,bUniform,bNoShoes,Floor,Wet,Depth);
}

void AAnzuWalker::PlayPose(float Dt,bool bLow)
{
    auto* Motor=GetCharacterMovement();
    const float Speed=GetVelocity().Size2D();
    Rig->PrayerTime=Climate.Age;
    const FVector GaitVelocity=Climate.Crossing()?TimeGate.Direction*TimeGate.Speed:GetVelocity();
    Rig->Equipped=Climate.Crossing() || Rest->Working()?0:Menu->Equipment[bAnri?1:0];
    Rig->Yielding=Map->IsGivingWay();
    Rig->Locomotion(bPhoto?FrozenSpeed:GaitVelocity,Heading,Motor->IsFalling() || (bPhoto && SaveMode==MOVE_Falling),Flip,bPhoto?0.f:Dt);
    Rig->LookAt(!Vending->Active() && bPhoto && !bScopeMode && bGaze,View->GetComponentLocation());
    Rig->React(Zone,Reaction);
    if (Rest->Tick(Dt,bPhoto,bUniform,bNoShoes,*Rig,Heading))
    {
        if (Rest->TakeToast()) Media->Say(TEXT("toast"));
        if (Rest->bNightRequest)
        {
            Rest->bNightRequest=false;
            SetHour(22.);
        }
        UpdateView();
        return;
    }
    if (Rest->bNightRequest)
    {
        Rest->bNightRequest=false;
        SetHour(22.);
    }
    FName Act=Climate.Crossing()?(TimeGate.Speed>8.f?FName(TEXT("walk")):FName(TEXT("idle"))):Motion;
    if (ClimbAge>=0) Act=TEXT("ladder");
    else if (bRiding) Act=TEXT("sit");
    else if (Flip>=0) Act=TEXT("flip");
    else if (Slide>=0) Act=TEXT("slide");
    else if (Motor->IsFalling() || (bPhoto && SaveMode==MOVE_Falling)) Act=TEXT("jump");
    else if (Act.IsNone()) Act=bLow?(Speed>20?TEXT("crawl"):TEXT("crouch")):(Speed>390?TEXT("run"):Speed>14?TEXT("walk"):TEXT("idle"));
    if (!bRiding) { Figure->SetRelativeLocation(FVector(0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight())); }
    UpdateView();
    if (bRiding) Gait(bPhoto?0.f:Dt);
    Rig->Pose(Act,Dt,bUniform,bNoShoes,0,0.f,Vending->Active()?Vending.Get():nullptr);
    if (Rig->HeelStrike()!=INDEX_NONE && !bPhoto && !Vending->Active() && !bRiding &&
        (Act==TEXT("walk") || Act==TEXT("run")) && (Motor->IsMovingOnGround() || Climate.Crossing()))
    {
        SoundStep(GaitVelocity.Size2D());
    }
}

void AAnzuWalker::Walk(APlayerController* PC,float Dt)
{
    bool bSlideContact=false;
    ON_SCOPE_EXIT
    {
        if (!bSlideContact) { Media->StopSlide(); }
    };
    auto Held=[&](FKey K){return Menu->Held(PC,K);};
    auto Press=[&](FKey K){return Menu->Press(PC,K);};
    Rest->SetResident(bAnri);
    Menu->Position=Feet();
    Menu->bPhoto=bPhoto;
    Menu->bCanInvite=!Vending->Active() && bPhoto && !bScopeMode && !bAnri && !bSwitchPending;
    Menu->bUniform=bUniform;
    Menu->bGuestUniform=bAnriUniform;
    Menu->bAnri=bAnri;
    Menu->bCoast=bSeaside;
    Menu->Motion=Motion.IsNone() && Mood?FName(*FString::Printf(TEXT("mood%d"),Mood)):Motion;
    Menu->bStanding=!InVehicle() && !Vending->Active() && !bRiding && !Rest->Active() && ClimbAge<0 && Slide<0;
    Menu->bCanMeditate=Menu->bStanding && !bPhoto && !bMachine && !bSwitchPending && !bVisiting &&
        Changing<0.f && Passing<0.f && !Climate.Crossing() && !Effects->bReady && Effects->Swing<0.f &&
        GetCharacterMovement()->IsMovingOnGround();
    if (!Menu->Active()) TimeGate.bPlanned=false;
    else if (Menu->bCanMeditate)
    {
        if (!TimeGate.bPlanned) FindTimePath();
        Menu->bCanMeditate=TimeGate.Distance>0.f;
    }
    Menu->Weather=Lighting;
    Media->Mix(bSeaside && !Menu->InTitle(),Menu->Music,Menu->Voice,Menu->MenuVolume,Dt);
    QualityNotice-=Dt;
    ShutterFade-=Dt;
    Clock+=Dt;
    if (bSeaside && Gaslights.Num()>1 && bNight)
    {
        const float T=FMath::Fmod(Clock,4.f);
        const float Beam=1.f-FMath::SmoothStep(.08f,.34f,FMath::Abs(T-.38f));
        Gaslights[1]->SetIntensity(126.f+Beam*12400.f);
        Gaslights[1]->SetAttenuationRadius(1680.f);
    }
    if (InVehicle()) { TickVehicle(PC,Dt); return; }
    if (bMachine)
    {
        if (Press(EKeys::F) || Press(EKeys::Escape)) { SetCrane(false); return; }
        float DX,DY;
        Menu->MouseDelta(PC,DX,DY);
        Lean.X=FMath::Clamp(Lean.X+DX*.0035,-.5,.5);
        Lean.Y=FMath::Clamp(Lean.Y+DY*.0035,-.21,.224);
        const FVector Eye(-124+48*Lean.X*Lean.X,10.1+85*Lean.X,158+100*Lean.Y);
        View->SetRelativeLocationAndRotation(Eye,(FVector(0,4.5,90)-Eye).Rotation());
        FVector2D Stick(int32(Held(EKeys::D))-int32(Held(EKeys::A)),int32(Held(EKeys::W))-int32(Held(EKeys::S)));
        if (Stick.IsNearlyZero()) { Stick=Menu->Pad.Move; }
        Cabinet->Drive(Stick,Press(EKeys::SpaceBar));
        Hands->Follow(Cabinet->StrikeTime);
        Rest->Tick(Dt,false,bUniform,bNoShoes,*Rig,Heading);
        AnimateEffects(Dt);
        return;
    }
    if (bPoster)
    {
        if (Press(EKeys::Escape)||Press(EKeys::Z)||Press(EKeys::RightMouseButton)||Press(EKeys::C)) bPoster=false;
        if (Press(EKeys::LeftMouseButton) || Press(EKeys::SpaceBar)) bCloseup=!bCloseup;
        return;
    }
    if (bSwitchPending && TickCharacterSwitch(PC,Dt)) return;
    if (bVisiting) { Visit(PC,Dt); return; }
    if (Passing>=0)
    {
        Transit(Dt);
        if (Loading || (Menu->Destination != INDEX_NONE && !bTravelled)) return;
        PlayPose(Dt,false);
        AnimateEffects(Dt);
        return;
    }
    if (Climate.Crossing()) { WalkTimeGate(PC,Dt); return; }
    if (Menu->Tick(PC,Dt)) return;
    if (Press(EKeys::F6))
    {
        SwitchCharacter();
        if (TickCharacterSwitch(PC,Dt)) return;
    }
    if (Press(EKeys::F3)) Menu->ChooseQuality(AnzuGraphics::Next(Detail));
    if (Press(EKeys::H)) bHiddenUI=!bHiddenUI;
    if (Press(EKeys::Zero)) ClearPose();
    if (Press(EKeys::T)) ChangeOutfit();
    if (Press(EKeys::G) && Rest->Activity()!=TEXT("bath")) bNoShoes=!bNoShoes;
    const bool bRun=Held(EKeys::LeftShift)||Held(EKeys::RightShift);
    FVector2D Input(int32(Held(EKeys::D)||Held(EKeys::Right))-int32(Held(EKeys::A)||Held(EKeys::Left)),
                    int32(Held(EKeys::W)||Held(EKeys::Up))-int32(Held(EKeys::S)||Held(EKeys::Down)));
#if !UE_BUILD_SHIPPING
    const bool bTravelReview=ReviewStep>=521 && ReviewStep<551 && !FParse::Param(FCommandLine::Get(),TEXT("AnzuVendingReview"));
    if (bTravelReview) Input=FVector2D(0,1);
    if (bTravelReview && ReviewStep==549)
    {
        UE_LOG(LogTemp,Display,TEXT("Anzu movement speed=%.1f cm/s, grounded=%d"),GetVelocity().Size2D(),int32(GetCharacterMovement()->IsMovingOnGround()));
    }
#endif
    if (Input.IsNearlyZero()) { Input=Menu->Pad.Move; }
    if (Press(EKeys::F2)) { TogglePhoto(); return; }
    if (Press(EKeys::J) && (bScopeMode || (!bPhoto && !bSeaside && Feet().Y> -900 && !Rest->Active() && !bRiding))) SwitchPhoto(!bScopeMode,true);
    if (!Input.IsNearlyZero() && ClimbAge<0 && !bPhoto) ClearPose();
    auto& FX=*Effects;
    if (Press(EKeys::V))
    {
        FX.Gulls=0;
        FX.Across=View->GetForwardVector().GetSafeNormal2D();
        FX.Origin=View->GetComponentLocation()+FX.Across*1070+FVector(0,0,240);
    }
    if (Press(EKeys::K)) { FX.Blossom=Feet(); FX.Plume=0; }
    if (bPhoto)
    {
        if (Pair) TickPair(PC,Input,bRun,Dt);
        else
        {
            Fly(PC,Input,bRun,Dt);
            PlayPose(Dt,bLowPosture);
        }
        AnimateEffects(Dt);
        return;
    }
    if (Press(EKeys::E)) { Rest->TurnAtMirror(); }
    if (ClimbAge>=0)
    {
        Climb(Dt);
        PlayPose(Dt,false);
        AnimateEffects(Dt);
        return;
    }
    if ((Press(EKeys::Z) || (Menu->Pad.bUsing && Press(EKeys::E))) && !bSeaside && FVector::Dist2D(Feet(),FVector(1572,-2052,43))<370)
    {
        bPoster=true; bCloseup=false; GetCharacterMovement()->StopMovementImmediately(); return;
    }
    float DX,DY;
    Menu->MouseDelta(PC,DX,DY);
    bLook=bRiding && Held(EKeys::RightMouseButton);
    const float Scroll=PC->GetInputAnalogKeyState(EKeys::MouseWheelAxis);
    const bool bInTub=Rest->Activity()==TEXT("bath");
    if (bInTub)
    {
        TubYaw=FMath::Clamp(TubYaw+DX*.16f,12.f,72.f);
        TubPitch=FMath::Clamp(TubPitch+DY*.16f,-43.f,-13.f);
        TubDistance=FMath::Clamp(TubDistance-Scroll*14.f,103.f,194.f);
    }
    else if (bLook)
    {
        OrbitYaw=FRotator::NormalizeAxis(OrbitYaw+DX*.16f);
        OrbitPitch=FRotator::NormalizeAxis(OrbitPitch+DY*.16f);
    }
    else
    {
        Yaw+=DX*.16f;
        Pitch=FRotator::NormalizeAxis(Pitch+DY*.16f);
        OrbitYaw=FMath::FInterpTo(OrbitYaw,0.f,Dt,12.f);
        OrbitPitch=FMath::FInterpTo(OrbitPitch,0.f,Dt,12.f);
    }
    if (!bInTub) Range=FMath::Clamp(Range-Scroll*34.f,55.f,1550.f);
    auto* Motor=GetCharacterMovement();
    const bool bGround=Motor->IsMovingOnGround();
    if (bGround) { AirSteps=0; Flip=-1.f; }
    const bool bJump=Press(EKeys::SpaceBar);
    auto Serve=[&]()
    {
        Vending->Tick(*this,Feet(),Heading,*Media,Dt);
        PlayPose(Dt,false);
        AnimateEffects(Dt);
    };
    if (Vending->Active())
    {
        if (Press(EKeys::F) || bJump || (Vending->Age>.53f && !Input.IsNearlyZero()))
        {
            Vending->End();
            PlayPose(Dt,false);
            AnimateEffects(Dt);
        }
        else Serve();
        return;
    }
    if (Rest->Active() && (!Input.IsNearlyZero() || bJump)) Rest->Leave();
    if (Slide<0 && FX.Swing<0 && FX.Change<0 && !FX.bReady)
    {
        if (Press(EKeys::F))
        {
            SetLow(false);
            Interact();
            if (Vending->Active()) { Serve(); return; }
            if (InVehicle() || bMachine || Passing>=0 || ClimbAge>=0) return;
        }
        if (!bRiding && bGround)
        {
            FName Key=Press(EKeys::P)?TEXT("P"):Press(EKeys::B)?TEXT("B"):Press(EKeys::Y)?TEXT("Y"):bJump && !Rest->Active()?TEXT("Space"):TEXT("None");
            if (!Key.IsNone() && Rest->Use(Key,Feet(),Heading))
            {
                ClearPose();
                SetLow(false);
                Motor->StopMovementImmediately();
                if (Key==TEXT("P")) Media->Say(TEXT("push"));
                if (Key==TEXT("Space")) Media->Say(TEXT("rail"));
            }
        }
        if (Press(EKeys::N) && !Rest->Active())
        {
            if (bRiding) Dismount=.65f;
            else if (ByPool() && bGround)
            {
                FX.Change=0;
                FX.bCoinFree=false;
                Heading=(Feet()-FVector(440,-1680,-86.6)).Rotation().Yaw;
                ClearPose();
            }
            else { SetLow(false); Ride(true); }
        }
    }
    if (!Rest->Active() && !bRiding && Slide<0) Aim(Press(EKeys::RightMouseButton),Press(EKeys::LeftMouseButton),Dt);
    if (Rest->Active())
    {
        PlayPose(Dt,false);
        AnimateEffects(Dt);
        return;
    }
    const bool bBrake=Held(EKeys::C);
    const FVector Wish=FRotator(0,Yaw,0).RotateVector(FVector(Input.Y,Input.X,0).GetSafeNormal());
    const FVector GiveWay=(bGround && !bJump && !bRiding && Slide<0.f && !bBrake)
        ? Map->DoorStep(Feet()) : FVector::ZeroVector;
    if (bRiding)
    {
        Yaw+=Input.X*Dt*91.f;
        Heading=Yaw+180;
        Motor->MaxWalkSpeed=(bBrake || Dismount>0 || MountAge<.64f)?0.f:(Input.Y<0?328.f:bRun?1340.f:695.f);
        if (Dismount>0)
        {
            Dismount-=Dt;
            if (Dismount<=0 && bGround) Ride(false);
            else if (!bGround) Dismount=FMath::Max(Dismount,.025f);
        }
        else if (!bBrake && MountAge>=.64f)
        {
            const FVector Ahead=FRotator(0,Yaw,0).Vector()*Input.Y;
            if (!Indoors(Feet()+Ahead*(94.f*PigScale+Motor->MaxWalkSpeed*Dt))) AddMovementInput(Ahead);
            else Motor->StopMovementImmediately();
        }
    }
    else
    {
        if (Press(EKeys::C) && bGround && GetVelocity().Size2D()>370 && !FX.bReady && FX.Swing<0)
        {
            Slide=0;
            SlideAxis=GetVelocity().GetSafeNormal2D();
            ClearPose();
        }
        if (Slide>=0)
        {
            Slide+=Dt;
            Motor->MaxWalkSpeed=FMath::Lerp(795.f,384.f,Slide/.85f);
            AddMovementInput(SlideAxis);
            if (Slide>=.85f) Slide=-1;
        }
        else
        {
            Motor->MaxWalkSpeed=bBrake?94.f:bRun?581.f:178.f;
            if (Flip>=0) Motor->MaxWalkSpeed=FMath::Max(Motor->MaxWalkSpeed,float(Motor->Velocity.Size2D()));
            if (!GiveWay.IsNearlyZero())
            {
                // Walk out of the pull arc while keeping the door in view.
                Motor->MaxWalkSpeed=GiveWay.Size2D();
                AddMovementInput(GiveWay.GetSafeNormal2D());
            }
            else if (!Wish.IsNearlyZero())
            {
                if (Flip<0 || Flip>.58f) Heading=FMath::FixedTurn(Heading,float(Wish.Rotation().Yaw+180),Dt*650.f);
                AddMovementInput(Wish,FMath::Min(1.,Input.Size()));
            }
        }
        if (FX.bReady || (FX.Swing>=0 && FX.Swing<.47f)) Heading=Yaw+180;
        SetLow((Slide>=0 || bBrake) && bGround && !bJump);
    }
    if (bJump) JumpFromInput();
    if (Slide>=0.f && bGround && !bJump && !bRiding)
    {
        const FVector Contact=Feet()+FVector(0,0,16)+SlideAxis*18.;
        const bool bInterior=Indoors(Contact);
        const EAnzuFloor Floor=AnzuContactFloor(*this,Contact,bInterior);
        const bool bExposed=Climate.bOutside && !bInterior;
        const float Wet=bExposed?FMath::Max(Climate.Rain,.65f*Climate.Ground):0.f;
        Media->UpdateSlide(FMath::Max(Slide-Dt,0.f),GetVelocity().Size2D(),bUniform,bNoShoes,
                           Floor,bExposed?Climate.Clouds:0.f,Wet);
        bSlideContact=true;
    }
    if (Flip>=0 && (Flip+=Dt)>.78f) Flip=-1.f;
    PlayPose(Dt,bLowPosture);
    AnimateEffects(Dt);
}

void AAnzuWalker::Gait(float Dt)
{
    const FVector Forward=FRotator(0,Yaw,0).Vector();
    const float Speed=GetVelocity().Size2D();
    const float Dash=FMath::Clamp((Speed-600)/740.f,0.f,1.f);
    const bool bAir=GetCharacterMovement()->IsFalling();
    const float Move=bAir?0.f:FMath::Min(1.f,Speed/200.f);
    if (Dismount>0) MountAge=FMath::Min(MountAge,Dismount);
    else MountAge=FMath::Min(.65f,MountAge+Dt);
    const float Weight=FMath::SmoothStep(.1f,.94f,MountAge/.65f);
    Stride+=Dt*2*PI*FMath::Lerp(.73f,4.24f,FMath::Sqrt(Speed/1340.f));
    Steer=FMath::FInterpTo(Steer,FMath::Clamp(FMath::FindDeltaAngleDegrees(OldAngle,Yaw)/FMath::Max(.001f,Dt*90),-1.f,1.f),Dt,8.f);
    OldAngle=Yaw;
    auto Ground=[&](float Dist)
    {
        const FVector Point=Feet()+Forward*Dist;
        FHitResult Hit;
        return GetWorld()->LineTraceSingleByChannel(Hit,Point+FVector(0,0,56),Point-FVector(0,0,69),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(PigFoot),false,this))?Hit.ImpactPoint.Z:Point.Z;
    };
    const float Tilt=bAir?FMath::Clamp(float(GetVelocity().Z*.017),-12.f,11.f):
        FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(Ground(42.1f*PigScale)-Ground(-43.8f*PigScale),85.9f*PigScale))),-24.f,24.f);
    Incline=FMath::FInterpTo(Incline,Tilt,Dt,16.f);
    const FRotator Road(Incline,Yaw,0);
    const FVector Side=Road.RotateVector(FVector::RightVector);
    const float Lift=PigScale*(1.6f+3.8f*Dash)*(.5f-.5f*FMath::Cos(Stride*2))*Move;
    Mount->SetWorldScale3D(FVector(PigScale*FMath::Max(.001f,FMath::SmoothStep(0.f,.725f,MountAge/.65f))));
    Mount->SetWorldLocationAndRotation(Feet()+Side*(84.f*PigScale*(1-Weight))+FVector(0,0,Lift),Road);
    const float Bounce=.7f*FMath::Sin(Stride)+.9f*FMath::Sin(Stride*2)*Move;
    auto* Piglet=Map->Furnishing(TEXT("Body"));
    Piglet->SetRelativeLocationAndRotation(FVector(0,0,Bounce),FRotator(-2.2f*FMath::Sin(Stride)*Move,0,Steer*Move*3.6f));
    Map->Furnishing(TEXT("Curl"))->SetRelativeRotation(FRotator(-9*FMath::Sin(Stride),24*FMath::Cos(Stride*1.5f),0));
    static const FName FeetNames[]={TEXT("Hoof0"),TEXT("Hoof1"),TEXT("Hoof2"),TEXT("Hoof3")};
    for (int32 I=0;I<4;++I)
    {
        const float T=Stride+(I==0 || I==3?0:PI)+(I<2?-.27f:.27f)*Dash;
        const float Angle=bAir?(I<2?36:-31):FMath::Sin(T)*Move*(26+16*Dash)*FMath::Sign(Forward.Dot(GetVelocity()));
        const float Z=33.7f+FMath::Max(0.f,FMath::Cos(T))*6.2f*Move-Lift/PigScale;
        Map->Furnishing(FeetNames[I])->SetRelativeLocationAndRotation({I<2?42.1:-43.8,I%2?23.:-23.,Z},FRotator(-Angle,0,0));
    }
    const float Arc=FMath::Sin(PI*Weight);
    FTransform Spine=Piglet->GetComponentTransform();
    Spine.SetScale3D(Spine.GetScale3D().GetAbs());
    const FVector Seat=FAnzuRig::RiderHips(Spine)-Road.RotateVector(FVector(0,0,84.));
    Figure->SetWorldLocationAndRotation(FMath::Lerp(Feet(),Seat,Weight)+FVector(0,0,24*Arc)-Side*(9*Arc),
        FRotator(-Incline*Weight,Yaw+180,0));
    Rig->Saddle(Spine,Weight,Dash);
}
