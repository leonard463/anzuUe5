#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"

class FAnzuMedia
{
public:
    static FString Root();
    void Init(AActor* Actor);
    UTexture2D* Image(const FString& Name);
    UFont* Font();
    void Sound(const FString& Name);
    void SetAnri(bool bEnable);
    void Say(const FString& Name);
    void Mix(bool bCape,float Bgm,float Speech,float Ui,float Dt);
    int32 SoundCount() const { return Sounds.Num(); }
    void Stop();
private:
    TMap<FString,TStrongObjectPtr<UTexture2D>> Images;
    TMap<FString,TStrongObjectPtr<USoundWave>> Sounds;
    TStrongObjectPtr<UFont> Typeface;
    TWeakObjectPtr<AActor> Owner;
    TWeakObjectPtr<UAudioComponent> Channels[3];
    float Transition=0,MenuLevel=.38f,VoiceLevel=.85f;
    bool bSilent=false,bAnri=false;
};
