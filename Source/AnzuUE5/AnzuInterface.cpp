#include "AnimeCharacterLighting.h"
#include "AnzuGameMode.h"
#include "AnzuDrive.h"
#include "AnzuVending.h"
#include "AnzuPair.h"
#include "AnzuMenu.h"
#include "AnzuMedia.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "AnzuHands.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AnzuCrane.h"
#include "AnzuDistrict.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "ProceduralMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

#include "AnzuEffects.h"
#include "Components/PointLightComponent.h"

namespace AnzuPanel
{
    struct FBar
    {
        float X,Y,W,H;
        bool Contains(float U,float V) const { return U>X && V>Y && U<X+W && V<Y+H; }
    };
    FBar Control(float W,float H,int32 Index)
    {
        const float S=FMath::Min(W/1600.f,H/900.f);
        return {W-302*S,H-(262-Index*68)*S,244*S,55*S};
    }
}

void AAnzuWalker::Visit(APlayerController* PC,float Dt)
{
    if (bForceVisit)
    {
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        PC->SetShowMouseCursor(true);
        bForceVisit=false;
    }
    int32 W,H;
    PC->GetViewportSize(W,H);
    float X=0,Y=0;
    PC->GetMousePosition(X,Y);
    const bool Click=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    auto Press=[&](int32 I){return Click && AnzuPanel::Control(W,H,I).Contains(X,Y);};
    if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right) || PC->WasInputKeyJustPressed(EKeys::RightMouseButton) || Press(2))
    {
        bVisiting=false;
        Fill->SetVisibility(false);
        Zone=0;
        Reaction=Changing=-1;
        Rig->React(0,-1);
        View->AttachToComponent(Boom,FAttachmentTransformRules::SnapToTargetNotIncludingScale,USpringArmComponent::SocketName);
        View->SetFieldOfView(84);
        Menu->TestOpen(TEXT("Extra"));
        return;
    }
    FVector Look=Feet()+FVector(0,0,82);
    FVector Eye=Look+FRotator(0,Heading+180,0).Vector()*FMath::Max(238.,181.*W/FMath::Max(1,H))+FVector(0,0,17);
    View->SetWorldLocationAndRotation(Eye,(Look-Eye).Rotation());
    if (!FAnimeCharacterLighting::Enabled())
    {
        Fill->SetWorldLocation(Eye*.6+Look*.4+FVector(68,0,104));
        Fill->SetVisibility(true);
    }
    if (Press(-1) || Menu->Press(PC,EKeys::F6))
    {
        SwitchCharacter();
        return;
    }
    const bool Outfit=Press(0) || Menu->Press(PC,EKeys::T);
    const bool Shoes=Press(1) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top) || Menu->Press(PC,EKeys::G);
    if (Outfit) ChangeOutfit();
    if (Shoes) bNoShoes=!bNoShoes;
    if (Click && !Outfit && !Shoes)
    {
        FVector O,D;
        PC->DeprojectScreenPositionToWorld(X,Y,O,D);
        auto Hit=[&](int32 J,int32 K,double Radius)
        {
            FVector OnRay,OnLimb;
            FMath::SegmentDistToSegment(O,O+D*800,Rig->JointWorld(J).GetLocation(),Rig->JointWorld(K).GetLocation(),OnRay,OnLimb);
            return FVector::DistSquared(OnRay,OnLimb)<Radius*Radius;
        };
        const FVector Crown=Rig->JointWorld(128).GetLocation()+FVector(0,0,12);
        const FVector Relative=O+D*((Crown-O).Dot(D))-Crown;
        int32 Part=0;
        if (Relative.Size()<17) Part=Relative.Z>3?1:2;
        else if (Hit(212,214,7) || Hit(214,216,8)) Part=3;
        else if (Hit(233,235,7) || Hit(235,237,8)) Part=-3;
        else if (Hit(6,7,9)) Part=4;
        else if (Hit(10,11,9)) Part=-4;
        if (Part) { Zone=Part; Reaction=0; }
    }
    if (Zone && (Reaction+=Dt)>2.f) { Zone=0; Reaction=-1; }
    PlayPose(Dt,false);
    AnimateEffects(Dt);
}

