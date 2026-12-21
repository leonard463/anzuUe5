#include "AnzuGameMode.h"
#include "AnzuDistrict.h"
#include "AnzuGuide.h"
#include "AnzuData.h"
#include "AnzuMenu.h"
#include "Engine/AssetManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "RenderCommandFence.h"
#include "ShaderPipelineCache.h"

struct FAnzuLoading
{
    enum class EStep : uint8 { Cover, Request, Stream, Assemble, Pipelines, Complete };
    EAnzuEntry Destination;
    EStep Step=EStep::Cover;
    TSharedPtr<FJsonObject> Save;
    TSharedPtr<FStreamableHandle> Assets;
    FRenderCommandFence Submitted;
    uint32 Previous=0,Finished=0;
    bool bWasQuiet=false;
};

namespace AnzuLoading
{
    TArray<FSoftObjectPath> RequestedAssets(const AnzuData::FObject& Scene,bool bTitle,bool bCape,const AnzuData::FObject& Plan,int32 Quality)
    {
        TArray<FSoftObjectPath> Paths;
        if (bTitle)
        {
            const int32 Materials=Scene->GetArrayField(TEXT("materials")).Num();
            Paths.Reserve(Materials+7);
            for (const TCHAR* Name:{TEXT("M_AnriHair"),TEXT("M_AnriPins"),TEXT("M_AnriEyes"),TEXT("OfficeNylon"),TEXT("OfficeSilk"),TEXT("OfficePoplin"),TEXT("OfficeTwill")})
            {
                Paths.Emplace(FString::Printf(TEXT("/Game/Anzu/Materials/%s.%s"),Name,Name));
            }
            for (int32 Id=0;Id<Materials;++Id) Paths.Emplace(AnzuData::MaterialPath(Id));
            return Paths;
        }

        // Follow the area's static LOD0 selection. Skinning consumes .anz directly.
        const auto& Meshes=Scene->GetArrayField(TEXT("meshes"));
        TSet<int32> Seen;
        auto Need=[&](int32 Id)
        {
            if (Id<0 || Seen.Contains(Id)) return;
            Seen.Add(Id);
            Paths.Emplace(AAnzuDistrict::ShapePath(Id));
        };
        const auto& Nodes=Scene->GetArrayField(TEXT("nodes"));
        TBitArray<> Retired(false,Nodes.Num());
        if (Plan)
        {
            for (const auto& Id:Plan->GetArrayField(TEXT("retire"))) Retired[int32(Id->AsNumber())]=true;
            TSet<FString> Buildings;
            if (Plan->HasField(TEXT("traffic")))
            {
                for (const auto& Entry:Plan->GetArrayField(TEXT("library")))
                {
                    const FString Key=Entry->AsString();
                    if (Key.StartsWith(TEXT("SM_Yamate_"))) { Buildings.Add(Key); }
                }
                for (const auto& Entry:Plan->GetArrayField(TEXT("traffic")))
                {
                    const auto& Record=Entry->AsObject();
                    const FString Coat=Record->GetStringField(TEXT("paint"));
                    if (!Coat.IsEmpty()) { Buildings.Add(TEXT("MI_Bluff_")+Coat); }
                    FString Print;
                    if (Record->TryGetStringField(TEXT("wrap"),Print)) { Buildings.Add(TEXT("M_Vinyl_")+Print); }
                }
            }
            for (const auto& Entry:Plan->GetArrayField(TEXT("groups")))
            {
                const auto& Group=Entry->AsObject();
                const FString Key=Group->GetStringField(TEXT("asset"));
                if (Key.IsNumeric()) Need(AnzuGraphics::TreeMesh(FCString::Atoi(*Key),Quality));
                else Buildings.Add(Key);
                for (const auto& Slot:Group->GetArrayField(TEXT("finish")))
                {
                    const FString Coat=Slot->AsString();
                    if (!Coat.IsEmpty() && !Coat.IsNumeric()) Buildings.Add(TEXT("MI_Bluff_")+Coat);
                }
            }
            for (const auto& Key:Buildings) Paths.Emplace(TEXT("/Game/Anzu/Architecture/")+Key+TEXT(".")+Key);
            Paths.Emplace(TEXT("/Game/Anzu/Materials/M_YamateLeaf.M_YamateLeaf"));
        }
        for (int32 I=0;I<Nodes.Num();++I)
        {
            const auto& N=Nodes[I]->AsObject();
            const int32 Parent=N->GetIntegerField(TEXT("parent"));
            if (Parent>=0 && Retired[Parent]) Retired[I]=true;
            if (Retired[I]) continue;
            const int32 Id=N->GetIntegerField(TEXT("mesh"));
            if (Id<0 || Seen.Contains(Id) || N->GetIntegerField(TEXT("lod"))>0) continue;
            const FString Group=N->GetStringField(TEXT("group"));
            const bool Shared=Group==TEXT("Pig") || Group==TEXT("Toy");
            const bool Coast=Group==TEXT("Cape") || Group==TEXT("TowerDoor");
            const bool City=Group==TEXT("Park") || Group==TEXT("Book") || Group==TEXT("Crane")
                || Group==TEXT("Beret_Doll") || Group==TEXT("Ribbon_Doll");
            if (!(Shared || (bCape ? Coast : City)) || Meshes[Id]->AsObject()->GetBoolField(TEXT("skin"))) continue;
            Need(Id);
        }
        return Paths;
    }
}

