#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"

enum class EAnzuFloor : uint8 { Paving, Boards, Grass };

class FAnzuMedia
{
public:
    static FString Root();
    void Init(AActor* Actor);
    UTexture2D* Image(const FString& Name);
    UFont* Font();
    void Sound(const FString& Name);
    void Footstep(int32 Side,float Speed,bool bUniform,bool bShoeless,EAnzuFloor Floor,float Wet,float DepthCm);
    void UpdateSlide(float Age,float Speed,bool bUniform,bool bShoeless,EAnzuFloor Floor,float Clouds,float Wet);
    void StopSlide();
    void SetAnri(bool bEnable);
    void Say(const FString& Name);
    void Mix(bool bCape,float Bgm,float Speech,float Ui,float Dt);
    int32 SoundCount() const { return Sounds.Num(); }
    void Stop();
private:
    TMap<FString,TStrongObjectPtr<UTexture2D>> Images;
    TMap<FString,TStrongObjectPtr<USoundWave>> Sounds;
    TStrongObjectPtr<USoundWave> Steps[19][4];
    TStrongObjectPtr<USoundWave> Wading[2][4];
    TStrongObjectPtr<USoundWave> Slides[3][4][2];
    TWeakObjectPtr<UAudioComponent> Friction,Water;
    int32 SlideBank=INDEX_NONE;
    int32 SlideTake=0;
    float SlidePitch=1.f;
    FRandomStream StepRandom{11079};
    int32 LastTake[2]={INDEX_NONE,INDEX_NONE};
    double LastStepAt=-1.;
    TStrongObjectPtr<UFont> Typeface;
    TWeakObjectPtr<AActor> Owner;
    TWeakObjectPtr<UAudioComponent> Channels[3];
    float Transition=0,MenuLevel=.38f,VoiceLevel=.85f;
    bool bSilent=false,bAnri=false;
};
