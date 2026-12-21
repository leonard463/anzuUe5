#include "AnzuDrive.h"
#include "AnzuData.h"
#include "AnzuGameMode.h"
#include "AnzuMenu.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/CommandLine.h"
#include "Serialization/MemoryReader.h"

namespace AnzuRoadAudio
{
    struct FClip
    {
        TArray<int16> PCM;

        bool Load(FMemoryReader& Reader,int32 Count)
        {
            if (Count<128 || Count>FAnzuDrive::AudioRate*5 ||
                Reader.TotalSize()-Reader.Tell()<Count*2) { return false; }
            PCM.SetNumUninitialized(Count);
            Reader.Serialize(PCM.GetData(),Count*2);
            return !Reader.IsError();
        }

        double Once(double& Cursor,double Rate) const
        {
            if (Cursor<0. || Cursor>=PCM.Num()) { return 0.; }
            const int32 I=int32(Cursor);
            const double Y=FMath::Lerp(double(PCM[I]),double(PCM[FMath::Min(I+1,PCM.Num()-1)]),Cursor-I);
            Cursor+=Rate;
            return Y;
        }

        double Periodic(double Turns) const
        {
            const double At=(Turns-FMath::FloorToDouble(Turns))*PCM.Num();
            const int32 I=FMath::Min(int32(At),PCM.Num()-1);
            return FMath::Lerp(double(PCM[I]),double(PCM[I+1<PCM.Num()?I+1:0]),At-I);
        }
    };

    struct FNote
    {
        int32 RPM=0,Cycles=0;
        FClip Low,High;

        double Mix(double Phase,double Power) const
        {
            const double T=Phase/Cycles;
            return FMath::Lerp(Low.Periodic(T),High.Periodic(T),Power);
        }
    };

    struct FEngine
    {
        FNote Notes[8];

        bool Load(FMemoryReader& Reader)
        {
            int32 Last=0;
            for (FNote& Note:Notes)
            {
                int32 Count=0;
                Reader << Note.RPM << Note.Cycles << Count;
                if (Note.RPM<=Last || Note.RPM>20000 || Note.Cycles<=0 || Note.Cycles>500 ||
                    !Note.Low.Load(Reader,Count) || !Note.High.Load(Reader,Count)) { return false; }
                Last=Note.RPM;
            }
            return true;
        }

        double Mix(double RPM,double Phase,double Power) const
        {
            int32 A=0;
            while (A<6 && RPM>Notes[A+1].RPM) { ++A; }
            const auto& Low=Notes[A];
            const auto& High=Notes[A+1];
            const double W=FMath::SmoothStep(double(Low.RPM),double(High.RPM),RPM);
            return FMath::Lerp(Low.Mix(Phase,Power),High.Mix(Phase,Power),W)*(1.+.48*W*(1.-W));
        }
    };

    struct FBank
    {
        FClip Latch,Shut,Crank,Jet;
        FEngine Motors[8];
        bool bReady=false;

        FBank()
        {
            bReady=Load();
            if (!bReady) { UE_LOG(LogTemp,Error,TEXT("Missing or invalid procedural motor bank")); }
        }

        bool Load()
        {
            TArray<uint8> Data;
            const FString File=AnzuData::Root()/TEXT("Engines/Motors.bank");
            if (!FFileHelper::LoadFileToArray(Data,*File) || Data.Num()<4 || FMemory::Memcmp(Data.GetData(),"ANZ2",4)!=0) { return false; }
            FMemoryReader Reader(Data);
            Reader.Seek(4);
            for (FClip* Clip:{&Latch,&Shut,&Crank,&Jet})
            {
                int32 Count=0;
                Reader << Count;
                if (!Clip->Load(Reader,Count)) { return false; }
            }
            for (auto& Motor:Motors)
            {
                if (!Motor.Load(Reader)) { return false; }
            }
            return Reader.AtEnd() && !Reader.IsError();
        }

        const FEngine& Select(const FString& Model) const
        {
            static const TCHAR* const Names[]={TEXT("Kei"),TEXT("Hybrid"),TEXT("Grand"),TEXT("Touring"),
                TEXT("Supra"),TEXT("GTB"),TEXT("SF26"),TEXT("RB22")};
            for (int32 I=0;I<UE_ARRAY_COUNT(Names);++I)
            {
                if (Model==Names[I]) { return Motors[I]; }
            }
            return Motors[1];
        }
    };
}