void AAnzuWalker::StartLoading(EAnzuEntry Destination,TSharedPtr<FJsonObject> Data)
{
    Loading=MakeShared<FAnzuLoading>();
    Loading->Destination=Destination;
    Loading->Save=MoveTemp(Data);
    GetWorld()->GetGameViewport()->bDisableWorldRendering=true;
    Menu->LoadingFraction=0.f;
    Menu->LoadingStage=Destination==EAnzuEntry::Title ? TEXT("正在准备渲染资源") : TEXT("正在准备场景");
    Menu->LoadingCount.Reset();
    FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Fast);
}

void AAnzuWalker::PumpLoading()
{
    auto& Job=*Loading;
    using EStep=FAnzuLoading::EStep;
    const bool bTitle=Job.Destination==EAnzuEntry::Title;
    const bool bExcursion=Job.Destination==EAnzuEntry::Excursion;
    const bool bCape=bExcursion ? AnzuGuide::Stops[Menu->Destination].bCape : Job.Save && Job.Save->GetBoolField(TEXT("coast"));
    switch (Job.Step)
    {
    case EStep::Cover:
        // Present the cover before reading the scene index or registering components.
        Job.Step=EStep::Request;
        return;
    case EStep::Request:
    {
        if (bTitle) Scene=AnzuData::Read(TEXT("scene.json"));
        else ApplyTracing();
        PendingStreets.Reset();
        if (!bTitle && !bCape) PendingStreets=AnzuData::Read(TEXT("Yamate.json"));
        auto Paths=AnzuLoading::RequestedAssets(Scene,bTitle,bCape,PendingStreets,SceneQuality);
        Job.Assets=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
        Menu->LoadingStage=bTitle ? TEXT("正在载入材质") : bCape ? TEXT("正在载入爪木崎") : TEXT("正在载入横滨山手");
        Job.Step=EStep::Stream;
        return;
    }
    case EStep::Stream:
    {
        int32 Loaded=0,Requested=0;
        Job.Assets->GetLoadedCount(Loaded,Requested);
        Menu->LoadingFraction=.62f*Job.Assets->GetProgress();
        Menu->LoadingCount=FString::Printf(TEXT("%d / %d"),Loaded,Requested);
        if (!Job.Assets->HasLoadCompleted()) return;
        Menu->LoadingStage=bTitle ? TEXT("正在准备着色器") : TEXT("正在构建场景");
        Menu->LoadingCount.Reset();
        Job.Step=EStep::Assemble;
        return;
    }
    case EStep::Assemble:
        if (bTitle) TitleAssets=Job.Assets;
        else if (bExcursion) ArriveAtStop();
        else if (Job.Destination==EAnzuEntry::Visit) Command(TEXT("visit"));
        else Restore(Job.Save);
        Job.Submitted.BeginFence();
        Menu->LoadingFraction=.72f;
        Menu->LoadingStage=TEXT("正在预编译渲染管线");
        Job.Step=EStep::Pipelines;
        return;
    case EStep::Pipelines:
    {
        if (!Job.Submitted.IsFenceComplete()) return;
        // New requests can arrive after PostLoad and component registration.
        // The counter is authoritative. The bar is a monotonic stage estimate.
        const uint32 Pending=FShaderPipelineCache::NumPrecompilesRemaining();
        if (Job.Previous>Pending) Job.Finished+=Job.Previous-Pending;
        Job.Previous=Pending;
        if (Pending)
        {
            Job.bWasQuiet=false;
            Menu->LoadingCount=FString::Printf(TEXT("剩余 %u 项"),Pending);
            const float Ratio=float(Job.Finished)/float(Job.Finished+Pending);
            Menu->LoadingFraction=FMath::Max(Menu->LoadingFraction,.72f+.27f*Ratio);
            return;
        }
        Menu->LoadingCount.Reset();
        if (!Job.bWasQuiet)
        {
            Job.bWasQuiet=true;
            Job.Submitted.BeginFence();
            return;
        }
        Menu->LoadingStage=TEXT("准备完成");
        Menu->LoadingFraction=1.f;
        Job.Step=EStep::Complete;
        return;
    }
    case EStep::Complete:
        FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Background);
        if (!bTitle)
        {
            TitleAssets.Reset();
            GetWorld()->GetGameViewport()->bDisableWorldRendering=false;
        }
        FrameSampleStart=0.;
        FrameSampleCount=RealtimeFPS=0;
        Menu->LoadingFraction=-1.f;
        PendingStreets.Reset();
        Loading.Reset();
        return;
    }
}
