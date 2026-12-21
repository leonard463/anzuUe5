#include "AnzuPad.h"
#include "AnzuMenu.h"
#include "Dom/JsonObject.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"

const TArray<FKey>& FAnzuPad::Buttons()
{
    static const TArray<FKey> Keys={
        EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Top,
        EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,
        EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_LeftThumbstick,EKeys::Gamepad_RightThumbstick
    };
    return Keys;
}

const TArray<FKey>& FAnzuPad::Actions(bool Drive)
{
    static const TArray<FKey> Feet={EKeys::SpaceBar,EKeys::C,EKeys::F,EKeys::B,EKeys::Q,EKeys::LeftShift,
        EKeys::M,EKeys::F2,EKeys::T,EKeys::F6,EKeys::N,EKeys::E};
    static const TArray<FKey> Car={EKeys::SpaceBar,EKeys::RightMouseButton,EKeys::F,EKeys::V,
        EKeys::B,EKeys::LeftShift,EKeys::R,EKeys::H};
    return Drive?Car:Feet;
}

FString FAnzuPad::Name(FKey Button)
{
    const TCHAR* const Names[]={TEXT("A"),TEXT("B"),TEXT("X"),TEXT("Y"),TEXT("LB"),TEXT("RB"),TEXT("十字上"),TEXT("十字下"),
        TEXT("十字左"),TEXT("十字右"),TEXT("L3"),TEXT("R3")};
    const int32 I=Buttons().Find(Button);
    if (I!=INDEX_NONE) { return Names[I]; }
    if (Button==EKeys::Gamepad_LeftTrigger) { return TEXT("LT"); }
    if (Button==EKeys::Gamepad_RightTrigger) { return TEXT("RT"); }
    if (Button==EKeys::Gamepad_Special_Left) { return TEXT("View"); }
    if (Button==EKeys::Gamepad_Special_Right) { return TEXT("Menu"); }
    return {};
}

FAnzuPad::FAnzuPad()
{
    Reset();
}

void FAnzuPad::Reset()
{
    Walk=Buttons();
    Vehicle=Buttons();
    MoveDead=.15f;
    LookDead=.14f;
    TriggerDead=.05f;
    Turn=Sensitivity=1.f;
    bInvert=bSwap=false;
}

void FAnzuPad::Assign(bool Drive,int32 Slot,FKey Button)
{
    TArray<FKey>& Layout=Drive?Vehicle:Walk;
    const int32 Old=Layout.Find(Button);
    if (Actions(Drive).IsValidIndex(Slot) && Old!=INDEX_NONE) { Layout.Swap(Slot,Old); }
}

FKey FAnzuPad::Binding(bool Drive,int32 Slot) const
{
    const auto& Layout=Drive?Vehicle:Walk;
    return Layout.IsValidIndex(Slot)?Layout[Slot]:EKeys::Invalid;
}

FKey FAnzuPad::Match(FKey Action) const
{
    if (Action==EKeys::Escape) { return EKeys::Gamepad_Special_Right; }
    if (Action==EKeys::Tab) { return EKeys::Gamepad_Special_Left; }
    if (bPhoto)
    {
        static const TArray<FKey> Studio={EKeys::SpaceBar,EKeys::C,EKeys::Enter,EKeys::E,EKeys::Q,EKeys::LeftShift,
            EKeys::R,EKeys::F2,EKeys::X,EKeys::B,EKeys::L,EKeys::H};
        const int32 I=Studio.Find(Action);
        return I!=INDEX_NONE?Buttons()[I]:EKeys::Invalid;
    }
    if (!bDriving && Action==EKeys::RightMouseButton) { return EKeys::Gamepad_LeftTrigger; }
    if (!bDriving && Action==EKeys::LeftMouseButton) { return EKeys::Gamepad_RightTrigger; }
    return Binding(bDriving,Actions(bDriving).Find(Action));
}

FKey FAnzuPad::Hit(APlayerController* PC) const
{
    for (FKey K:Buttons())
    {
        if (PC->WasInputKeyJustPressed(K)) { return K; }
    }
    return EKeys::Invalid;
}

void FAnzuPad::Load(const FJsonObject& Data)
{
    const auto Read=[&](const TCHAR* K,float& V,float Min,float Max)
    {
        if (Data.TryGetNumberField(K,V)) { V=FMath::Clamp(V,Min,Max); }
    };
    Read(TEXT("padLeft"),MoveDead,0.f,.45f);
    Read(TEXT("padRight"),LookDead,0.f,.45f);
    Read(TEXT("padTrigger"),TriggerDead,0.f,.35f);
    Read(TEXT("padLook"),Sensitivity,.2f,3.f);
    Read(TEXT("padSteer"),Turn,.4f,1.8f);
    Data.TryGetBoolField(TEXT("padInvert"),bInvert);
    Data.TryGetBoolField(TEXT("padSwap"),bSwap);
    for (const bool Drive:{false,true})
    {
        for (int32 I=0;I<Actions(Drive).Num();++I)
        {
            FString Saved;
            if (Data.TryGetStringField((Drive?TEXT("drive_"):TEXT("walk_"))+Actions(Drive)[I].ToString(),Saved))
            {
                Assign(Drive,I,FKey(FName(*Saved)));
            }
        }
    }
}