double FAnzuDrive::RenderAudio(TArrayView<int16> Samples,double Power)
{
    static const AnzuRoadAudio::FBank Bank;
    if (!Bank.bReady)
    {
        FMemory::Memzero(Samples.GetData(),Samples.Num()*sizeof(int16));
        return 0.;
    }
    auto& P=Playback;
    const auto& V=Car();
    const bool Jet=V.Kind==EAnzuVehicle::Chair;
    const bool Race=V.Kind==EAnzuVehicle::Formula;
    const bool Leaving=Phase==EAnzuDriveState::Leave;
    if (Leaving && !P.bLeft)
    {
        P.Latch=P.Shut=P.Ignition=-1.;
        P.bLeft=true;
    }
    const auto& Engine=Bank.Select(V.Model);
    const double Progress=Phase==EAnzuDriveState::Run?1.:Leaving?1.-Transfer:Transfer;
    if (V.HasDoor() && P.Latch<0. && Progress>=(Leaving?.033:.083)) { P.Latch=0.; }
    if (V.HasDoor() && P.Shut<0. && Progress>=(Leaving?.808:.902)) { P.Shut=0.; }
    if (!Leaving && !Jet && P.Ignition<0. && Progress>=(V.HasDoor()?.848:.885)) { P.Ignition=0.; }
    const int32 Current=Gear();
    if (Current>P.LastGear && P.LastGear>0) { P.ShiftCut=1.; }
    P.LastGear=Current;
    const double Target=Jet?Nitro:FMath::Clamp((Revs()-.04)/.96,0.,1.);
    const double Force=Leaving?0.:FMath::Clamp(Power,0.,1.);
    const double Cutoff=View==EAnzuView::Chase || !V.HasDoor()?.78:.39;
    const double DoorRate=V.Model==TEXT("Kei")?1.12:V.Model==TEXT("Grand")?.87:V.Kind==EAnzuVehicle::Sports?1.045:1.;
    const double Idle=Jet?1550.:double(Engine.Notes[0].RPM);
    const double Limit=Jet?7650.:double(Engine.Notes[7].RPM);
    const double Intake=Race?.00145:V.Kind==EAnzuVehicle::Sports?.00105:.00072;
    const double Gain=Race?.91:V.Kind==EAnzuVehicle::Sports?.87:.71;
    for (int16& Sample:Samples)
    {
        P.Rev+=(Target-P.Rev)*(P.Rev>Target?.0011:Intake);
        P.Load+=(Force-P.Load)*.00085;
        const double RPM=FMath::Lerp(Idle,Limit,P.Rev);
        double Raw;
        if (Jet)
        {
            P.BoostPhase+=(.64+.73*P.Rev)*.5/AudioRate;
            Raw=Bank.Jet.Periodic(P.BoostPhase);
        }
        else
        {
            const double Starter=Bank.Crank.Once(P.Ignition,Race?1.42:DoorRate);
            const double Fire=Leaving?0.:FMath::SmoothStep(.21,.48,P.Ignition/AudioRate);
            P.Fade+=(Fire-P.Fade)*(Leaving?.00047:.0016);
            P.Cycles+=RPM/(120.*AudioRate);
            const double PowerMix=P.Load*(1.-.72*P.ShiftCut);
            const double EngineLevel=.31+.4*PowerMix+.26*P.Rev;
            const double EngineMix=Engine.Mix(RPM,P.Cycles,PowerMix)*P.Fade*EngineLevel;
            P.ShiftCut=FMath::Max(0.,P.ShiftCut-(Race?19.:10.)/AudioRate);
            const double Open=Bank.Latch.Once(P.Latch,DoorRate);
            const double Close=Bank.Shut.Once(P.Shut,DoorRate);
            Raw=Gain*EngineMix+.51*Starter+.53*Open+.57*Close;
        }
        P.Filter+=(Raw-P.Filter)*Cutoff;
        Sample=int16(P.Filter/FMath::Sqrt(1.+FMath::Square(P.Filter/14700.)));
    }
    return FMath::Lerp(Idle,Limit,P.Rev);
}

void FAnzuDrive::Quiet()
{
    if (Motor.IsValid())
    {
        Motor->Stop();
        Motor->DestroyComponent();
    }
    Motor.Reset();
    Wave.Reset();
}

void FAnzuDrive::Audio(AAnzuWalker& Walker,double Power)
{
    const auto& V=Car();
    if (!V.IsCar() && V.Kind!=EAnzuVehicle::Chair) { return; }
    if (FParse::Param(FCommandLine::Get(),TEXT("nosound")) || Walker.ReviewStep || Walker.BootFrame) { return; }
    const bool bJet=V.Kind==EAnzuVehicle::Chair;
    if (!Motor.IsValid())
    {
        auto* Component=NewObject<UAudioComponent>(&Walker);
        Component->bAutoActivate=false;
        Component->bIsUISound=false;
        Component->bAllowSpatialization=false;
        auto* Engine=NewObject<USoundWaveProcedural>(Component);
        Engine->SetSampleRate(AudioRate);
        Engine->NumChannels=1;
        Engine->Duration=INDEFINITELY_LOOPING_DURATION;
        Engine->bLooping=false;
        Component->SetSound(Engine);
        Component->RegisterComponent();
        Motor=Component;
        Wave=Engine;
    }
    if (!Wave.IsValid()) { return; }
    Motor->SetVolumeMultiplier(Walker.Menu->EngineVolume*(bJet?BoostEffect():.78f));
    if (Wave->GetAvailableAudioByteCount()/2<1792)
    {
        TArray<int16,TInlineAllocator<4096>> Samples;
        const int32 Count=FMath::Clamp(3072-Wave->GetAvailableAudioByteCount()/2,1,3072);
        Samples.SetNumUninitialized(Count);
        RenderAudio(MakeArrayView(Samples),Power);
        Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    }
    if (!Motor->IsPlaying()) { Motor->Play(); }
}
