#include "AnzuMedia.h"
#include "ImageUtils.h"
#include "Engine/World.h"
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
    const TCHAR* ShoeSounds[]={TEXT("heel_walk"),TEXT("heel_run"),TEXT("loafer_walk"),
                               TEXT("loafer_run"),TEXT("sock_walk"),TEXT("sock_run")};
    const TCHAR* Surfaces[]={TEXT(""),TEXT("_wood"),TEXT("_grass")};
    static_assert(UE_ARRAY_COUNT(ShoeSounds)*UE_ARRAY_COUNT(Surfaces)+1==UE_ARRAY_COUNT(Steps));
    int32 Ready=0;
    for (int32 Bank=0;Bank<int32(UE_ARRAY_COUNT(Steps));++Bank)
    {
        const FString Sample=Bank==18?FString(TEXT("water")):FString(ShoeSounds[Bank%6])+Surfaces[Bank/6];
        for (int32 N=0;N<4;++N)
        {
            const FString Id=FString::Printf(TEXT("S_step_%s_%d"),*Sample,N);
            const FString Path=FString::Printf(TEXT("/Game/Anzu/Sound/%s.%s"),*Id,*Id);
            if (auto* Clip=LoadObject<USoundWave>(nullptr,*Path))
            {
                Steps[Bank][N].Reset(Clip);
                ++Ready;
            }
            else UE_LOG(LogTemp,Error,TEXT("Anzu missing audio %s"),*Id);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu footstep samples %d"),Ready);
    for (int32 Layer=0;Layer<2;++Layer)
    {
        for (int32 Take=0;Take<4;++Take)
        {
            const FString Id=FString::Printf(TEXT("S_wade_%s_%d"),Layer?TEXT("deep"):TEXT("shallow"),Take);
            const FString Path=FString::Printf(TEXT("/Game/Anzu/Sound/%s.%s"),*Id,*Id);
            if (auto* Clip=LoadObject<USoundWave>(nullptr,*Path)) Wading[Layer][Take].Reset(Clip);
            else UE_LOG(LogTemp,Error,TEXT("Anzu missing wading sound %s"),*Id);
        }
    }
    const TCHAR* SlideFloors[]={TEXT("paving"),TEXT("wood"),TEXT("grass")};
    const TCHAR* Layers[]={TEXT("heel"),TEXT("loafer"),TEXT("sock"),TEXT("water")};
    static_assert(UE_ARRAY_COUNT(SlideFloors)==UE_ARRAY_COUNT(Slides));
    static_assert(UE_ARRAY_COUNT(Layers)==UE_ARRAY_COUNT(Slides[0]));
    int32 SlideCount=0;
    for (int32 Floor=0;Floor<int32(UE_ARRAY_COUNT(Slides));++Floor)
    {
        for (int32 Layer=0;Layer<int32(UE_ARRAY_COUNT(Layers));++Layer)
        {
            for (int32 Take=0;Take<int32(UE_ARRAY_COUNT(Slides[0][0]));++Take)
            {
                const FString Id=FString::Printf(TEXT("S_slide_%s_%s_%d"),Layers[Layer],SlideFloors[Floor],Take);
                const FString Path=FString::Printf(TEXT("/Game/Anzu/Sound/%s.%s"),*Id,*Id);
                if (auto* Clip=LoadObject<USoundWave>(nullptr,*Path))
                {
                    Slides[Floor][Layer][Take].Reset(Clip);
                    ++SlideCount;
                }
                else
                {
                    UE_LOG(LogTemp,Error,TEXT("Anzu missing slide sound %s"),*Id);
                }
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu slide samples %d"),SlideCount);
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

void FAnzuMedia::Footstep(int32 Side,float Speed,bool bUniform,bool bShoeless,EAnzuFloor Floor,float Wet,float DepthCm)
{
    if (bSilent || !Owner.IsValid() || MenuLevel<=0.f || Side<0 || Side>=2) return;
    const double Now=Owner->GetWorld()->GetTimeSeconds();
    if (Now>=LastStepAt && Now-LastStepAt<.144) return;
    LastStepAt=Now;
    const bool bRun=Speed>390.f;
    const int32 Bank=6*int32(Floor)+(bShoeless?4:bUniform?2:0)+int32(bRun);
    const int32 Variant=StepRandom.RandRange(0,2);
    const int32 Other=LastTake[1-Side];
    const int32 N=(Other>=0 && Variant>=Other)?Variant+1:Variant;
    LastTake[Side]=N;
    const float Effort=FMath::SmoothStep(24.f,155.f,Speed);
    const float SurfaceLevel=Floor==EAnzuFloor::Grass?.78f:Floor==EAnzuFloor::Boards?.87f:1.f;
    const float Volume=MenuLevel*SurfaceLevel*(bShoeless?.47f:bUniform?.92f:1.f)*
        (bRun?.334f:.292f)*Effort*StepRandom.FRandRange(.93f,1.f);
    const float Pitch=(Side?.982f:1.015f)*StepRandom.FRandRange(.968f,1.032f);
    const float Submerged=FMath::SmoothStep(0.f,9.f,DepthCm);
    const float Deep=FMath::SmoothStep(9.f,45.f,DepthCm);
    if (auto* Sole=Steps[Bank][N].Get())
    {
        const float Damping=1.f-Submerged*(.74f+.19f*Deep);
        UGameplayStatics::PlaySound2D(Owner.Get(),Sole,Volume*Damping,Pitch);
    }
    if (DepthCm>0.f)
    {
        // Water displaced by a foot is audible even without a shoe. Crossfade
        // the two depths at constant power and skip the wet pavement layer.
        const float Gain=MenuLevel*Effort*(bRun?.258f:.195f)*(bShoeless?.91f:1.f)*
            FMath::Lerp(.36f,1.f,Submerged)*StepRandom.FRandRange(.93f,1.f);
        const float Rate=Pitch*(bRun?1.12f:1.f);
        auto Splash=[&](USoundWave* Clip,float Weight)
        {
            if (Clip && Weight>.001f)
                UGameplayStatics::PlaySound2D(Owner.Get(),Clip,Gain*FMath::Sqrt(Weight),Rate);
        };
        Splash(Wading[0][N].Get(),1.f-Deep);
        Splash(Wading[1][(N+2)%4].Get(),Deep);
    }
    else if (Wet>.025f && Floor!=EAnzuFloor::Boards)
    {
        const float Splash=(bRun?.23f:.16f)*Wet*(bShoeless?.54f:1.f)*(Floor==EAnzuFloor::Grass?.53f:1.f);
        if (auto* Drop=Steps[18][(N+Side)%4].Get())
            UGameplayStatics::PlaySound2D(Owner.Get(),Drop,Volume*Splash,StepRandom.FRandRange(.89f,1.13f));
    }
}

namespace
{
    void FadeSlideLayer(TWeakObjectPtr<UAudioComponent>& Channel)
    {
        if (auto* Audio=Channel.Get())
        {
            Audio->FadeOut(.042f,0.f);
        }
        Channel.Reset();
    }
}

void FAnzuMedia::StopSlide()
{
    if (SlideBank==INDEX_NONE) { return; }
    FadeSlideLayer(Friction);
    FadeSlideLayer(Water);
    SlideBank=INDEX_NONE;
}

void FAnzuMedia::UpdateSlide(float Age,float Speed,bool bUniform,bool bShoeless,EAnzuFloor Floor,float Clouds,float Wet)
{
    if (bSilent || !Owner.IsValid() || MenuLevel<=0.f || Speed<35.f)
    {
        StopSlide();
        return;
    }
    const int32 Surface=int32(Floor);
    const int32 Sole=bShoeless?2:(bUniform?1:0);
    const int32 Bank=Surface*3+Sole;
    const bool bNew=SlideBank==INDEX_NONE;
    const bool bCrossing=!bNew && SlideBank!=Bank;
    if (bNew)
    {
        SlideTake=1-SlideTake;
        SlidePitch=StepRandom.FRandRange(.981f,1.014f);
    }
    if (bCrossing)
    {
        FadeSlideLayer(Friction);
        if (SlideBank/3!=Surface) { FadeSlideLayer(Water); }
    }
    SlideBank=Bank;
    const float SpeedGain=FMath::SmoothStep(35.f,420.f,Speed);
    const float SurfaceGain=Floor==EAnzuFloor::Grass?.8f:(Floor==EAnzuFloor::Boards?.85f:1.f);
    const float ShoeGain=(bUniform && !bShoeless)?.89f:1.f;
    const float Base=.25f*MenuLevel*SurfaceGain*ShoeGain*SpeedGain;
    const float Dry=Base*(1.f-.31f*Wet-.055f*Clouds);
    const float Spray=Base*Wet*(Floor==EAnzuFloor::Grass?.44f:.68f);
    const float Cutoff=FMath::Lerp(bShoeless?6200.f:14500.f,bShoeless?3250.f:4950.f,Clouds)*(1.f-.27f*Wet);
    auto Layer=[&](TWeakObjectPtr<UAudioComponent>& Channel,int32 Sample,float Gain,float Filter)
    {
        if (Gain<=.00005f)
        {
            FadeSlideLayer(Channel);
            return;
        }
        if (auto* Audio=Channel.Get())
        {
            Audio->SetVolumeMultiplier(Gain);
            Audio->SetLowPassFilterFrequency(Filter);
            return;
        }
        USoundWave* Wave=Slides[Surface][Sample][SlideTake].Get();
        if (!Wave || Age>.805f) { return; }
        if (auto* Audio=UGameplayStatics::CreateSound2D(Owner.Get(),Wave,Gain,SlidePitch))
        {
            Channel=Audio;
            Audio->SetLowPassFilterEnabled(true);
            Audio->SetLowPassFilterFrequency(Filter);
            Audio->FadeIn(Age<.01f?.004f:.036f,1.f,Age*SlidePitch);
        }
    };
    Layer(Friction,Sole,Dry,Cutoff);
    Layer(Water,3,Spray,11500.f);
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
    StopSlide();
    for (auto& C:Channels) if (C.IsValid()) C->Stop();
}
