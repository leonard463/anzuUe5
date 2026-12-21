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
        // Looking from the two hall approaches and from the driver's eye.
        {TEXT("DiningCrown"),{-6832,-32004,-499},{-7350,-32004,-457},82},
        {TEXT("ParlorCrown"),{-6950,-31124,-503},{-7410,-31124,-452},71},
        {TEXT("Lawn"),{-5425,-30635,-514},{-6100,-29775,-646},85},
        {TEXT("ParkMirror"),{-1686,-6763,61},{-2461,-5551,230},21},
        {TEXT("PostMirror"),{-1887,-28177,-629},{-2156,-29413,-482},20},
        {TEXT("CarMirror"),{2182,-6681,62},{2483,-5585,229},21},
        // House perspectives corresponding to the seven interior background views.
        {TEXT("Bureau"),{-7997.03,-31912.03,-90},{-7614.67,-32352.08,-71},87,0},
        {TEXT("Sisters"),{-7260.75,-32408.64,-88},{-6733.45,-31993.68,-60},85,0},
        {TEXT("Mint"),{-8568.12,-31901.95,-90.4},{-8368.87,-32447.84,-50.1},89,0},
        {TEXT("Vestibule"),{-6488.17,-31728.8,-502.2},{-6133.13,-31356.96,-485},90,0},
        {TEXT("Roses"),{-7305.32,-32022.24,-475.6},{-8152.49,-32021.12,-462.1},73,0},
        {TEXT("Galley"),{-8536.09,-31237.46,-504.1},{-8456.46,-31788.61,-494.4},70,0},
        {TEXT("Wash"),{-8508.65,-31156.48,-65},{-8757.29,-30954.88,-63},72,0},
        {TEXT("Bath"),{-8005.77,-31417.44,-89},{-8010.25,-30928,-95},79,0},
        {TEXT("EveningBath"),{-8005.77,-31417.44,-89},{-8010.25,-30928,-95},79,3},
        {TEXT("Library"),{-7352.81,-31430.21,-53.4},{-7188.51,-31042.91,-101},83,0},
        {TEXT("Hob"),{-8387.69,-31411.84,-482},{-8696.81,-31283.04,-532},70,0},
        {TEXT("Desk"),{-7027.56,-31326.05,-33.6},{-7151.66,-31241.26,-132.4},61,0},
        {TEXT("Oak"),{-7079.98,-31893.89,-478},{-6642.73,-32218.91,-535},75,0},
        {TEXT("Tea"),{-7358.97,-31528.1,-471.9},{-7788.71,-31186.72,-535},81,0},
        {TEXT("Breakfast"),{-6405.63,-31959.63,-493.9},{-6137.83,-32101.87,-513},71,0},
        {TEXT("Dressing"),{-6479.32,-30975.6,-503.3},{-5980.14,-31037.65,-498.4},73,0},
        {TEXT("EveningMirror"),{-6263.95,-30976.38,-507.8},{-5924.59,-31023.65,-500.5},73,3},
        {TEXT("RainWalk"),{-686,-5480,87},{-3986,-5500,100},77,4},
        {TEXT("RainCoat"),{48,-851,48},{204,-816,13},85,4,true},
        {TEXT("Quiet"),{-119,-935,42},{204,-816,21},70,1,true},
        {TEXT("Evening"),{400,-1940,124},{-1932,-1784,201},81,2},
        {TEXT("NightPath"),{-8650,-1760,225},{-8710,-3690,143},82,3},
#if WITH_EDITOR
        {TEXT("Dial"),{215,-476,61},{204,-816,20},84,6,true},
