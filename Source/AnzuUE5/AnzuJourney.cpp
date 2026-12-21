#include "AnzuGameMode.h"
#include "AnzuPair.h"
#include "AnzuMenu.h"
#include "AnzuGuide.h"
#include "AnzuEffects.h"
#include "AnzuMedia.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "AnzuHands.h"
#include "AnzuCrane.h"
#include "AnzuDistrict.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

#include "GameFramework/GameUserSettings.h"
#include "Components/PointLightComponent.h"

namespace AnzuJourney
{
    FString ProgressFile() { return FPaths::ProjectSavedDir()/TEXT("Walks/album.txt"); }
    float Horizontal(float Degrees,int32 W,int32 H)
    {
        return 2.f*FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Degrees*.5f))*float(W)/FMath::Max(H,1)));
    }
}

void AAnzuWalker::InitJourney()
{
    Media=MakeShared<FAnzuMedia>();
    Media->Init(this);
    Menu=MakeShared<FAnzuMenu>();
    Menu->Media=Media.Get();
    Menu->Snapshot=[this](){return Snapshot();};
    Menu->Apply=[this](TSharedPtr<FJsonObject> Data)
    {
        if (ReviewStep || BootFrame) Restore(Data);
        else StartLoading(EAnzuEntry::Walk,Data);
    };
    Menu->Action=[this](FName Name)
    {
        if (Name==TEXT("visit") && !ReviewStep && !BootFrame) StartLoading(EAnzuEntry::Visit);
        else Command(Name);
    };
    Menu->Init(!BootFrame && !ReviewStep);
    if (!ReviewStep && !BootFrame)
    {
        SetDetail(Menu->Quality);
        Lighting=Menu->Weather;
        Sky();
        FString Progress;
        if (FFileHelper::LoadFileToString(Progress,*AnzuJourney::ProgressFile())) Menu->AlbumMask=FCString::Atoi(*Progress)&7;
    }
    else
    {
        Menu->Quality=Detail;
        Menu->Weather=Lighting;
        int32 Requested=1;
        FParse::Value(FCommandLine::Get(),TEXT("AnzuUpscale="),Requested);
        Menu->Upscale=FMath::Clamp(Requested,0,4);
        if (FParse::Param(FCommandLine::Get(),TEXT("AnzuEnvironmentReview")))
            Menu->bHardwareRT=FParse::Param(FCommandLine::Get(),TEXT("AnzuHardware"));
        SetDetail(Detail);
    }
}

void AAnzuWalker::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Map && Menu && !Loading && !ReviewStep && !BootFrame && !bVisiting && !Menu->InTitle()) Menu->Remember();
    if (auto* Viewport=GetWorld()->GetGameViewport()) Viewport->bDisableWorldRendering=false;
    Loading.Reset();
    TitleAssets.Reset();
    ClearPair();
    if (Media) Media->Stop();
    Menu.Reset();
    Super::EndPlay(Reason);
}

TSharedPtr<FJsonObject> AAnzuWalker::Snapshot() const
{
    auto Root=MakeShared<FJsonObject>();
    Rest->Save(Root);
    TArray<TSharedPtr<FJsonValue>> Values;
    for (const auto& Name:(bSeaside?OpenDoors:Map->Opened())) Values.Add(MakeShared<FJsonValueString>(Name));
    Root->SetArrayField(TEXT("openDoors"),Values);
    const FVector Where=ClimbAge>=0?StartClimb:Feet();
    Root->SetBoolField(TEXT("coast"),bSeaside);
    Root->SetBoolField(TEXT("night"),bNight);
    Root->SetBoolField(TEXT("anri"),bAnri);
    Root->SetNumberField(TEXT("anzuLeftHand"),Menu->Equipment[0]);
    Root->SetNumberField(TEXT("anriLeftHand"),Menu->Equipment[1]);
    Root->SetBoolField(TEXT("anriUniform"),bAnri?bUniform:bAnriUniform);
    Root->SetBoolField(TEXT("anzuUniform"),bAnri?bAnzuUniform:bUniform);
    Root->SetBoolField(TEXT("otherShoes"),!bOtherNoShoes);
    Root->SetBoolField(TEXT("uniform"),bUniform);
    Root->SetBoolField(TEXT("shoes"),!bNoShoes);
    Root->SetBoolField(TEXT("towerOpen"),bSeaside?Map->TowerOpen():bTowerOpen);
    Root->SetNumberField(TEXT("weather"),Lighting);
    Root->SetNumberField(TEXT("x"),Where.X);
    Root->SetNumberField(TEXT("y"),Where.Y);
    Root->SetNumberField(TEXT("z"),Where.Z);
    Root->SetNumberField(TEXT("yaw"),Yaw);
    Root->SetNumberField(TEXT("pitch"),Pitch);
    Root->SetNumberField(TEXT("range"),Range);
    Root->SetNumberField(TEXT("heading"),Heading);
    Root->SetStringField(TEXT("pose"),Motion==TEXT("ladder")?TEXT("None"):Motion.ToString());
    Root->SetNumberField(TEXT("mood"),Mood);
    return Root;
}

