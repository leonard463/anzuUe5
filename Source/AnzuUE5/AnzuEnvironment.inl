#include "GPUProfiler.h"
#include "HAL/FileManager.h"

namespace AnzuEnvironment
{
    static bool Enabled()
    {
        static const bool bCapture=FParse::Param(FCommandLine::Get(),TEXT("AnzuEnvironmentReview"));
        return bCapture;
    }

    struct FCamera
    {
        const TCHAR* Name;
        FVector Eye,Target;
        float FOV;
        int32 Weather=0;
        bool bCharacter=false;
    };
    static const FCamera Cameras[]={
        {TEXT("Meadow"),{-5975,-34935,-541},{-5970,-35700,-557},75},
        {TEXT("BenchFront"),{-5930,-35088,-567},{-5980,-35571,-558},83},
        {TEXT("Sidewalk"),{-4850,-35000,-591},{-5475,-35788,-568},77},
        {TEXT("Orchard"),{-7160,-34910,-515},{-5895,-35600,-576},82},
        {TEXT("RoadWall"),{-6590,-35040,2770},{-6590,-35045,-680},83},
        {TEXT("Pool"),{-232,-1320,85},{440,-1680,88},62},
        {TEXT("Water"),{180,-1870,22},{440,-1680,-14},70},
        {TEXT("Paving"),{-315,-1840,64},{37,-1710,-77},64},
        {TEXT("Plaza"),{654,-2700,264},{430,-900,104},80},
        {TEXT("Facade"),{-2086,-5530,116},{-2486,-6000,167},81},
        {TEXT("Street"),{-686,-5480,87},{-3986,-5500,100},82},
        {TEXT("Church"),{-2610,-1230,74},{-5590,-1790,1026},75},
        {TEXT("Grove"),{-2615,-2126,52},{-3195,-2591,129},79},
        {TEXT("Arrival"),{215,-476,61},{204,-816,20},84,0,true},
        {TEXT("Portrait"),{70,-866,42},{204,-816,21},85,0,true},
        {TEXT("Close"),{129,-845,50},{204,-816,47},80,0,true},
        {TEXT("Retreat"),{-119,-935,42},{204,-816,21},70,0,true},
        {TEXT("Nave"),{-5950,-1680,257},{-7815,-1680,349},84},
        {TEXT("Threshold"),{-5300,-1680,234},{-7180,-1680,320},70},
        {TEXT("Foyer"),{-6368,-32140,-490},{-6399,-31812,-514},86},
        {TEXT("Dining"),{-7730,-31655,-486},{-7730,-32170,-505},82},
        {TEXT("Twins"),{-7362,-32298,-61},{-6626,-32075,-82},85},
        {TEXT("Supper"),{-7730,-31655,-486},{-7730,-32170,-505},82,3},
        {TEXT("Salon"),{-7060,-31168,-491},{-6550,-32050,-505},81,3},
        {TEXT("Kitchen"),{-8480,-31748,-488},{-8490,-31349,-520},83,3},
        {TEXT("Deck"),{-110,-598,153},{435,-218,190},88,3},
        {TEXT("Promenade"),{1561,-930,158},{251,-290,160},84,3},
        {TEXT("LampThrow"),{-7730,-31655,-486},{-7733,-32021,-406},82}
    };

    static int32 Setting(const TCHAR* Name)
    {
        const auto* V=IConsoleManager::Get().FindConsoleVariable(Name);
        return V?V->GetInt():-1;
    }