FString AAnzuWalker::Nearby() const
{
    if (bRiding || bPhoto || ClimbAge>=0 || Passing>=0 || Effects->bReady) return {};
    const FVector P=Feet();
    if (Vending && Vending->Active()) return {};
    const FString UseKey=Menu->Hint(EKeys::F);
    if (Map->Fleet && !Rest->Active() && GetCharacterMovement()->IsMovingOnGround() && Changing<0 && Slide<0)
    {
        const auto Vehicle=Map->Fleet->Find(*this);
        if (Vehicle!=INDEX_NONE)
        {
            const auto& V=Map->Fleet->Cars[Vehicle];
            return UseKey+(V.HasDoor()?TEXT("  开门驾驶  "):V.IsCar()?TEXT("  进入座舱  "):
                V.Kind==EAnzuVehicle::Bicycle?TEXT("  骑行  "):TEXT("  坐上  "))+V.Name;
        }
    }
    if (Vending && !Rest->Active() && GetCharacterMovement()->IsMovingOnGround() && Changing<0 && Slide<0 &&
        Effects->Swing<0 && Effects->Change<0 && Vending->Find(P)!=INDEX_NONE)
        return UseKey+(bAnri?TEXT("  购买饮料"):TEXT("  横踢售货机"));
    const double RoomX=(P.X+7086.25)/112.,RoomDepth=(-30900.-P.Y)/112.;
    if (!bSeaside && FMath::Abs(P.Z+645.)<65. && RoomX>5.22 && RoomX<10.34 && RoomDepth>.1 && RoomDepth<2.06)
    {
        const auto Key=[this](FKey K){ return Menu->Hint(K); };
        if (Rest->MirrorDancing()) return Key(EKeys::E)+TEXT("  转身    ")+UseKey+TEXT("  离开");
        FString Hint=Rest->Activity()==TEXT("mirror")?Key(EKeys::E)+TEXT(" 转身   ")+UseKey+TEXT(" 离开"):
            Rest->BesideFixture(P)?UseKey+TEXT(" 照镜子"):FString(TEXT("更衣室"));
        Hint+=TEXT("    ")+Key(EKeys::T)+TEXT("  换装");
        return Hint+TEXT("    ")+Key(EKeys::G)+TEXT("  鞋子");
    }
    if (Rest->Active() || Rest->BesideFixture(P)) return Rest->Hint(P,UseKey);
    if (Cabinet)
    {
        FVector L=Map->MachineRoot()->GetComponentTransform().InverseTransformPosition(P);
        if (FMath::Abs(L.Y)<112 && L.X> -216 && L.X< -44 && FMath::Abs(L.Z)<52) return UseKey+TEXT("  夹娃娃机");
    }
    FString Door=Map->DoorHint(P);
    if (!Door.IsEmpty()) return UseKey+TEXT("  ")+Door;
    if (FVector::Dist2D(P,bSeaside?FVector(2600,-435,0):FVector(-4820,-815,68))<312) return bSeaside?UseKey+TEXT("  返回公园"):UseKey+TEXT("  前往爪木崎");
    if (bSeaside && FVector::Dist2D(P,FVector(16000,0,648))<290 && P.X>15900) return P.Z>1500?UseKey+TEXT("  下塔"):UseKey+TEXT("  攀登灯塔");
    if (ByPool()) return Menu->Hint(EKeys::N)+TEXT("  投币许愿");
    if (!bSeaside && FVector::Dist2D(P,FVector(1572,-2052,43))<370) return (Menu->Pad.bUsing?Menu->Hint(EKeys::E):Menu->Hint(EKeys::Z))+TEXT("  查看海报");
    return Rest->Hint(P,UseKey);
}