void AAnzuWalker::Restore(TSharedPtr<FJsonObject> Data)
{
    if (bPhoto) SwitchPhoto(false);
    if (bMachine) SetCrane(false);
    if (ClimbAge>=0)
    {
        ClimbAge=-1;
        Rig->ClimbOut(0);
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    Passing=Changing=Slide=Flip=Reaction=-1;
    AirSteps=0;
    Fill->SetVisibility(false);
    bVisiting=bPoster=bHiddenUI=false;
    Zone=0;
    const bool CapeArea=Data && Data->GetBoolField(TEXT("coast"));
    bSwitchPending=false;
    bAnri=false;
    bAnriUniform=true;
    bool bOtherShoes=true;
    Menu->Equipment[0]=Menu->Equipment[1]=0;
    bAnzuUniform=Data && Data->GetBoolField(TEXT("uniform"));
    if (Data)
    {
        Data->TryGetBoolField(TEXT("anri"),bAnri);
        Data->TryGetNumberField(TEXT("anzuLeftHand"),Menu->Equipment[0]);
        Data->TryGetNumberField(TEXT("anriLeftHand"),Menu->Equipment[1]);
        for (int32& Item:Menu->Equipment)
        {
            if (Item<0 || Item>=AnzuGear::Count) { Item=0; }
        }
        Data->TryGetBoolField(TEXT("anriUniform"),bAnriUniform);
        Data->TryGetBoolField(TEXT("anzuUniform"),bAnzuUniform);
        Data->TryGetBoolField(TEXT("otherShoes"),bOtherShoes);
    }
    bOtherNoShoes=!bOtherShoes;
    bUniform=bAnri?bAnriUniform:bAnzuUniform;
    bNoShoes=Data && !Data->GetBoolField(TEXT("shoes"));
    Lighting=Data?FMath::Clamp(int32(Data->GetNumberField(TEXT("weather"))),0,3):Menu->Weather;
    Menu->Weather=Lighting;
    bTowerOpen=Data && Data->GetBoolField(TEXT("towerOpen"));
    OpenDistrict(CapeArea,false);
    Rig->SetAnri(bAnri);
    Media->SetAnri(bAnri);
    Menu->bAnri=bAnri;
    ClearPose();
    OpenDoors.Reset();
    if (Data)
    {
        Rest->Load(Data);
        Data->TryGetStringArrayField(TEXT("openDoors"),OpenDoors);
        if (!bSeaside) Map->RestoreDoors(OpenDoors);
        const FVector P(Data->GetNumberField(TEXT("x")),Data->GetNumberField(TEXT("y")),Data->GetNumberField(TEXT("z")));
        SetActorLocation(P+FVector(0,0,74.5),false,nullptr,ETeleportType::TeleportPhysics);
        Yaw=Data->GetNumberField(TEXT("yaw"));
        Pitch=Data->GetNumberField(TEXT("pitch"));
        Range=Data->GetNumberField(TEXT("range"));
        Heading=Data->GetNumberField(TEXT("heading"));
        Command(FName(*Data->GetStringField(TEXT("pose"))));
        Mood=Data->GetNumberField(TEXT("mood"));
    }
    Rest->Album=Menu->AlbumMask;
    Figure->SetVisibility(true);
    Rig->SetMood(Mood);
    UpdateView();
}

void AAnzuWalker::ClearPose()
{
    Motion=NAME_None;
    Mood=0;
    Rig->SetMood(0);
}

void AAnzuWalker::ChangeOutfit()
{
    if (bSwitchPending || Changing>=0 || Rest->Activity()==TEXT("bath")) return;
    bWardrobe=!bUniform;
    Changing=0;
    Media->Say(bWardrobe?TEXT("uniform"):(bAnri?TEXT("office"):TEXT("alice")));
}

void AAnzuWalker::Command(FName Cmd)
{
    if (Cmd==TEXT("guestSchool") || Cmd==TEXT("guestOffice"))
    {
        if (bPhoto && !bScopeMode && !bAnri && !bSwitchPending)
        {
            bAnriUniform=Cmd==TEXT("guestSchool");
            Menu->bGuestUniform=bAnriUniform;
        }
        return;
    }
    const FString Id=Cmd.ToString().ToLower();
    for (int32 I=0;I<UE_ARRAY_COUNT(AnzuPair::Shots);++I)
    {
        if (Cmd==FName(AnzuPair::Shots[I].Command)) { SelectPair(I); return; }
    }
    if (Pair && (Cmd==TEXT("idle") || Id.StartsWith(TEXT("pose")) || Cmd==TEXT("jacks") || Cmd==TEXT("bunny"))) LeavePair(false);
    if (Cmd == TEXT("excursion"))
    {
        Passing = 0.f;
        bTravelled = false;
        GetCharacterMovement()->StopMovementImmediately();
    }
    else if (Cmd==TEXT("upscale")) SetDetail(Menu->Quality);
    else if (Cmd==TEXT("quality")) { SetDetail(Menu->Quality); QualityNotice=1.55f; }
    else if (Cmd==TEXT("weather")) { Lighting=Menu->Weather; Sky(); }
    else if (Cmd==TEXT("switchcharacter")) SwitchCharacter();
    else if (Cmd==TEXT("outfit")) ChangeOutfit();
    else if (Cmd==TEXT("photo")) TogglePhoto();
    else if (Cmd==TEXT("fullscreen")) Menu->ToggleWindow();
    else if (Cmd==TEXT("exit")) FPlatformMisc::RequestExit(false);
    else if (Cmd==TEXT("title") || Cmd==TEXT("visit"))
    {
        if (bPhoto) SwitchPhoto(false);
        bSwitchPending=false;
        Changing=-1;
        if (Cmd==TEXT("visit") || bSeaside || Rest->Active() || bRiding) OpenDistrict(false,false);
        ClearPose();
        bVisiting=Cmd==TEXT("visit");
        Fill->SetVisibility(bVisiting);
        if (bVisiting)
        {
            Heading=-90.f;
            View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
            View->SetFieldOfView(59);
            Reaction=-1;
            Zone=0;
            bForceVisit=true;
        }
    }
    else if (Cmd==TEXT("idle")) ClearPose();
    else if (Id.StartsWith(TEXT("mood")))
    {
        Mood=FCString::Atoi(*Id.Mid(4));
        Rig->SetMood(Mood);
    }
    else if (!Rest->Active() && !bRiding)
    {
        if (Cmd==TEXT("bunny") || Cmd==TEXT("hop"))
        {
            Motion=TEXT("hop");
            if (Cmd==TEXT("bunny")) Media->Say(TEXT("bunnyStart"));
        }
        else if (Cmd==TEXT("jacks")) Motion=TEXT("pose10");
        else if (Id.StartsWith(TEXT("pose")) && Id.Mid(4).IsNumeric() && FCString::Atoi(*Id.Mid(4))<=10)
        {
            Motion=Cmd;
            if (Motion==TEXT("pose0")) Media->Say(TEXT("wave"));
        }
    }
}

void AAnzuWalker::SwitchPhoto(bool bOn,bool bScope)
{
    auto* Motor=GetCharacterMovement();
    if (!bOn) ClearPair();
    bPhoto=bOn;
    bScopeMode=bScope && bOn;
    bGrid=false;
    if (bOn)
    {
        SaveMode=Motor->MovementMode;
        FrozenSpeed=Motor->Velocity;
        Motor->DisableMovement();
        View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        if (bScope) View->SetWorldLocationAndRotation(Feet()+FVector(0,0,162),FRotator(-2,75,0));
        PhotoStart=View->GetComponentTransform();
        if (!bScope && bAnri) Media->Say(TEXT("photoStart"));
        Zoom=bScope?19:42;
        Figure->SetVisibility(!bScope);
    }
    else
    {
        View->AttachToComponent(Boom,FAttachmentTransformRules::SnapToTargetNotIncludingScale,USpringArmComponent::SocketName);
        View->SetFieldOfView(84);
        Figure->SetVisibility(true);
        Motor->SetMovementMode(EMovementMode(SaveMode));
        Motor->Velocity=FrozenSpeed;
        Rest->PhotoEnded();
        Rig->LookAt(false,View->GetComponentLocation());
        UpdateView();
    }
    Menu->bPhoto=bPhoto;
    Menu->bCanInvite=bPhoto && !bScopeMode && !bAnri;
}

void AAnzuWalker::Shutter()
{
    const FVector Eye=View->GetComponentLocation();
    const FVector At=View->GetForwardVector();
    const FVector Eyes[]={{-2610,-1230,74.4},{-5564,-1570,297.4},{-2615,-2126,52.4}};
    const FVector Targets[]={{-5590,-1790,1026.4},{-8017,-1689,485.4},{-3195,-2591,129.4}};
    if (!bSeaside)
    {
        auto* PC=CastChecked<APlayerController>(GetController());
        int32 W,H;
        PC->GetViewportSize(W,H);
        for (int32 I=0;I<3;++I)
        {
            FVector2D Pixel;
            if (FVector::Dist(Eye,Eyes[I])<900 && (Targets[I]-Eye).Dot(At)>0 && PC->ProjectWorldLocationToScreen(Targets[I],Pixel)
                && Pixel.X>0 && Pixel.Y>0 && Pixel.X<W && Pixel.Y<H) Menu->AlbumMask|=1<<I;
        }
        Rest->Album=Menu->AlbumMask;
        if (!ReviewStep && !BootFrame)
        {
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(AnzuJourney::ProgressFile()),true);
            FFileHelper::SaveStringToFile(FString::FromInt(Menu->AlbumMask),*AnzuJourney::ProgressFile());
        }
    }
    const auto Dir=FPaths::ProjectSavedDir()/(ReviewStep?TEXT("Review"):TEXT("Photos"));
    IFileManager::Get().MakeDirectory(*Dir,true);
    const FString Name=ReviewStep?TEXT("Capture"):FDateTime::Now().ToString(TEXT("Anzu_%Y%m%d_%H%M%S_%s"));
    FScreenshotRequest::RequestScreenshot(Dir/(Name+TEXT(".png")),false,false);
    Media->Say(TEXT("photo"));
    ShutterFade=.3f;
    bCaptured=true;
}