    static void Frame(UCameraComponent* View,UProceduralMeshComponent* Figure,int32 Detail,int32 Upscale,TFunctionRef<void(int32)> SetSky)
    {
        static FRHIGPUFrameTimeHistory::FState GPU;
        static TArray<double> Times;
        static int32 Index=0,Tick=0,Warm=132,Count=120;
        static double Start=0;
        static FString Dir,Only;
        static const bool bPath=FParse::Param(FCommandLine::Get(),TEXT("AnzuPath"));
        UGameViewportClient* Client=GEngine->GameViewport;
        if (Dir.IsEmpty())
        {
            FParse::Value(FCommandLine::Get(),TEXT("AnzuOutput="),Dir);
            if (Dir.IsEmpty()) Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review/Environment"));
            IFileManager::Get().MakeDirectory(*Dir,true);
            FParse::Value(FCommandLine::Get(),TEXT("AnzuShots="),Only);
            FParse::Value(FCommandLine::Get(),TEXT("AnzuFrames="),Count);
            FParse::Value(FCommandLine::Get(),TEXT("AnzuWarm="),Warm);
            FString Header=TEXT("View,Width,Height,Quality,Upscale,DLSS,RenderPct,RT,LumenHW,Path,Samples,GPU_Mean_ms,GPU_Median_ms,GPU_P95_ms,FPS\n");
            FFileHelper::SaveStringToFile(Header,*(Dir/TEXT("Frame.csv")));
            View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        }
        while (Index<UE_ARRAY_COUNT(Cameras) && !Only.IsEmpty() && !(TEXT("+")+Only+TEXT("+")).Contains(FString(TEXT("+"))+Cameras[Index].Name+TEXT("+"))) ++Index;
        if (Index>=UE_ARRAY_COUNT(Cameras)) { FPlatformMisc::RequestExit(false); return; }
        const auto& C=Cameras[Index];
#if WITH_EDITOR
        if (Tick==10) FAssetCompilingManager::Get().FinishAllCompilation();
#endif
        if (!Tick)
        {
            Figure->SetVisibility(C.bCharacter);
            SetSky(C.Weather);
            View->SetWorldLocationAndRotation(C.Eye,(C.Target-C.Eye).Rotation());
            View->SetFieldOfView(C.FOV);
            Times.Reset();
        }
        if (bPath && Tick==20)
        {
#if WITH_EDITOR
            if (IsRayTracingEnabled() && CanUseRayTracingShaders(GMaxRHIShaderPlatform) && Setting(TEXT("r.PathTracing"))>0)
                Client->SetViewMode(VMI_PathTracing);
#endif
            if (!Client->GetEngineShowFlags()->PathTracing)
            {
                UE_LOG(LogTemp,Warning,TEXT("Anzu: path tracing unavailable. RT %d Pipeline %d Path %d"),int32(IsRayTracingEnabled()),Setting(TEXT("r.RayTracing.AllowPipeline")),Setting(TEXT("r.PathTracing")));
                FPlatformMisc::RequestExit(false);
                return;
            }
        }
        const int32 End=Warm+Count;
        uint64 Cycles=0;
        while (GPU.PopFrameCycles(Cycles)!=FRHIGPUFrameTimeHistory::EResult::Empty)
            if (Cycles && Tick>Warm && Tick<=End) Times.Add(FPlatformTime::ToMilliseconds64(Cycles));
        if (Tick==Warm) Start=FPlatformTime::Seconds();
        if (Tick==End)
        {
            const double FPS=Count/(FPlatformTime::Seconds()-Start);
            Times.Sort();
            const int32 N=Times.Num();
            double Sum=0;
            for (double Duration:Times) Sum+=Duration;
            const FIntPoint Size=Client->Viewport->GetSizeXY();
            const FString Row=FString::Printf(TEXT("%s,%d,%d,%d,%d,%d,%.1f,%d,%d,%d,%d,%.3f,%.3f,%.3f,%.2f\n"),C.Name,Size.X,Size.Y,Detail,Upscale,
                int32(Upscale && UDLSSLibrary::IsDLSSEnabled()),Scalability::GetQualityLevels().ResolutionQuality,int32(IsRayTracingEnabled()),
                Setting(TEXT("r.Lumen.HardwareRayTracing")),int32(Client->GetEngineShowFlags()->PathTracing),N,N?Sum/N:-1.,N?Times[N/2]:-1.,
                N?Times[FMath::CeilToInt(.95*N)-1]:-1.,FPS);
            FFileHelper::SaveStringToFile(Row,*(Dir/TEXT("Frame.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
            FScreenshotRequest::RequestScreenshot(Dir/(FString(C.Name)+TEXT(".png")),false,false);
        }
        if (++Tick>End+7 && !FScreenshotRequest::IsScreenshotRequested()) { ++Index; Tick=0; }
    }
}