void AAnzuWalker::RenderHUD(AHUD* HUD,float W,float H)
{
    if (bCaptured) { bCaptured=false; return; }
    if (Menu->Destination != INDEX_NONE || Menu->LoadingFraction>=0.f || Menu->Active()) { Menu->Draw(HUD,W,H); return; }
    const float S=FMath::Min(W/1600.f,H/900.f);
    const FLinearColor Milk(.993f,.949f,.827f,1),Green(.34f,.88f,.71f,1),Ink(.019f,.027f,.026f,.69f);
    auto Label=[&](FString Line,float X,float Y,float Scale,FLinearColor C)
    {
        float TW,TH;
        HUD->GetTextSize(Line,TW,TH,Media->Font(),Scale*S);
        HUD->DrawText(Line,FLinearColor(0,0,0,.67f),X-TW*.5f+1,Y-TH*.5f+1,Media->Font(),Scale*S);
        HUD->DrawText(Line,C,X-TW*.5f,Y-TH*.5f,Media->Font(),Scale*S);
    };
    auto Leaf=[&](float X,float Y,float R,float Angle,FLinearColor Color)
    {
        for (int32 J=0;J<4;++J)
        {
            float A=Angle+J*PI*.5f;
            float U=FMath::Cos(A),V=FMath::Sin(A);
            for (int32 I=0;I<14;++I)
            {
                float T=I/14.f;
                float Span=.48f*FMath::Sqrt(FMath::Max(0.f,1-FMath::Square(2*T-1)))*R;
                float CX=X+U*T*R,CY=Y+V*T*R;
                HUD->DrawLine(CX-Span*V,CY+Span*U,CX+Span*V,CY-Span*U,Color,1+R/14);
            }
        }
    };
    if (Climate.Crossing()) return;
    if (Passing>=0)
    {
        if (!PassageArt)
        {
            auto* Art=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_CloverArrival.M_CloverArrival"));
            PassageArt=UMaterialInstanceDynamic::Create(Art,this);
        }
        PassageArt->SetScalarParameterValue(TEXT("Seconds"),Passing);
        PassageArt->SetScalarParameterValue(TEXT("Aspect"),W/H);
        HUD->DrawMaterial(PassageArt,0,0,W,H,0,0,1,1);
        return;
    }
    if (bPoster)
    {
        HUD->DrawRect(FLinearColor(0,0,0,.68f),0,0,W,H);
        if (auto* Card=Media->Image(TEXT("poster")))
        {
            const float Scale=FMath::Min(W/Card->GetSizeX(),H/Card->GetSizeY())*(bCloseup?1.55f:.88f);
            const float CW=Card->GetSizeX()*Scale,CH=Card->GetSizeY()*Scale;
            HUD->DrawTexture(Card,(W-CW)*.5f,(H-CH)*.5f,CW,CH,0,0,1,1);
        }
        return;
    }
    if (bVisiting)
    {
        if (bSwitchPending) return;
        const TCHAR* Labels[]={bAnri?TEXT("切换至杏铃"):TEXT("切换至杏璃"),bUniform?(bAnri?TEXT("换上 OL 装"):TEXT("爱丽丝服")):TEXT("换上校服"),bNoShoes?TEXT("穿鞋"):TEXT("脱鞋"),TEXT("返回")};
        for (int32 I=-1;I<3;++I)
        {
            auto R=AnzuPanel::Control(W,H,I);
            float X=0,Y=0;
            HUD->GetOwningPlayerController()->GetMousePosition(X,Y);
            const bool Over=R.Contains(X,Y);
            HUD->DrawRect(Over?FLinearColor(.09f,.12f,.075f,.85f):Ink,R.X,R.Y,R.W,R.H);
            HUD->DrawRect(Over?Green:Milk,R.X,R.Y,3*S,R.H);
            Label(Labels[I+1],R.X+R.W*.5,R.Y+R.H*.5,1.f,Over?Green:Milk);
        }
        return;
    }
    if (bHiddenUI || (ReviewStep && !Figure->IsVisible() && !bMachine)) return;
    if (Menu->bShowFPS && RealtimeFPS>0)
    {
        HUD->DrawRect(FLinearColor(.019f,.025f,.026f,.54f),18*S,16*S,98*S,31*S);
        Label(FString::Printf(TEXT("%d FPS"),RealtimeFPS),67*S,31.5f*S,.91f,Milk);
    }
    if (InVehicle() && !bPhoto)
    {
#include "AnzuDriveHUD.inl"
        return;
    }
    if (bMachine)
    {
        HUD->DrawRect(Ink,W-304*S,30*S,276*S,95*S);
        HUD->DrawRect(Green,W-304*S,30*S,3*S,95*S);
        Label(Cabinet->Status(),W-166*S,58*S,1.04f,Milk);
        Label(FString::Printf(TEXT("贝雷帽 × %d     蝴蝶结 × %d"),Cabinet->Awards[0],Cabinet->Awards[1]),W-166*S,96*S,.85f,Milk);
        return;
    }
    if (QualityNotice>0) Label(AnzuGraphics::Names[AnzuGraphics::Safe(Detail)],W/2,65*S,1,Milk);
    if (bPhoto)
    {
        if (bGrid)
        {
            for (int32 I=1;I<=2;++I)
            {
                HUD->DrawRect(FLinearColor(1,1,1,.39f),W*I/3,0,1,H);
                HUD->DrawRect(FLinearColor(1,1,1,.39f),0,H*I/3,W,1);
            }
        }
        if (InVehicle() && ShutterFade<=0)
        {
            const FString Keys=Menu->Hint(EKeys::Enter)+TEXT("  拍照     ")+Menu->Hint(EKeys::L)+TEXT("  对准驾驶员     ")+Menu->Hint(EKeys::F2)+TEXT("  继续驾驶");
            float Width=0,Height=0;
            HUD->GetTextSize(Keys,Width,Height,Media->Font(),.88f*S);
            HUD->DrawRect(Ink,32*S,H-74*S,Width+34*S,44*S);
            Label(Keys,49*S+Width*.5f,H-52*S,.88f,Milk);
        }
        if (Menu->bCanInvite && ShutterFade<=0)
        {
            const float X=W-155*S,Y=H-53*S;
            HUD->DrawRect(Ink,X-123*S,Y-22*S,246*S,44*S);
            HUD->DrawRect(Green,X-123*S,Y-22*S,3*S,44*S);
            const auto KeyName=Menu->Hint(EKeys::B);
            Label(KeyName+TEXT("    ")+(Menu->PairPose?AnzuPair::Shots[Menu->PairPose].Label:TEXT("邀请杏璃合照")),X,Y,.89f,Milk);
        }
        if (ShutterFade>0) HUD->DrawRect(FLinearColor(1,1,1,.73f*ShutterFade/.3f),0,0,W,H);
        return;
    }
    const FString Hint=Nearby();
    if (!Hint.IsEmpty())
    {
        float TW,TH;
        HUD->GetTextSize(Hint,TW,TH,Media->Font(),.87f*S);
        const float Left=(W-TW)*.5f-38*S,Y=H-114*S;
        HUD->DrawRect(FLinearColor(.05f,.047f,.027f,.51f),Left,Y,TW+76*S,47*S);
        HUD->DrawRect(FLinearColor(.85f,.94f,.78f,.58f),Left,Y,2*S,47*S);
        Leaf(Left+23*S,Y+23*S,9*S,.72f,FLinearColor(.67f,.79f,.12f,1));
        Label(Hint,W*.5f+8*S,Y+24*S,.87f,Milk);
    }
}