void AAnzuWalker::Fly(APlayerController* PC,FVector2D Stick,bool bRun,float Dt)
{
    auto Tap=[&](FKey Key){return PC->WasInputKeyJustPressed(Menu->Key(Key));};
    auto Held=[&](FKey Key){return PC->IsInputKeyDown(Menu->Key(Key));};
    float DX,DY;
    Menu->MouseDelta(PC,DX,DY);
    auto Rot=View->GetComponentRotation();
    const float Step=.15f*FMath::Clamp(Zoom/42.f,.22f,1.f);
    Rot.Yaw+=DX*Step;
    Rot.Pitch=FRotator::NormalizeAxis(Rot.Pitch+DY*Step);
    auto Eye=View->GetComponentLocation();
    if (!bScopeMode)
    {
        FVector Axis=FRotator(0,Rot.Yaw,0).RotateVector({Stick.Y,Stick.X,0});
        Axis.Z=int32(Held(EKeys::SpaceBar))-int32(Held(EKeys::C));
        Eye+=Axis.GetSafeNormal()*(bRun?1200:310)*Dt;
    }
    Zoom=FMath::Clamp(Zoom-PC->GetInputAnalogKeyState(EKeys::MouseWheelAxis)*3.f,5.f,95.f);
    if (Tap(EKeys::E)) bGaze=!bGaze;
    if (Tap(EKeys::X)) bGrid=!bGrid;
    if (Tap(EKeys::L) && !bScopeMode) Rot=(PairFocus()-Eye).Rotation();
    if (Tap(EKeys::R)) { Zoom=bScopeMode?19:42; Eye=PhotoStart.GetLocation(); Rot=PhotoStart.Rotator(); }
    int32 W,H;
    PC->GetViewportSize(W,H);
    View->SetFieldOfView(AnzuJourney::Horizontal(Zoom,W,H));
    View->SetWorldLocationAndRotation(Eye,Rot);
    if (Tap(EKeys::Enter)) Shutter();
}