void FAnzuPad::Save(FJsonObject& Data) const
{
    Data.SetNumberField(TEXT("padLeft"),MoveDead);
    Data.SetNumberField(TEXT("padRight"),LookDead);
    Data.SetNumberField(TEXT("padTrigger"),TriggerDead);
    Data.SetNumberField(TEXT("padLook"),Sensitivity);
    Data.SetNumberField(TEXT("padSteer"),Turn);
    Data.SetBoolField(TEXT("padInvert"),bInvert);
    Data.SetBoolField(TEXT("padSwap"),bSwap);
    for (const bool Drive:{false,true})
    {
        for (int32 I=0;I<Actions(Drive).Num();++I)
        {
            Data.SetStringField((Drive?TEXT("drive_"):TEXT("walk_"))+Actions(Drive)[I].ToString(),Binding(Drive,I).ToString());
        }
    }
}

void FAnzuPad::Axes(FVector2D Left,FVector2D Right,float LT,float RT,float Dt)
{
    const auto Radial=[](const FVector2D& V,double Dead)
    {
        const double Size=V.Size();
        return Size<=Dead+1.e-6?FVector2D::ZeroVector:V*(FMath::Min(1.,(Size-Dead)/(1.-Dead))/Size);
    };
    Move=Radial(Left,MoveDead);
    const FVector2D Aim=Radial(Right,LookDead);
    const double Seconds=FMath::Clamp(double(Dt),0.,.065);
    Look=Aim*(Seconds*845.*Sensitivity*(.34+.66*Aim.Size()));
    Look.Y*=bInvert?-.78:.78;
    const auto Pedal=[&](float Pressure)
    {
        return FMath::Clamp((Pressure-TriggerDead)/(1.f-TriggerDead),0.f,1.f);
    };
    const double Pull=Pedal(RT)-Pedal(LT);
    Zoom=float(Pull*Seconds*8.);
    Throttle=Pull*(bSwap?-1.:1.);
    Steer=FMath::Sign(Move.X)*FMath::Pow(FMath::Abs(Move.X),1.40/Turn);
}

void FAnzuPad::Poll(APlayerController* PC,float Dt,bool Driving,bool Photo)
{
    bDriving=Driving;
    bPhoto=Photo;
    const auto Raw=[&](FKey K){ return PC->PlayerInput?PC->PlayerInput->GetRawKeyValue(K):0.f; };
    Axes({Raw(EKeys::Gamepad_LeftX),Raw(EKeys::Gamepad_LeftY)},{Raw(EKeys::Gamepad_RightX),Raw(EKeys::Gamepad_RightY)},
         Raw(EKeys::Gamepad_LeftTriggerAxis),Raw(EKeys::Gamepad_RightTriggerAxis),Dt);
    if (!Move.IsNearlyZero() || !Look.IsNearlyZero() || FMath::Abs(Throttle)>.001 || Hit(PC).IsValid() ||
        PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
    {
        bUsing=true;
    }
    else if (bUsing)
    {
        float DX=0,DY=0;
        PC->GetInputMouseDelta(DX,DY);
        if (FMath::Abs(DX)+FMath::Abs(DY)>.1f || PC->WasInputKeyJustPressed(EKeys::AnyKey) ||
            FMath::Abs(Raw(EKeys::MouseWheelAxis))>.001f) { bUsing=false; }
    }
}

bool FAnzuMenu::Press(APlayerController* PC,FKey K) const
{
    const FKey Button=Pad.Match(K);
    return PC->WasInputKeyJustPressed(Key(K)) || (Button.IsValid() && PC->WasInputKeyJustPressed(Button));
}

bool FAnzuMenu::Held(APlayerController* PC,FKey K) const
{
    const FKey Button=Pad.Match(K);
    return PC->IsInputKeyDown(Key(K)) || (Button.IsValid() && PC->IsInputKeyDown(Button));
}

FString FAnzuMenu::Hint(FKey K) const
{
    const FKey Button=Pad.Match(K);
    if (Pad.bUsing && Button.IsValid()) { return FAnzuPad::Name(Button); }
    return Key(K).GetDisplayName().ToString();
}