#endif
        {TEXT("BackGarden"),{-8650,-1760,225},{-8710,-3690,143},82},
        {TEXT("RoseRib"),{2579,-2388,60},{4196,-2455,31},75},
        {TEXT("Gardener"),{5382,-749,69},{3014,-853,-14},81},
        {TEXT("HarbourWheel"),{631,-166,185},{42240,6430,3510},46},
        {TEXT("CourtCars"),{2267,-7285,52},{1826,-7808,25},83},
        {TEXT("Hills"),{-2742,-11023,111},{-2995,-13101,282},77},
        {TEXT("PostRoad"),{-4838,-5801,103},{-1169,-6282,142},76},
        {TEXT("Campanile"),{-8210,-3761,900},{-6592,-1452,432},80},
        {TEXT("GardenSurvey"),{-311,-4200,7354},{-184,-3249,-94},93},
        {TEXT("BluffGrade"),{-8247,-8050,128},{-10868,-8521,302},68},
        {TEXT("SunkenLane"),{-6536,-11561,151},{-6089,-10112,166},78},
        {TEXT("CarSide"),{2191,-7895,33},{2772,-7711,12},69},
        {TEXT("Village"),{-12657,-8067,6410},{-18877,-8991,93},96},
        {TEXT("WheelNight"),{122,-214,168},{40304,5850,3911},54,3},
        {TEXT("PlazaPlan"),{655,-1890,3900},{655,-1890,-91},91},
        {TEXT("DeckWest"),{-762,-640,88},{192,-359,-52},82},
        {TEXT("RoseWalk"),{2490,-2053,79},{4505,-2055,24},75},
        {TEXT("RoseBank"),{5060,-829,136},{3240,-1957,31},76},
        {TEXT("Front"),{-2520,-5515,101},{-2751,-6611,182},57},
        {TEXT("Crosswalk"),{-1801,-6010,104},{-2689,-6578,65},71},
        {TEXT("DeckEast"),{2130,-1199,142},{1407,-710,-60},87},
        {TEXT("DeckFoot"),{831,-1523,71},{-884,-803,-119},81},
        {TEXT("Bank"),{-41420,-9000,123},{-48112,-8960,342},83},
        {TEXT("ParkEnd"),{2080,-2290,92},{4830,-1740,58},84},
        {TEXT("RoadEnd"),{3480,-5910,105},{6445,-5980,83},76},
        {TEXT("HillEnd"),{-8289,-34860,-511},{-12230,-36100,-428},81},
        {TEXT("LaneEnd"),{-5562,-21190,84},{-5410,-24130,99},83},
        {TEXT("WestLane"),{491,-32980,-581},{2336,-35510,-488},80},
        {TEXT("Map"),{-8700,-17300,32800},{-8700,-17300,0},87},
        {TEXT("East"),{-8700,13400,22000},{-9100,-4700,0},87},
        {TEXT("West"),{-8600,-45100,17200},{-8600,-28600,0},88},
        {TEXT("South"),{-42000,-14700,12700},{-28500,-10400,0},93},
        {TEXT("Overlook"),{0,-830,1290},{0,-650,-51},92},
        {TEXT("Walkway"),{-110,-598,153},{435,-218,202},93},
        {TEXT("Walkback"),{116,208,135},{-135,-1067,-116},90},
        {TEXT("Corner"),{-1740,-5620,92},{-2400,-6590,238},62},
        {TEXT("Porch"),{-2920,-6200,93},{-2590,-6640,165},68},
        {TEXT("Terrace"),{-1210,-5820,117},{-860,-6710,229},65},
        {TEXT("Rill"),{-7040,-33680,-494},{-8420,-33680,-573},76},
        {TEXT("House"),{-7050,-29980,-463},{-7086,-30900,-234},82},
        {TEXT("Chapel"),{-4280,-1570,244},{-5250,-1680,528},72},
        {TEXT("Slope"),{-1786,-29440,-623},{-1786,-28070,-543},80},
        {TEXT("Twilight"),{-1740,-5620,92},{-2400,-6590,238},62,3},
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
        {TEXT("Row"),{-5520,-12180,83},{-5950,-16480,161},66},
        {TEXT("BluffRow"),{1393,-17902,79},{2040,-20000,233},73},
        {TEXT("Lane"),{-9610,-19220,78},{-9020,-15414,161},71},
        {TEXT("Hedge"),{-5491,-15865,51},{-5887,-16289,48},70},
        {TEXT("VillaSide"),{-408,-7394,78},{-1176,-6887,291},79},
        {TEXT("Iron"),{-2234,-5927,126},{-2480,-6799,228},68},
        {TEXT("Bend"),{-1811,-9496,78},{-1743,-14866,163},58},
        {TEXT("Brick"),{-3856,-5856,103},{-3544,-6892,402},77},
        {TEXT("Avenue"),{-16530,-8945,89},{-20282,-9656,219},66},
        {TEXT("North"),{3051,-5885,92},{-1624,-6517,188},68},
        {TEXT("KitchenGarden"),{-6889,-33878,-549},{-7850,-34005,-564},68},
        {TEXT("Lily"),{3572,-2030,2},{3797,-2187,1},63},
        {TEXT("Kerb"),{-2103,-6015,-3},{-2543,-6436,-33},64},
        {TEXT("Marble"),{-787,-882,55},{-311,-518,13},61},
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
#if WITH_EDITOR
        if (Tick==Warm-8 && FParse::Param(FCommandLine::Get(),TEXT("AnzuProfilePasses")))
        {
            UE_LOG(LogTemp,Display,TEXT("Anzu GPU passes %s"),C.Name);
            GEngine->Exec(View->GetWorld(),TEXT("r.ProfileGPU.ThresholdPercent 0.55"));
            GEngine->Exec(View->GetWorld(),TEXT("profilegpu"));
        }
#endif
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