void AAnzuWalker::ArriveAtStop()
{
    const auto& Stop = AnzuGuide::Stops[Menu->Destination];
    if (bPhoto)
    {
        SwitchPhoto(false);
    }
    if (ClimbAge >= 0.f)
    {
        ClimbAge = -1.f;
        Rig->ClimbOut(0.f);
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    }
    Rest->EndForTravel();
    SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    if (Changing >= 0.f)
    {
        bUniform = bWardrobe;
        Changing = -1.f;
    }
    if (Stop.bCape != bSeaside)
    {
        OpenDistrict(Stop.bCape, true);
    }
    else
    {
        SetLow(false);
        Ride(false);
        Effects->bReady = Effects->bRelease = false;
        Effects->Hold = 0.f;
        Effects->Swing = Effects->Change = -1.f;
        Effects->Beret->SetVisibility(false);
        Effects->Kit.Book->SetVisibility(false);
        Effects->Coin->SetVisibility(false);
        Rig->Throw(0,0);
        Rig->Coin(-1);
    }
    ClearPose();
    Slide = Flip = -1.f;
    AirSteps = 0;
    auto* Motor = GetCharacterMovement();
    Motor->StopMovementImmediately();
    Motor->SetMovementMode(MOVE_Walking);
    FVector Landing = Stop.Feet;
    FHitResult Floor;
    const FVector Probe(0,0,32);
    if (GetWorld()->LineTraceSingleByChannel(Floor, Landing + Probe, Landing - Probe, ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(GuideGround), false, this)) && Motor->IsWalkable(Floor))
    {
        Landing = Floor.ImpactPoint;
    }
    Landing.Z += GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.2;
    SetActorLocation(Landing, false, nullptr, ETeleportType::TeleportPhysics);
    Yaw = Stop.Yaw;
    Pitch = -7.f;
    Range = bSeaside ? 385.f : 315.f;
    Heading = Yaw + 180.f;
    UpdateView();
}

void AAnzuWalker::Transit(float Dt)
{
    if (Menu->Destination != INDEX_NONE)
    {
        Passing += FMath::Min(Dt, .05f);
        Menu->PassageTime = Passing;
        if (!bTravelled && Passing >= AnzuGuide::Covered)
        {
            bTravelled = true;
            if (bSeaside != AnzuGuide::Stops[Menu->Destination].bCape)
            {
                StartLoading(EAnzuEntry::Excursion);
            }
            else
            {
                ArriveAtStop();
            }
        }
        if (Passing >= AnzuGuide::End)
        {
            Menu->Destination = INDEX_NONE;
            Passing = -1.f;
        }
        return;
    }
    Passing+=FMath::Min(Dt,.05f);
    if (!bTravelled && Passing>=.67f)
    {
        bTravelled=true;
        OpenDistrict(!bSeaside,true);
    }
    if (Passing>=1.98f) Passing=-1;
}
