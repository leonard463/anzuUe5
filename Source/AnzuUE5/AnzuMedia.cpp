#include "AnzuMedia.h"
#include "ImageUtils.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Fonts/CompositeFont.h"

FString FAnzuMedia::Root()
{
    return FPaths::ProjectContentDir()/TEXT("AnzuData/Media");
}

void FAnzuMedia::Init(AActor* Actor)
{
    Owner=Actor;
    bSilent=FParse::Param(FCommandLine::Get(),TEXT("nosound")) || FParse::Param(FCommandLine::Get(),TEXT("AnzuReview")) || FParse::Param(FCommandLine::Get(),TEXT("AnzuCheckBoot"));
    for (const TCHAR* Id:{TEXT("vend_select"),TEXT("vend_kick"),TEXT("vend_drop"),TEXT("vend_open"),TEXT("vend_sip"),
        TEXT("park"),TEXT("cape"),TEXT("gearbell"),TEXT("aim"),TEXT("alice"),TEXT("bunnyStart"),TEXT("double"),TEXT("fire"),TEXT("photo"),TEXT("pray"),TEXT("push"),TEXT("rail"),TEXT("uniform"),TEXT("wave"),TEXT("conf"),TEXT("main"),TEXT("over"),TEXT("sub"),
        TEXT("anri_aim"),TEXT("anri_fire"),TEXT("anri_pray"),TEXT("anri_bunnyStart"),TEXT("anri_wave"),TEXT("anri_photo"),TEXT("anri_double"),TEXT("anri_push"),TEXT("anri_rail"),TEXT("anri_uniform"),TEXT("anri_office"),TEXT("anri_toast"),TEXT("anri_photoStart"),TEXT("anri_lineUp")})
    {
        FString Path=FString::Printf(TEXT("/Game/Anzu/Sound/S_%s.S_%s"),Id,Id);
        if (auto* Wave=LoadObject<USoundWave>(nullptr,*Path)) Sounds.Add(Id,TStrongObjectPtr<USoundWave>(Wave));
        else UE_LOG(LogTemp,Error,TEXT("Anzu missing audio %s"),Id);
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu media %d audio assets"),Sounds.Num());
    if (bSilent) return;
    for (int32 I=0;I<3;++I)
    {
        auto* Channel=NewObject<UAudioComponent>(Actor);
        Channel->bAutoActivate=false;
        Channel->bAutoDestroy=false;
        Channel->bIsUISound=true;
        Channel->RegisterComponent();
        Channels[I]=Channel;
        if (I<2)
        {
            Channel->SetSound(Sounds.FindRef(I?TEXT("cape"):TEXT("park")).Get());
            Channel->SetVolumeMultiplier(I?0.001f:.3f);
            Channel->Play();
        }
    }
}

UTexture2D* FAnzuMedia::Image(const FString& Name)
{
    if (auto* T=Images.Find(Name)) return T->Get();
    FString File=Name;
    if (!File.EndsWith(TEXT(".png"))) File+=TEXT(".png");
    if (FPaths::IsRelative(File) && !File.StartsWith(TEXT("..")))
    {
        FString Folder=Root()/TEXT("Clover");
        File=FPaths::FileExists(Folder/File)?Folder/File:Root()/File;
    }
    TArray64<uint8> Bytes;
    UTexture2D* ImageData=FFileHelper::LoadFileToArray(Bytes,*File)?FImageUtils::ImportBufferAsTexture2D(Bytes):nullptr;
    if (!ImageData) UE_LOG(LogTemp,Warning,TEXT("Anzu image missing %s"),*Name);
    Images.Add(Name,TStrongObjectPtr<UTexture2D>(ImageData));
    return ImageData;
}

UFont* FAnzuMedia::Font()
{
    if (!Typeface.IsValid())
    {
        Typeface.Reset(NewObject<UFont>());
        Typeface->FontCacheType=EFontCacheType::Runtime;
        Typeface->LegacyFontSize=16;
        auto& Face=Typeface->GetMutableInternalCompositeFont();
        const FString Dir=FPaths::EngineContentDir()/TEXT("Slate/Fonts");
        Face.DefaultTypeface.Fonts.Emplace(FName(TEXT("Regular")),Dir/TEXT("Roboto-Regular.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        auto& Han=Face.SubTypefaces.AddDefaulted_GetRef();
        Han.Typeface.Fonts.Emplace(FName(TEXT("Regular")),Dir/TEXT("DroidSansFallback.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        Han.CharacterRanges.Add(FInt32Range::Inclusive(0x2E80,0xA4CF));
        Han.CharacterRanges.Add(FInt32Range::Inclusive(0xF900,0xFFEF));
    }
    return Typeface.Get();
}

void FAnzuMedia::Sound(const FString& Name)
{
    if (bSilent || MenuLevel<=0) return;
    if (auto* S=Sounds.Find(Name)) UGameplayStatics::PlaySound2D(Owner.Get(),S->Get(),MenuLevel);
}

void FAnzuMedia::SetAnri(bool bEnable)
{
    if (bAnri==bEnable) return;
    bAnri=bEnable;
    if (auto* Voice=Channels[2].Get())
    {
        Voice->Stop();
        Voice->SetSound(nullptr);
    }
}

void FAnzuMedia::Say(const FString& Name)
{
    if (bSilent || VoiceLevel<=0) return;
    if (Name==TEXT("photo") && Channels[2]->IsPlaying())
    {
        const auto* Playing=Channels[2]->GetSound();
        if (Playing==Sounds.FindRef(TEXT("anri_photoStart")).Get() ||
            Playing==Sounds.FindRef(TEXT("anri_lineUp")).Get()) return;
    }
    const FString Id=bAnri ? FString(TEXT("anri_"))+Name : Name;
    if (auto* S=Sounds.Find(Id))
    {
        Channels[2]->SetSound(S->Get());
        Channels[2]->SetVolumeMultiplier(VoiceLevel);
        Channels[2]->Play();
    }
}

void FAnzuMedia::Mix(bool bCape,float Bgm,float Speech,float Ui,float Dt)
{
    if (bSilent) return;
    Transition=FMath::FInterpConstantTo(Transition,bCape?1.f:0.f,Dt,1.2f);
    for (int32 I=0;I<2;++I)
    {
        const float Weight=I?Transition:1-Transition;
        Channels[I]->SetVolumeMultiplier(Weight*Bgm);
        Channels[I]->SetPaused(Weight*Bgm<=0);
        if (Weight*Bgm>0 && !Channels[I]->IsPlaying()) Channels[I]->Play();
    }
    MenuLevel=Ui;
    VoiceLevel=Speech;
    Channels[2]->SetVolumeMultiplier(Speech);
}

void FAnzuMedia::Stop()
{
    for (auto& C:Channels) if (C.IsValid()) C->Stop();
}
