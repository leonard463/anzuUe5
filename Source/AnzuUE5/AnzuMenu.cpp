#include "AnzuMenu.h"
#include "AnzuUpdate.h"
#include "RHI.h"
#include "AnzuPair.h"
#include "AnzuGear.h"
#include "AnzuGuide.h"
#include "AnzuMedia.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"

namespace AnzuMenuUI
{
    using FData = TSharedPtr<FJsonObject>;

    struct FRect
    {
        float X = 0, Y = 0, W = 0, H = 0;

        bool Contains(float PX, float PY) const
        {
            return PX >= X && PX < X + W && PY >= Y && PY < Y + H;
        }
    };

    struct FTarget
    {
        FRect Area;
        FName Command;
        int32 Value;
        FRect Icon;

        bool Contains(float X, float Y) const
        {
            return Area.Contains(X,Y) || Icon.Contains(X,Y);
        }
    };

    const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(86, 49, 22));
    const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(186, 142, 66));
    const FLinearColor Sage = FLinearColor::FromSRGBColor(FColor(94, 123, 40));
    const FLinearColor Over(.55f, .69f, .08f, .18f);
    const FLinearColor Pressed(.66f, .34f, .05f, .29f);

    bool IsSettings(FName Page)
    {
        return Page == TEXT("Config") || Page == TEXT("Sound") || Page == TEXT("Display") || Page == TEXT("Graphics");
    }

    FString Root()
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("AnzuReview"))) return FPaths::ProjectSavedDir()/TEXT("Review/Walks");
        return FPaths::ProjectSavedDir() / TEXT("Walks");
    }

    FString SlotPath(int32 Id)
    {
        if (Id == -1) { return Root() / TEXT("continue.json"); }
        if (Id == 0) { return Root() / TEXT("quick.json"); }
        return Root() / FString::Printf(TEXT("%02d.json"), Id);
    }

    FData Read(const FString& File)
    {
        FString Body;
        FData Result;
        if (FFileHelper::LoadFileToString(Body, *File))
        {
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), Result);
        }
        return Result;
    }

    bool Write(const FString& File, const FData& Data)
    {
        FString Body;
        const FString Temp = File + TEXT(".tmp");
        return Data && FJsonSerializer::Serialize(Data.ToSharedRef(), TJsonWriterFactory<>::Create(&Body))
            && FFileHelper::SaveStringToFile(Body, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
            && IFileManager::Get().Move(*File, *Temp, true);
    }

    FString Scenery(int32 N)
    {
        return FString::Printf(TEXT("title_bg_%d_base"), (N % 4) + 1);
    }

    FString KeyName(const FKey& K)
    {
        if (K == EKeys::SpaceBar) { return TEXT("Space"); }
        if (K == EKeys::LeftShift) { return TEXT("Shift"); }
        return K.ToString();
    }

    const TCHAR* const Labels[] = {
        TEXT("前进"), TEXT("后退"), TEXT("左移"), TEXT("右移"), TEXT("跳跃 / 升高"), TEXT("跑步"),
        TEXT("滑铲 / 蹲下"), TEXT("互动 / 上下车"), TEXT("坐下 / 自动驾驶"), TEXT("躺下"), TEXT("换装"), TEXT("鞋子"),
        TEXT("摄影"), TEXT("拍照"), TEXT("表情与动作"), TEXT("摄影看镜头"), TEXT("俯卧撑"), TEXT("载具回正 / 摄影复位"),
        TEXT("望远镜"), TEXT("骑猪 / 投币"), TEXT("花雨"), TEXT("海鸥 / 视角"), TEXT("海报"), TEXT("对准角色"),
        TEXT("网格"), TEXT("地图"), TEXT("隐藏"), TEXT("说明"), TEXT("设置"), TEXT("切换角色")
    };
}

struct FAnzuMenu::FState
{
    using FRect = AnzuMenuUI::FRect;
    using FTarget = AnzuMenuUI::FTarget;
    using FData = AnzuMenuUI::FData;

    explicit FState(FAnzuMenu& Owner) : M(Owner) {}
    ~FState()
    {
        if (Capture.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Capture); }
    }

    FAnzuMenu& M;
    FAnzuUpdate Update;
    FName Page = TEXT("Walk");
    FName Pending;
    FString Question;
    int32 PendingValue = 0;
    bool bTitle = false, bTravel = false, bCursor = false, bCursorSet = false;
    bool bDial = false, bHeld = false, bHaveContinue = false;
    float SceneTime = 0, Scale = 1, OX = 0, OY = 0, Width = 0, Height = 0, MX = -1, MY = -1;
    int32 Season = 0, SlotPage = 0, PhotoPage = 0, PhotoIndex = 0, ControlsPage = 0;
    int32 Editing = -1, Focus = -1, Hover = -1, Down = -1, Slider = -1;
    FRect Rail;
    int32 PadEdit=-1,LastDirection=0;
    float RepeatDelay=0.f;
    void PadPage();
    void Controller(APlayerController* PC,float Dt);
    float Fraction(int32 Index) const;
    void SetFraction(int32 Index,float T);
    double PreviewEnd=0.;
    EWindowMode::Type SavedMode=EWindowMode::Windowed, SelectedMode=EWindowMode::Windowed;
    FIntPoint SavedSize{},SelectedSize{},Desktop{},WindowSize{0,0};
    TArray<FIntPoint> Resolutions;
    int32 SizePage=0;
    void ReadVideo();
    void ChooseMode(EWindowMode::Type Mode);
    void SetVideo(EWindowMode::Type Mode,FIntPoint Size);
    void KeepVideo();
    void DisplayPage();
    void FieldKit();
    void Backpack();

    FDelegateHandle Capture;
    AHUD* Canvas = nullptr;
    TMap<FString, FRect> Layout;
    TMap<FString, FString> Aliases;
    TArray<FTarget> Targets;
    TArray<FString> Photos;
    TMap<int32, FData> Slots;
    TMap<int32, TStrongObjectPtr<UTexture2D>> Images;
    const TArray<FKey> Defaults = {
        EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::SpaceBar, EKeys::LeftShift, EKeys::C, EKeys::F,
        EKeys::B, EKeys::Y, EKeys::T, EKeys::G, EKeys::F2, EKeys::Enter, EKeys::Q, EKeys::E, EKeys::P,
        EKeys::R, EKeys::J, EKeys::N, EKeys::K, EKeys::V, EKeys::Z, EKeys::L, EKeys::X, EKeys::M, EKeys::H,
        EKeys::I, EKeys::O, EKeys::F6
    };
    TArray<FKey> Bindings, Candidates;

    void Initialize();
    void SaveSettings();
    void Change(FName Next);
    void Back();
    void Ask(FName Command, int32 Value, const FString& Message);
    void Execute(FName Command, int32 Value = 0);
    void Store(int32 Id);
    void CaptureThumb(int32 W, int32 H, const TArray<FColor>& Pixels, int32 Id, FData Data);
    void Step(int32 Dir);
    void Keyboard(APlayerController* PC, float Dt);
    void Pointer(APlayerController* PC);
    void Volume();
    void DrawPage();
    void Cover();
    void LoadingPage();
    void Title();
    void Side();
    void Selector();
    void Cards();
    void SlotLabel(int32 Id, FRect R, bool bQuick);
    void Config();
    void Help();
    void Map();
    void Passage();
    void Slip(FRect Source, FVector2f Center, float Size = 1.f, float Alpha = 1.f, float Angle = 0.f);
    FVector2f StartPin = FVector2f::ZeroVector;
    float MapTime = 0.f;
    bool bDirectMap = false;
    void Album();
    void Extra();
    void Full(const FString& Name);
    void Fill(FRect R, FLinearColor C);
    void Text(const FString& S, FRect R, float Size = 16, FLinearColor C = AnzuMenuUI::Ink, int32 Align = 0);
    void Image(UTexture2D* T, FRect R, float Opacity = 1, FRect UV = {0, 0, 1, 1});
    void Art(const FString& Name, FRect R, float Opacity = 1, FRect UV = {0, 0, 1, 1});
    void Layer(const FString& Name);
    void Paper(const FString& Name, float Opacity = 1);
    void Clover(float X, float Y, float D);
    int32 Hit(FRect R, FName Command, int32 Value = 0, FRect Icon = {});
    void Button(const FString& Name, FName Command, int32 Value = 0, bool bSelected = false,
        bool bEnabled = true, FRect Override = {}, const FString& Sub = FString());
    void Link(const FString& Caption, FRect R, FName Command, int32 Value = 0, float Size = 17);
    UTexture2D* Photo(int32 Id);
};

#include "AnzuPadMenu.inl"

void FAnzuMenu::FState::Initialize()
{
    using namespace AnzuMenuUI;
    const FData Skin = Read(FAnzuMedia::Root() / TEXT("Clover/layout.json"));
    if (Skin)
    {
        for (const auto& Row : Skin->GetArrayField(TEXT("rows")))
        {
            const FData Item = Row->AsObject();
            const FString Id = Item->GetStringField(TEXT("id"));
            Layout.Add(Id, FRect{float(Item->GetNumberField(TEXT("x"))), float(Item->GetNumberField(TEXT("y"))),
                float(Item->GetNumberField(TEXT("w"))), float(Item->GetNumberField(TEXT("h")))});
            FString File;
            if (Item->TryGetStringField(TEXT("file"), File) && File != Id) { Aliases.Add(Id, File); }
        }
    }
    IFileManager::Get().MakeDirectory(*Root(), true);
    Bindings = Defaults;
    const FData ConfigData = Read(Root() / TEXT("settings.json"));
    if (!ConfigData) { return; }
    if (ConfigData->TryGetNumberField(TEXT("quality"), M.Quality)) M.Upscale=AnzuGraphics::Profiles[AnzuGraphics::Safe(M.Quality)].Scaler;
    ConfigData->TryGetNumberField(TEXT("music"), M.Music);
    ConfigData->TryGetNumberField(TEXT("voice"), M.Voice);
    ConfigData->TryGetNumberField(TEXT("menu"), M.MenuVolume);
    M.EngineVolume=M.MenuVolume;
    ConfigData->TryGetNumberField(TEXT("engineVolume"),M.EngineVolume);
    M.EngineVolume=FMath::Clamp(M.EngineVolume,0.f,1.f);
    M.Pad.Load(*ConfigData);
    ConfigData->TryGetBoolField(TEXT("showFPS"), M.bShowFPS);
    ConfigData->TryGetBoolField(TEXT("inlineHardwareRT"), M.bHardwareRT);
    ConfigData->TryGetNumberField(TEXT("sensitivity"),M.Sensitivity);
    ConfigData->TryGetNumberField(TEXT("upscale"),M.Upscale);
    ConfigData->TryGetNumberField(TEXT("windowWidth"),WindowSize.X);
    ConfigData->TryGetNumberField(TEXT("windowHeight"),WindowSize.Y);
    M.Sensitivity=FMath::Clamp(M.Sensitivity,.2f,3.f);
    M.Upscale=FMath::Clamp(M.Upscale,0,6);
    M.Quality=AnzuGraphics::Safe(M.Quality);
    for (int32 I=0;I<AnzuGraphics::Options;++I)
    {
        int32 V=-1;
        if (ConfigData->TryGetNumberField(AnzuGraphics::Keys[I],V) && V>=0 && V<=AnzuGraphics::Maxima[I])
            M.Graphics.Values[I]=V;
    }
    int32 Saved=0;
    if (ConfigData->TryGetNumberField(TEXT("renderScale"),Saved))
        for (int32 Step:AnzuGraphics::Scales) if (Step==Saved) M.Graphics.Scale=Step;
    if (ConfigData->TryGetNumberField(TEXT("fpsCap"),Saved))
        for (int32 Cap:AnzuGraphics::Caps) if (Cap==Saved) M.Graphics.Limit=Cap;
    for (int32 I = 0; I < Defaults.Num(); ++I)
    {
        FString NewKey;
        if (!ConfigData->TryGetStringField(Defaults[I]==EKeys::F?FString(TEXT("interactKey")):Defaults[I].ToString(), NewKey)) { continue; }
        const FKey K{FName(*NewKey)};
        if (K.IsValid())
        {
            // A legacy "F" setting described fullscreen. Migrate the primary action
            // independently, and keep each key unique when loading an old rebind.
            const int32 Existing=Bindings.Find(K);
            const int32 Use=Defaults.Find(EKeys::F);
            if (Existing==Use && I!=Use) continue;
            if (Existing>=0) Bindings[Existing]=Bindings[I];
            Bindings[I]=K;
        }
    }
}

void FAnzuMenu::FState::SaveSettings()
{
    using namespace AnzuMenuUI;
    const FData Data = MakeShared<FJsonObject>();
    Data->SetNumberField(TEXT("quality"), M.Quality);
    for (int32 I=0;I<AnzuGraphics::Options;++I) Data->SetNumberField(AnzuGraphics::Keys[I],M.Graphics.Values[I]);
    Data->SetNumberField(TEXT("renderScale"),M.Graphics.Scale);
    Data->SetNumberField(TEXT("fpsCap"),M.Graphics.Limit);
    Data->SetBoolField(TEXT("showFPS"), M.bShowFPS);
    Data->SetBoolField(TEXT("inlineHardwareRT"), M.bHardwareRT);
    Data->SetNumberField(TEXT("sensitivity"),M.Sensitivity);
    Data->SetNumberField(TEXT("engineVolume"),M.EngineVolume);
    M.Pad.Save(*Data);
    Data->SetNumberField(TEXT("upscale"),M.Upscale);
    Data->SetNumberField(TEXT("windowWidth"),WindowSize.X);
    Data->SetNumberField(TEXT("windowHeight"),WindowSize.Y);
    Data->SetNumberField(TEXT("music"), M.Music);
    Data->SetNumberField(TEXT("voice"), M.Voice);
    Data->SetNumberField(TEXT("menu"), M.MenuVolume);
    for (int32 I = 0; I < Defaults.Num(); ++I)
    {
        Data->SetStringField(Defaults[I]==EKeys::F?FString(TEXT("interactKey")):Defaults[I].ToString(), Bindings[I].ToString());
    }
    Write(Root() / TEXT("settings.json"), Data);
}

void FAnzuMenu::FState::Change(FName Next)
{
    using namespace AnzuMenuUI;
    if (IsSettings(Next) && !IsSettings(Page)) { ReadVideo(); }
    if (Slider >= 0) { SaveSettings(); }
    if (Next == TEXT("Album") && Page != TEXT("Photo") && Page != TEXT("Album"))
    {
        const FString Dir = FPaths::ProjectSavedDir() / (FParse::Param(FCommandLine::Get(),TEXT("AnzuReview"))?TEXT("Review/Photos"):TEXT("Photos"));
        Photos.Reset();
        IFileManager::Get().FindFiles(Photos, *(Dir / TEXT("*.png")), true, false);
        Photos.Sort([](const FString& A, const FString& B){ return A > B; });
        for (FString& File : Photos) { File = Dir / File; }
        PhotoPage = PhotoIndex = 0;
    }
    if (Next == TEXT("Map"))
    {
        bDirectMap = Page == TEXT("Walk");
        MapTime = 0.f;
    }
    Page = Next;
    bDial = false;

    Targets.Reset();
    Slots.Reset();
    Images.Reset();
    Pending = NAME_None;
    Question.Reset();
    Hover = Down = Slider = Editing = Focus = PadEdit = -1;
    LastDirection=0;
    if (Page == TEXT("Title"))
    {
        bTitle = true;
        SceneTime = 0;
        bHaveContinue = Read(SlotPath(-1)).IsValid();
    }
    if (Page == TEXT("Walk")) { bTitle = false; }
    if (Page == TEXT("Extra")) { bTitle = true; }
    if (Page == TEXT("Menu") || Page == TEXT("Save") || Page == TEXT("Load"))
    {
        Slots.Add(0, Read(SlotPath(0)));
        if (Page != TEXT("Menu"))
        {
            for (int32 I = 1; I <= 8; ++I)
            {
                const int32 Id = SlotPage * 8 + I;
                Slots.Add(Id, Read(SlotPath(Id)));
            }
        }
    }
}

void FAnzuMenu::FState::Ask(FName Command, int32 Value, const FString& Message)
{
    Pending = Command;
    PendingValue = Value;
    Question = Message;
    Targets.Reset();
    Hover = Down = Focus = -1;
}

void FAnzuMenu::FState::Back()
{
    if (PreviewEnd>0.)
    {
        SetVideo(SavedMode,SavedSize);
        PreviewEnd=0.;
        ChooseMode(SavedMode);
        Ask(NAME_None,0,TEXT(""));
        return;
    }
    if (!Question.IsEmpty()) { Ask(NAME_None, 0, TEXT("")); return; }
    if (PadEdit>=0) { PadEdit=-1; return; }
    if (Editing >= 0) { Editing = -1; return; }
    if (Page == TEXT("Title")) { Execute(TEXT("Quit")); return; }
    if (Page == TEXT("Photo")) { Change(TEXT("Album")); return; }
    if (Page == TEXT("Album") && bTitle) { Change(TEXT("Extra")); return; }
    if (Page == TEXT("FieldKit")) { Change(TEXT("Walk")); return; }
    if (Page == TEXT("Meditation") || Page == TEXT("Backpack")) { Change(TEXT("FieldKit")); return; }
    if (Page == TEXT("Map") && bDirectMap) { Change(TEXT("Walk")); return; }
    if (Page == TEXT("Menu") || Page == TEXT("Expression") || Page == TEXT("Pose") || Page == TEXT("Duo"))
    {
        Change(TEXT("Walk"));
        return;
    }
    Change(bTitle ? TEXT("Title") : TEXT("Menu"));
}

void FAnzuMenu::FState::Store(int32 Id)
{
    using namespace AnzuMenuUI;
    const FData Data = M.Snapshot();
    Data->SetStringField(TEXT("stamp"), FDateTime::Now().ToString(TEXT("%Y.%m.%d   %H:%M")));
    if (!Write(SlotPath(Id), Data))
    {
        Ask(NAME_None, 0, TEXT("无法写入存档，请检查磁盘空间。"));
        return;
    }
    Write(SlotPath(-1), Data);
    if (!FScreenshotRequest::IsScreenshotRequested())
    {
        Capture = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FState::CaptureThumb, Id, Data);
        FScreenshotRequest::RequestScreenshot(false);
    }
    if (Page == TEXT("Menu")) { Change(TEXT("Walk")); }
    else { Slots.Add(Id, Data); Images.Remove(Id); }
}

void FAnzuMenu::FState::CaptureThumb(int32 W, int32 H, const TArray<FColor>& Pixels, int32 Id, FData Data)
{
    using namespace AnzuMenuUI;
    UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
    Capture.Reset();
    TArray<FColor> Small;
    FImageUtils::ImageResize(W, H, Pixels, 384, 216, Small, true);
    TArray<uint8> Compressed;
    FImageUtils::ThumbnailCompressImageArray(384, 216, Small, Compressed);
    Data->SetStringField(TEXT("thumb"), FBase64::Encode(Compressed));
    Write(SlotPath(Id), Data);
}

void FAnzuMenu::FState::Execute(FName Command, int32 Value)
{
    using namespace AnzuMenuUI;

    if (Command == TEXT("OnlineUpdate") && Page == TEXT("Title"))
    {
        Update.Start();
        return;
    }
    if (Page==TEXT("Duo") && (Command==TEXT("guestSchool") || Command==TEXT("guestOffice")))
    {
        M.Action(Command);
        if (M.PairPose) Change(TEXT("Walk"));
        return;
    }
    if (Command==TEXT("Equipment")) { Change(TEXT("Backpack")); return; }
    if (Command==TEXT("ClockFace"))
    {
        M.TargetHour=(FMath::FloorToInt(M.ClockHour)+1)%24;
        M.TargetWeather=-1;
        Change(TEXT("Meditation"));
        return;
    }
    if (Command==TEXT("PrayerWeather")) { M.TargetWeather=FMath::Clamp(Value,-1,2); return; }
    if (Command==TEXT("DialStep")) { M.TargetHour=(M.TargetHour+24+Value)%24; return; }
    if (Command==TEXT("BeginMeditation"))
    {
        if (M.bCanMeditate) { Change(TEXT("Walk")); M.Action(TEXT("Meditate")); }
        return;
    }
    if (Command==TEXT("Equip") && Value>0 && Value<AnzuGear::Count)
    {
        int32& Item=M.Equipment[M.bAnri?1:0];
        Item=Item==Value?0:Value;
        Change(TEXT("Walk"));
        return;
    }
    if (Command == TEXT("Back")) { Back(); }
    else if (Command == TEXT("Yes"))
    {
        FName Accepted = Pending;
        int32 Arg = PendingValue;
        Ask(NAME_None, 0, TEXT(""));
        if (!Accepted.IsNone()) { Execute(Accepted, Arg); }
    }
    else if (Command == TEXT("Quit"))
    {
        Ask(TEXT("CloseGame"), 0, bTitle ? TEXT("要关闭游戏吗？") : TEXT("保存当前位置并退出游戏吗？"));
    }
    else if (Command == TEXT("Home")) { Ask(TEXT("ReturnTitle"), 0, TEXT("保存当前位置并回到标题吗？")); }
    else if (Command == TEXT("CloseGame") || Command == TEXT("ReturnTitle"))
    {
        M.Remember();
        if (Command == TEXT("ReturnTitle")) { Change(TEXT("Title")); M.Action(TEXT("title")); }
        else { M.Action(TEXT("exit")); }
    }
    else if (Command == TEXT("Start") || Command == TEXT("Restore"))
    {
        FData Data;
        if (Command == TEXT("Restore"))
        {
            Data = Read(SlotPath(Value));
            if (!Data) { Ask(NAME_None, 0, TEXT("无法读取这份散步记录。")); return; }
        }
        Change(TEXT("Walk"));
        M.Apply(Data);
    }
    else if (Command == TEXT("TakeTrip"))
    {
        StartPin = AnzuGuide::Position(M.Position, M.bCoast);
        M.Destination = Value;
        M.PassageTime = 0.f;
        Change(TEXT("Walk"));
        M.Action(TEXT("excursion"));
    }
    else if (Command == TEXT("ChooseSlot"))
    {
        if (Page == TEXT("Save"))
        {
            if (Slots.FindRef(Value)) { Ask(TEXT("Store"), Value, TEXT("要覆盖这份散步记录吗？")); }
            else { Store(Value); }
        }
        else if (bTitle) { Execute(TEXT("Restore"), Value); }
        else { Ask(TEXT("Restore"), Value, TEXT("要读取这份散步记录吗？")); }
    }
    else if (Command == TEXT("Store")) { Store(Value); }
    else if (Command == TEXT("Tab")) { bTravel = !bTravel; Change(TEXT("Menu")); }
    else if (Command == TEXT("SlotPage")) { SlotPage = Value; Change(Page); }
    else if (Command == TEXT("PhotoPage")) { PhotoPage = Value; Change(TEXT("Album")); }
    else if (Command == TEXT("Photo")) { PhotoIndex = Value; PhotoPage = Value / 15; Change(TEXT("Photo")); }
    else if (IsSettings(Command)) { Change(Command); }
    else if (Command == TEXT("ControlsPage")) { ControlsPage = Value; Change(TEXT("Config")); }
    else if (Command==TEXT("PadBind")) { PadEdit=Value; }
    else if (Command==TEXT("PadReset")) { Ask(TEXT("PadDefault"),0,TEXT("恢复手柄的默认按键与灵敏度吗？")); }
    else if (Command==TEXT("PadDefault")) { M.Pad.Reset(); SaveSettings(); }
    else if (Command==TEXT("PadInvert")) { M.Pad.bInvert=!M.Pad.bInvert; SaveSettings(); }
    else if (Command==TEXT("PadSwap")) { M.Pad.bSwap=!M.Pad.bSwap; SaveSettings(); }
    else if (Command == TEXT("Rebind"))
    {
        Editing = Value;
        if (Candidates.IsEmpty()) { EKeys::GetAllKeys(Candidates); }
    }
    else if (Command == TEXT("ResetKeys")) { Ask(TEXT("ResetNow"), 0, TEXT("恢复所有默认按键吗？")); }
    else if (Command == TEXT("ResetNow")) { Bindings = Defaults; SaveSettings(); }
    else if (Command == TEXT("Quality") || Command==TEXT("ResetPreset"))
    {
        M.ChooseQuality(Value);
    }
    else if (Command==TEXT("Option") || Command==TEXT("Scale") || Command==TEXT("LimitFPS"))
    {
        if (Command==TEXT("Option"))
        {
            const int32 I=Value/10;
            const int32 V=Value%10;
            if (I<0 || I>=AnzuGraphics::Options || V<0 || V>AnzuGraphics::Maxima[I]) return;
            M.Graphics.Values[I]=V==AnzuGraphics::Profiles[M.Quality].Values[I]?-1:V;
        }
        else if (Command==TEXT("Scale")) M.Graphics.Scale=Value;
        else M.Graphics.Limit=Value;
        M.Action(TEXT("upscale"));
        SaveSettings();
    }
    else if (Command==TEXT("Mode")) { ChooseMode(EWindowMode::Type(Value)); }
    else if (Command==TEXT("Size")) { SelectedSize=Resolutions[Value]; }
    else if (Command==TEXT("SizePage")) { SizePage=Value; }
    else if (Command==TEXT("ApplyVideo"))
    {
        SetVideo(SelectedMode,SelectedSize);
        PreviewEnd=FPlatformTime::Seconds()+12.;
        Ask(TEXT("KeepVideo"),0,TEXT("保留当前显示设置吗？"));
    }
    else if (Command==TEXT("KeepVideo")) { KeepVideo(); }
    else if (Command==TEXT("Scaler")) { M.Upscale=Value; M.Action(TEXT("upscale")); SaveSettings(); }
    else if (Command==TEXT("HardwareRT"))
    {
        M.bHardwareRT=Value!=0;
        M.Action(TEXT("upscale"));
        SaveSettings();
    }
    else if (Command==TEXT("ShowFPS")) { M.bShowFPS=Value!=0; SaveSettings(); }
    else if (Command==TEXT("ResetMouse")) { M.Sensitivity=1.f; SaveSettings(); }
    else if (Command == TEXT("Extra") || Command == TEXT("Album") || Command == TEXT("Save") ||
        Command == TEXT("Load") || Command == TEXT("Map") ||
        Command == TEXT("Help") || Command == TEXT("Duo") || Command == TEXT("Pose") || Command == TEXT("Expression") || Command == TEXT("Walk"))
    {
        Change(Command);
    }
    else
    {
        Change(TEXT("Walk"));
        M.Action(Command == TEXT("Camera") ? FName(TEXT("photo")) : Command);
    }
}

void FAnzuMenu::FState::Step(int32 Dir)
{
    if (Page==TEXT("Display") && Resolutions.Num()>9)
    {
        const int32 N=(Resolutions.Num()+8)/9;
        SizePage=(SizePage+N+Dir)%N;
    }
    if (Page == TEXT("Title")) { SceneTime = 0; Season = (Season + Dir + 4) % 4; }
    if (Page == TEXT("Photo")) { Execute(TEXT("Photo"), (PhotoIndex + Dir + Photos.Num() + 4) % (Photos.Num() + 4)); }
    if (Page == TEXT("Album"))
    {
        int32 Count = (Photos.Num() + 18) / 15;
        Execute(TEXT("PhotoPage"), (PhotoPage + Dir + Count) % Count);
    }
    if (Page == TEXT("Save") || Page == TEXT("Load")) { Execute(TEXT("SlotPage"), (SlotPage + Dir + 10) % 10); }
    if (Page == TEXT("Config")) { Execute(TEXT("ControlsPage"), (ControlsPage + Dir + 6) % 6); }
}

void FAnzuMenu::FState::Keyboard(APlayerController* PC, float Dt)
{
    if (PadEdit>=0 || (M.Pad.bUsing && Page!=TEXT("Walk") && Slider<0))
    {
        Controller(PC,Dt);
        return;
    }
    auto Just = [PC](FKey K){ return PC->WasInputKeyJustPressed(K); };
    if ((Page==TEXT("Walk") || Page==TEXT("Backpack") || Page==TEXT("FieldKit") || Page==TEXT("Meditation")) && M.Press(PC,EKeys::Tab))
    {
        M.Media->Sound(TEXT("sub"));
        Change(Page==TEXT("Walk")?TEXT("FieldKit"):TEXT("Walk"));
        return;
    }
    if (M.Press(PC,EKeys::Escape) || (Page != TEXT("Walk") && Just(EKeys::RightMouseButton)))
    {
        M.Media->Sound(TEXT("sub"));
        if (Page == TEXT("Walk")) { bTravel = false; Change(TEXT("Menu")); }
        else { Back(); }
        return;
    }
    if (Page==TEXT("FieldKit"))
    {
        if (Just(EKeys::Left)||Just(EKeys::Up)) Focus=1;
        if (Just(EKeys::Right)||Just(EKeys::Down)) Focus=2;
        if (Just(EKeys::Enter)) Execute(Focus==2?TEXT("ClockFace"):TEXT("Equipment"));
        return;
    }
    if (Page==TEXT("Meditation"))
    {
        const bool Inc=Just(EKeys::Right)||Just(EKeys::Up)||Just(EKeys::MouseScrollUp);
        const bool Dec=Just(EKeys::Left)||Just(EKeys::Down)||Just(EKeys::MouseScrollDown);
        if (Inc!=Dec) Execute(TEXT("DialStep"),Inc?1:-1);
        if (Just(EKeys::W)) M.TargetWeather=(M.TargetWeather+2)%4-1;
        if (Just(EKeys::Enter)) Execute(TEXT("BeginMeditation"));
        return;
    }
    if (Editing >= 0)
    {
        for (const FKey& K : Candidates)
        {
            if (K.IsGamepadKey() || K.IsMouseButton() || K.IsTouch() || K.IsAnalog() || K == EKeys::AnyKey || !Just(K)) { continue; }
            const int32 Existing = Bindings.Find(K);
            if (Existing >= 0) { Bindings[Existing] = Bindings[Editing]; }
            Bindings[Editing] = K;
            Editing = -1;
            SaveSettings();
            break;
        }
        return;
    }
    if (!Question.IsEmpty())
    {
        if (Just(EKeys::Enter)) { M.Media->Sound(TEXT("conf")); Execute(TEXT("Yes")); }
        return;
    }
    if (Page == TEXT("Title"))
    {
        SceneTime += Dt;
        if (SceneTime >= 12) { Step(1); }
    }
    if (Page == TEXT("Walk") || Page == TEXT("Expression") || Page == TEXT("Pose") || Page == TEXT("Duo"))
    {
        if (M.bCanInvite && M.Press(PC,EKeys::B))
        {
            Change(Page == TEXT("Duo") ? TEXT("Walk") : TEXT("Duo"));
            return;
        }
        if (M.Press(PC,EKeys::Q)) { Change(Page == TEXT("Expression") ? TEXT("Walk") : TEXT("Expression")); return; }
    }
    if (AnzuMenuUI::IsSettings(Page) && Just(EKeys::Tab))
    {
        Change(Page == TEXT("Config") ? TEXT("Sound") : Page == TEXT("Sound") ? TEXT("Graphics") : Page==TEXT("Graphics") ? TEXT("Display") : TEXT("Config"));
        return;
    }
    if (!bTitle && Page != TEXT("Save") && Page != TEXT("Load") && Page != TEXT("Album") && Page != TEXT("Photo"))
    {
        FName Shortcut;
        if (Just(M.Key(EKeys::I))) { Shortcut = TEXT("Help"); }
        else if (M.Press(PC,EKeys::M)) { Shortcut = TEXT("Map"); }
        else if (Just(M.Key(EKeys::O))) { Shortcut = TEXT("Config"); }
        if (!Shortcut.IsNone())
        {
            const bool bClose = Page == Shortcut || (Shortcut == TEXT("Config") && AnzuMenuUI::IsSettings(Page));
            Change(bClose ? TEXT("Walk") : Shortcut);
            return;
        }
    }
    if (Page == TEXT("Walk")) { return; }
    if (Page == TEXT("Menu") && Just(EKeys::Tab)) { Execute(TEXT("Tab")); return; }
    const float Wheel = PC->GetInputAnalogKeyState(EKeys::MouseWheelAxis);
    if (Just(EKeys::Left) || Wheel > 0) { Step(-1); }
    else if (Just(EKeys::Right) || Wheel < 0) { Step(1); }
    if (Page == TEXT("Map")) { MapTime += Dt; }
    if (Targets.Num() && (Page == TEXT("Title") || Page == TEXT("Expression") || Page == TEXT("Pose") || Page == TEXT("Duo") || Page == TEXT("Extra") || Page == TEXT("Map")))
    {
        if (Just(EKeys::Up) || Just(EKeys::Down))
        {
            Focus = Focus == -1 ? 0 : (Focus + Targets.Num() + (Just(EKeys::Up) ? -1 : 1)) % Targets.Num();
            M.Media->Sound(TEXT("over"));
        }
        if (Just(EKeys::Enter) && (Page != TEXT("Map") || Focus >= 0))
        {
            const FTarget Choice = Targets[FMath::Max(Focus, 0)];
            M.Media->Sound(TEXT("main"));
            Execute(Choice.Command, Choice.Value);
        }
    }
}

void FAnzuMenu::FState::Volume()
{
    SetFraction(Slider,(MX-Rail.X)/Rail.W);
}

void FAnzuMenu::FState::Pointer(APlayerController* PC)
{
    float PX, PY;
    if (!PC->GetMousePosition(PX, PY)) { PX = PY = -1; }
    if (PX != MX || PY != MY) { Focus = -1; }
    MX = PX;
    MY = PY;
    bHeld = PC->IsInputKeyDown(EKeys::LeftMouseButton);
    if (Page==TEXT("Meditation") && Scale>0.f)
    {
        const float X=(MX-OX)/Scale-467.f, Y=(MY-OY)/Scale-356.f;
        const float R=X*X+Y*Y;
        if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) && R<149.f*149.f) bDial=true;
        if (bDial)
        {
            if (MX>=0 && MY>=0 && R>64.f)
                M.TargetHour=(24+FMath::RoundToInt(FMath::Atan2(X,-Y)*12.f/UE_PI))%24;
            Down=Hover=-1;
            bDial=bHeld;
            return;
        }
    }
    int32 At = -1;
    for (int32 I = Targets.Num() - 1; I >= 0; --I)
    {
        if (Targets[I].Contains(MX, MY)) { At = I; break; }
    }
    if (At >= 0 && Hover != At && Page != TEXT("Photo")) { M.Media->Sound(TEXT("over")); }
    Hover = At;

    if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        Down = At;
        if (At >= 0 && Targets[At].Command == TEXT("Volume"))
        {
            Slider = Targets[At].Value;
            Rail = Targets[At].Area;
        }
    }
    if (Slider >= 0)
    {
        if (MX >= 0) { Volume(); }
        if (!bHeld) { Slider = Down = -1; SaveSettings(); M.Media->Sound(TEXT("sub")); }
        return;
    }
    if (PC->WasInputKeyJustReleased(EKeys::LeftMouseButton))
    {
        const int32 Start = Down;
        Down = -1;
        if (At == Start && At >= 0)
        {
            const FTarget Choice = Targets[At];
            M.Media->Sound(!Question.IsEmpty() ? TEXT("conf") : Page == TEXT("Title") ? TEXT("main") : TEXT("sub"));
            Execute(Choice.Command, Choice.Value);
        }
        else if (At < 0 && !Question.Len())
        {
            const float SideEdge = Width - 154 * 1.24f * Scale;
            const float MenuTop = Height - 404 * 1.24f * Scale;
            if ((Page == TEXT("Menu") && (MX < SideEdge || MY < MenuTop)) ||
                ((Page == TEXT("Expression") || Page == TEXT("Pose") || Page == TEXT("Duo")) &&
                (MX < Width - 246 * Scale || MX > Width - 32 * Scale || FMath::Abs(MY - Height / 2) > 268 * Scale)))
            {
                Change(TEXT("Walk"));
            }
            else if (Page == TEXT("Photo")) { Step(MX < Width / 2 ? -1 : 1); }
        }
    }
}

void FAnzuMenu::Init(bool bShowTitle)
{
    if (GRHIDeviceIsIntegrated || GMaxRHIFeatureLevel<ERHIFeatureLevel::SM6)
    {
        Quality=AnzuGraphics::Integrated;
        Upscale=AnzuGraphics::Profiles[Quality].Scaler;
    }
    State = MakeShared<FState>(*this);
    State->Initialize();
    State->Change(bShowTitle ? TEXT("Title") : TEXT("Walk"));
}

void FAnzuMenu::ChooseQuality(int32 Id)
{
    Quality=AnzuGraphics::Safe(Id);
    Graphics=AnzuGraphics::FTuning{};
    Upscale=AnzuGraphics::Profiles[Quality].Scaler;
    Action(TEXT("quality"));
    State->SaveSettings();
}

bool FAnzuMenu::Tick(APlayerController* PC, float Dt)
{
    if (!State || !PC) { return false; }
    FState& S = *State;
    if (S.Update.Busy())
    {
        if (S.Update.Poll()) { Action(TEXT("exit")); }
        else if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))
        {
            S.Update.Cancel();
        }
        return true;
    }
    const bool bWasOpen = Active();
    if (S.Capture.IsValid() && !FScreenshotRequest::IsScreenshotRequested())
    {
        UGameViewportClient::OnScreenshotCaptured().Remove(S.Capture);
        S.Capture.Reset();
    }
    if (S.PreviewEnd>0.)
    {
        const double Remaining=S.PreviewEnd-FPlatformTime::Seconds();
        if (Remaining<=0.) { S.Back(); return true; }
        S.Question=FString::Printf(TEXT("保留显示设置吗？  %d 秒后还原"),FMath::CeilToInt32(Remaining));
    }
    const FName Previous = S.Page;
    const bool bRebinding = S.Editing >= 0 || S.PadEdit>=0;
    S.Keyboard(PC, Dt);
    if (Active() && Previous==S.Page && !bRebinding && (!Pad.bUsing || S.Slider>=0)) { S.Pointer(PC); }
    if (!S.bCursorSet || S.bCursor != Active())
    {
        S.bCursor = Active();
        S.bCursorSet = true;
        PC->SetShowMouseCursor(S.bCursor);
        if (S.bCursor)
        {
            PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        }
        else { PC->SetInputMode(FInputModeGameOnly()); }
    }
    return bWasOpen || Active();
}

bool FAnzuMenu::Active() const { return State && State->Page != TEXT("Walk"); }
bool FAnzuMenu::InTitle() const { return State && State->bTitle; }

FKey FAnzuMenu::Key(FKey Default) const
{
    if (!State) { return Default; }
    int32 Id = State->Defaults.Find(Default);
    return Id >= 0 ? State->Bindings[Id] : Default;
}

void FAnzuMenu::Remember()
{
    using namespace AnzuMenuUI;
    if (!State || InTitle() || !Snapshot) { return; }
    const FData Data = Snapshot();
    Data->SetStringField(TEXT("stamp"), FDateTime::Now().ToString(TEXT("%Y.%m.%d   %H:%M")));
    Write(SlotPath(-1), Data);
}

void FAnzuMenu::TestOpen(FName Page)
{
    State->bTravel = Page == TEXT("Travel");
    if (Page == TEXT("Photo")) { State->Change(TEXT("Album")); }
    if (Page == TEXT("Travel") || Page == TEXT("Menu") || Page == TEXT("Pose") || Page == TEXT("Expression"))
    {
        State->bTitle = false;
    }
    State->Change(State->bTravel ? TEXT("Menu") : Page);
}

void FAnzuMenu::FState::Fill(FRect R, FLinearColor C)
{
    Canvas->DrawRect(C, OX + R.X * Scale, OY + R.Y * Scale, R.W * Scale, R.H * Scale);
}

void FAnzuMenu::FState::Text(const FString& S, FRect R, float Size, FLinearColor C, int32 Align)
{
    if (S.IsEmpty()) { return; }
    UFont* Face = M.Media->Font();
    float TW = 0, TH = 0;
    Canvas->GetTextSize(S, TW, TH, Face, 1.f);
    const float K = FMath::Min(Size / 16.f, R.W / FMath::Max(1.f, TW));
    const float X = R.X + (R.W - TW * K) * (.5f + .5f * Align);
    const float Y = R.Y + (R.H - TH * K) * .5f;
    Canvas->DrawText(S, C, FMath::RoundToFloat(OX + X * Scale), FMath::RoundToFloat(OY + Y * Scale), Face, K * Scale);
}

void FAnzuMenu::FState::Image(UTexture2D* T, FRect R, float Opacity, FRect UV)
{
    if (!T || Opacity <= 0) { return; }
    Canvas->DrawTexture(T, OX + R.X * Scale, OY + R.Y * Scale, R.W * Scale, R.H * Scale,
        UV.X, UV.Y, UV.W, UV.H, FLinearColor(1, 1, 1, Opacity));
}

void FAnzuMenu::FState::Art(const FString& Name, FRect R, float Opacity, FRect UV)
{
    const FString* Alias = Aliases.Find(Name);
    Image(M.Media->Image(Alias ? *Alias : Name), R, Opacity, UV);
}

void FAnzuMenu::FState::Layer(const FString& Name)
{
    const FString Asset = Name + TEXT("_base");
    const FRect R = Layout.FindRef(Name), A = Layout.FindRef(Asset);
    Art(Asset, {R.X + A.X, R.Y + A.Y, A.W, A.H});
}

void FAnzuMenu::FState::Paper(const FString& Name, float Opacity)
{
    const float Fit = FMath::Max(Width / 1280, Height / 720) / Scale;
    Art(Name, {640 - 640 * Fit, 360 - 360 * Fit, 1280 * Fit, 720 * Fit}, Opacity);
}

void FAnzuMenu::FState::Clover(float X, float Y, float D)
{
    Art(TEXT("leaf"), {X,Y,D,D}, 1, {0,.48f,1,.04f});
}

int32 FAnzuMenu::FState::Hit(FRect R, FName Command, int32 Value, FRect Icon)
{
    auto ToScreen = [&](FRect Box)
    {
        return FRect{OX + Box.X * Scale, OY + Box.Y * Scale, Box.W * Scale, Box.H * Scale};
    };
    const int32 Id = Targets.Add(FTarget{ToScreen(R), Command, Value, ToScreen(Icon)});
    const bool bOver = !M.Pad.bUsing && Targets[Id].Contains(MX, MY);
    if (Down == Id && bHeld && bOver) { return 2; }
    return (Focus >= 0 ? Focus == Id : bOver) ? 1 : 0;
}

void FAnzuMenu::FState::Button(const FString& Name, FName Command, int32 Value, bool bSelected,
    bool bEnabled, FRect Override, const FString& Sub)
{
    using namespace AnzuMenuUI;
    FRect R = Override.W > 0 ? Override : Layout.FindRef(Name);
    if (Name.StartsWith(TEXT("title_"))) { R.H = 60; }
    const int32 Mode = bEnabled ? Hit(R, Command, Value) : 0;
    FString Suffix;
    if (Name == TEXT("quickmenu_tab"))
    {
        const bool bOn = Mode == 2 ? !bSelected : bSelected;
        Suffix = Mode == 1 ? (bOn ? TEXT("_over_on") : TEXT("_over_off")) : (bOn ? TEXT("_on") : TEXT("_off"));
    }
    else { Suffix = bSelected || Mode == 2 ? TEXT("_on") : Mode == 1 ? TEXT("_over") : TEXT("_normal"); }
    const FString Id = Name + Suffix;
    const FRect A = Layout.FindRef(Id);
    float Opacity = bEnabled ? 1.f : .39f;
    if (Sub.IsEmpty()) { Art(Id, {R.X + A.X, R.Y + A.Y, A.W, A.H}, Opacity); }
    else
    {
        Art(Id, {R.X + A.X, R.Y + A.Y, A.W, 13}, Opacity, {0, 0, 1, 13.f / 19});
        Text(Sub, {R.X, R.Y + 21, 88, 9}, 8, FLinearColor(.28f,.11f,.03f,Opacity), 1);
    }
}

void FAnzuMenu::FState::Link(const FString& Caption, FRect R, FName Command, int32 Value, float Size)
{
    using namespace AnzuMenuUI;
    const int32 Mode = Hit(R, Command, Value);
    if (Mode) { Fill(R, Mode == 2 ? Pressed : Over); }
    Text(Caption, R, Size, Mode ? Sage : Ink);
}

void FAnzuMenu::FState::Full(const FString& Name)
{
    Paper(TEXT("extra_bgm_bg_base"));
    if (!Name.IsEmpty())
    {
        if (Name != TEXT("config")) { Layer(Name + TEXT("_bg")); }
        Layer(Name + TEXT("_uframe"));
    }
    Layer(TEXT("config_dframe"));
    Button(TEXT("config_back"), TEXT("Back"));
}

void FAnzuMenu::FState::Cover()
{
    using namespace AnzuMenuUI;
    const float Alpha = FMath::SmoothStep(10.f, 12.f, SceneTime);
    Paper(Scenery(Season));
    if (Alpha > 0) { Paper(Scenery(Season + 1), Alpha); }
    Layer(TEXT("title_title_logo"));
    const FLinearColor Outline(.038f, .078f, .006f, .96f);
    for (int32 I = 0; I < 8; ++I)
    {
        const float Angle = I * UE_PI / 4.f;
        Text(TEXT("Anzu Edition"), {676 + 1.5f * FMath::Cos(Angle), 233 + 1.5f * FMath::Sin(Angle), 198, 40}, 23, Outline);
    }
    Text(TEXT("Anzu Edition"), {676,233,198,40}, 23, FLinearColor(1,.97f,.61f));
}

void FAnzuMenu::FState::LoadingPage()
{
    Cover();
    const float K = M.LoadingFraction;
    const FLinearColor Milk(1.f,.973f,.880f,1.f), Mint(.645f,.850f,.235f,1.f);
    const FLinearColor Shade(.032f,.049f,.024f,.65f);
    const float Left = 293.f, WidthBar = 694.f;
    Fill({267,565,746,92},Shade);
    Fill({267,565,746,1},FLinearColor(.96f,.87f,.63f,.56f));
    Text(M.LoadingStage, {Left,577,440,30},18,Milk,-1);
    Text(M.LoadingCount, {Left+421,578,188,28},14,Milk,1);
    Text(FString::Printf(TEXT("%d%%"),FMath::FloorToInt(100.f*K)),{Left+613,576,81,32},20,Mint,1);
    Fill({Left,624,WidthBar,5},FLinearColor(.97f,.91f,.73f,.29f));
    if (K>0) Fill({Left,624,WidthBar*K,5},Mint);
    Clover(Left+WidthBar*K-11.5f,615.f,23.f);
}

void FAnzuMenu::FState::Title()
{
    using namespace AnzuMenuUI;
    Cover();
    Button(TEXT("title_start"), TEXT("Start"));
    Button(TEXT("title_continue"), TEXT("Restore"), -1, false, bHaveContinue);
    Button(TEXT("title_load"), TEXT("Load"));
    Button(TEXT("title_extra"), TEXT("Extra"));
    Button(TEXT("title_config"), TEXT("Config"));
    Button(TEXT("title_exit"), TEXT("Quit"));
    const bool Busy = Update.Busy();
    const int32 Mode = Busy ? 0 : Hit({1124,541,124,149}, TEXT("OnlineUpdate"));
    const float D = Mode == 2 ? 104.f : Mode ? 122.f : 112.f;
    Art(TEXT("OnlineUpdate"), {1186-D*.5f,655-D,D,D}, Busy ? .65f : 1.f);
    const FRect Caption{1124,655,124,34};
    Fill(Caption, Mode ? Sage : FLinearColor(.07f,.036f,.019f,.84f));
    Text(Busy ? TEXT("更新中") : TEXT("检查更新"), Caption, 17, FLinearColor::White);
    if (!Update.Status.IsEmpty())
    {
        Fill({763,632,345,57}, FLinearColor(.033f,.046f,.022f,.91f));
        Text(Update.Status,{773,632,325,Busy ? 32.f : 57.f},16,FLinearColor::White);
        if (Busy)
        {
            Text(TEXT("完成后自动重启    Esc / B 取消"),{773,662,325,21},12,FLinearColor(.84f,.9f,.61f));
            if (Update.Progress > 0.f) { Fill({763,686,345*Update.Progress,3},FLinearColor(.6f,.84f,.15f)); }
        }
    }
}

void FAnzuMenu::FState::Side()
{
    using namespace AnzuMenuUI;
    Scale *= 1.24f;
    OX = Width - 1280 * Scale;
    OY = Height - 720 * Scale;
    Layer(TEXT("quickmenu_base"));
    Hit({1126,665,39,55}, TEXT("Walk"));
    auto Row = [&](const FString& English, const FString& Label, float Y, FName Command)
    {
        const int32 Mode = Hit({1172,Y,99,28}, Command);
        if (Mode) { Fill({1172,Y,99,28}, Mode == 2 ? Pressed : Over); }
        Text(English, {1172,Y+4,88,17}, 14, Mode ? Sage : Ink, 1);
        Text(Label, {1172,Y+20,88,10}, 8, FLinearColor(.28f,.11f,.03f), 1);
    };
    if (bTravel)
    {
        const float Spacing = 23.f;
        float Top = M.bCanInvite ? 351.f : 374.f;
        auto TravelRow = [&](const FString& Label, FName Command)
        {
            const FRect Area{1172,Top,99,Spacing-1.f};
            const int32 Mode = Hit(Area, Command);
            if (Mode) { Fill(Area, Mode == 2 ? Pressed : Over); }
            Text(Label, {1172,Top,88,Spacing-1.f}, 13, Mode ? Sage : Ink, 1);
            Top += Spacing;
        };
        TravelRow(M.bAnri ? TEXT("切换至杏铃") : TEXT("切换至杏璃"), TEXT("switchcharacter"));
        TravelRow(M.bUniform ? (M.bAnri ? TEXT("换上 OL 装") : TEXT("爱丽丝服")) : TEXT("换上校服"), TEXT("outfit"));
        TravelRow(TEXT("切换姿势"), TEXT("Pose"));
        if (M.bCanInvite) TravelRow(TEXT("双人合照"), TEXT("Duo"));
        TravelRow(M.bPhoto ? TEXT("退出摄影") : TEXT("进入摄影"), TEXT("Camera"));
        TravelRow(TEXT("旅行相册"), TEXT("Album"));
    }
    else
    {
        const bool bQuick = Slots.FindRef(0).IsValid();
        Button(TEXT("quickmenu_q_save"), TEXT("Store"), 0, false, true, {}, TEXT("快速保存"));
        Button(TEXT("quickmenu_q_load"), TEXT("ChooseSlot"), 0, false, bQuick, {}, TEXT("快速读取"));
        if (bQuick && Targets.Last().Area.Contains(MX, MY))
        {
            Layer(TEXT("qlpopup_base"));
            SlotLabel(0, {938,318,237,258}, true);
        }
        Button(TEXT("quickmenu_save"), TEXT("Save"), 0, false, true, {}, TEXT("保存进度"));
        Button(TEXT("quickmenu_load"), TEXT("Load"), 0, false, true, {}, TEXT("读取进度"));
    }
    Row(TEXT("Help"), TEXT("操作说明"), 491, TEXT("Help"));
    Row(TEXT("Map"), TEXT("巡礼地图"), 520, TEXT("Map"));
    Button(TEXT("quickmenu_config"), TEXT("Config"), 0, false, true, {}, TEXT("环境设置"));
    Button(TEXT("quickmenu_title"), TEXT("Home"), 0, false, true, {}, TEXT("返回标题"));
    Button(TEXT("quickmenu_exit"), TEXT("Quit"), 0, false, true, {}, TEXT("退出"));
    Button(TEXT("quickmenu_tab"), TEXT("Tab"), 0, bTravel);
    Link(bTravel ? TEXT("存读档") : TEXT("散步"), {1205,681,62,36}, TEXT("Tab"), 0, 12);
}

void FAnzuMenu::FState::Selector()
{
    using namespace AnzuMenuUI;
    const bool bPose = Page == TEXT("Pose");
    const bool bDuo = Page == TEXT("Duo");
    OX = Width - 246 * Scale;
    OY = Height * .5f - 268 * Scale;
    Fill({3,5,214,536}, FLinearColor(.02f,.009f,.004f,.28f));
    Fill({0,0,214,536}, FLinearColor(1,.955f,.89f,.96f));
    Fill({0,0,4,536}, Gold);
    Text(bDuo ? TEXT("Duet") : bPose ? TEXT("Pose") : TEXT("Expression"), {25,12,134,35}, 22, Ink, -1);
    Text(bDuo ? TEXT("杏铃与杏璃") : bPose ? TEXT("姿势") : TEXT("表情与动作"), {26,45,135,20}, 13, Ink, -1);
    Clover(153,20,39);
    Fill({22,76,170,1}, Gold);
    auto Row = [&](FName Command, const FString& Label, float Y, bool bEnabled)
    {
        FRect R{15,Y,185,bPose ? 39.f : 36.f};
        const bool bActive = bDuo ? Command == FName(AnzuPair::Shots[M.PairPose].Command) : Command == M.Motion || (Command == TEXT("idle") && M.Motion.IsNone()) ||
            (Command == TEXT("bunny") && M.Motion == TEXT("hop")) || (Command == TEXT("jacks") && M.Motion == TEXT("pose10"));
        if (bActive) { Fill(R, Over); Clover(28,Y+(R.H-22.f)*.5f,22); }
        const int32 Mode = bEnabled ? Hit(R, Command) : 0;
        if (Mode) { Fill(R, Mode == 2 ? Pressed : Over); }
        Text(Label, {65,Y,130,R.H}, 17, bEnabled ? Ink : FLinearColor(.32f,.30f,.27f), -1);
    };
    if (bDuo)
    {
        Text(TEXT("杏璃服装"),{22,83,170,23},14,Ink,-1);
        auto Outfit=[&](float X,FName Cmd,const TCHAR* Caption,bool Selected)
        {
            const FRect Area{X,111,82,35};
            const int32 Mode=Hit(Area,Cmd);
            Fill(Area,Mode==2?Pressed:Selected?Sage:Mode?Over:FLinearColor(.88f,.81f,.68f,1.f));
            Text(Caption,Area,16,Selected && Mode!=2?FLinearColor::White:Ink);
        };
        Outfit(22,TEXT("guestSchool"),TEXT("校服"),M.bGuestUniform);
        Outfit(110,TEXT("guestOffice"),TEXT("OL 装"),!M.bGuestUniform);
        Text(M.PairPose ? TEXT("合照姿势") : TEXT("邀请杏璃一起拍照"),{22,153,170,24},14,Ink,-1);
        for (int32 I = 1; I < UE_ARRAY_COUNT(AnzuPair::Shots); ++I)
        {
            const auto& Shot = AnzuPair::Shots[I];
            const float Y = 180.f + (I - 1) * 37.f;
            Row(Shot.Command, Shot.Label, Y, true);
            if (I != M.PairPose) Text(FString::Printf(TEXT("%02d"), I), {28,Y,31,36}, 12, Sage);
        }
        Fill({22,405,170,1}, Gold);
        Row(AnzuPair::Shots[0].Command, M.PairPose ? AnzuPair::Shots[0].Label : TEXT("保持单人"), 412, true);
        Text(TEXT("选择后可自由取景"), {15,472,184,24}, 13, Ink);
        Text(M.Key(EKeys::Enter).GetDisplayName().ToString() + TEXT("   拍照"), {15,497,184,24}, 13, Sage);
        return;
    }
    Row(TEXT("idle"), TEXT("自然"), 85, true);

    if (bPose)
    {
        for (int32 I = 0; I < 10; ++I)
        {
            const FName Id(*FString::Printf(TEXT("pose%d"), I));
            Row(Id, I == 0 ? FString(TEXT("招手")) : FString::Printf(TEXT("姿势   %02d"), I + 1), 125.f + 40 * I, M.bStanding);
        }
        return;
    }
    const TCHAR* const Faces[] = {TEXT("开心招手"), TEXT("眨眼比 V"), TEXT("害羞捧脸"), TEXT("惊讶"), TEXT("难过落泪"), TEXT("开怀大笑")};
    for (int32 I = 0; I < 6; ++I)
    {
        Row(FName(*FString::Printf(TEXT("mood%d"), I+4)), Faces[I], 122.f + I * 37, true);
    }
    Fill({22,347,170,1}, Gold);
    Text(M.bStanding ? TEXT("动作") : TEXT("动作 · 站立时可用"), {26,352,167,21}, 13, Ink, -1);
    Row(TEXT("bunny"), TEXT("兔子跳"), 375, M.bStanding);
    Row(TEXT("jacks"), TEXT("开合跳"), 412, M.bStanding);
    Row(TEXT("noseFan"), TEXT("捂鼻子散味舞"), 449, M.bStanding);
    Row(TEXT("flowerHands"), TEXT("摇花手"), 486, M.bStanding);
}

void FAnzuMenu::FState::SlotLabel(int32 Id, FRect R, bool bQuick)
{
    using namespace AnzuMenuUI;
    const FData Data = Slots.FindRef(Id);
    if (!Data) { return; }
    if (!Images.Contains(Id))
    {
        FString Encoded;
        TArray<uint8> Buffer;
        UTexture2D* T = nullptr;
        if (Data->TryGetStringField(TEXT("thumb"), Encoded) && FBase64::Decode(Encoded, Buffer))
        {
            T = FImageUtils::ImportBufferAsTexture2D(Buffer);
        }
        Images.Add(Id, TStrongObjectPtr<UTexture2D>(T));
    }
    Image(Images.FindChecked(Id).Get(), {R.X+9,R.Y+12,192,108});
    const float X = R.X + (bQuick ? 11 : 208), Y = R.Y + (bQuick ? 130 : 14);
    bool bSea = false, bNight = false, bSchool = false;
    Data->TryGetBoolField(TEXT("coast"), bSea);
    Data->TryGetBoolField(TEXT("night"), bNight);
    Data->TryGetBoolField(TEXT("uniform"), bSchool);
    FString Stamp;
    Data->TryGetStringField(TEXT("stamp"), Stamp);
    Text(Stamp, {X,Y,153,17}, 13, Ink, -1);
    Text(bSea ? TEXT("伊豆  ·  爪木埼灯台") : TEXT("横滨  ·  山手公园"), {X,Y+21,190,21}, 16, Ink, -1);
    Text(FString(bNight ? TEXT("夜晚") : TEXT("白天")) + (bSchool ? TEXT("     /     校服") : TEXT("     /     爱丽丝服")),
        {X,Y+48,187,21}, 14, Ink, -1);
}

void FAnzuMenu::FState::Cards()
{
    using namespace AnzuMenuUI;
    const bool bSave = Page == TEXT("Save");
    Full(bSave ? TEXT("save") : TEXT("load"));
    for (int32 I = 0; I < 10; ++I)
    {
        Button(FString::Printf(TEXT("save_page%02d"), I+1), TEXT("SlotPage"), I, SlotPage == I);
    }
    for (int32 I = 0; I <= 8; ++I)
    {
        const bool bQuick = I == 8;
        const int32 Id = bQuick ? 0 : SlotPage * 8 + I + 1;
        const FRect R = Layout.FindRef(bQuick ? FString(TEXT("save_data_q")) : FString::Printf(TEXT("save_data%d"), I));
        const FString Style = bQuick ? TEXT("save_data_q") : TEXT("save_data0");
        Art(Style + TEXT("_normal"), R);
        SlotLabel(Id, R, bQuick);
        if (!bQuick) { Text(FString::Printf(TEXT("%02d"), Id), {R.X+359,R.Y+10,36,20}, 13, Gold, 1); }
        if (bSave || Slots.FindRef(Id)) { Button(Style + TEXT("_waku"), TEXT("ChooseSlot"), Id, false, true, R); }
    }
}

void FAnzuMenu::MouseDelta(APlayerController* PC,float& X,float& Y) const
{
    PC->GetInputMouseDelta(X,Y);
    X=X*Sensitivity+Pad.Look.X;
    Y=Y*Sensitivity+Pad.Look.Y;
}

void FAnzuMenu::FState::ReadVideo()
{
    auto* Options=UGameUserSettings::GetGameUserSettings();
    Desktop=Options->GetDesktopResolution();
    auto* V=GEngine->GameViewport->Viewport;
    SavedMode=V->GetWindowMode();
    SavedSize=SavedMode==EWindowMode::WindowedFullscreen?Desktop:V->GetSizeXY();
    ChooseMode(SavedMode);
}

void FAnzuMenu::FState::ChooseMode(EWindowMode::Type Mode)
{
    SelectedMode=Mode;
    Resolutions.Reset();
    if (Mode==EWindowMode::WindowedFullscreen)
    {
        SelectedSize=Desktop;
        Resolutions.Add(Desktop);
    }
    else
    {
        if (Mode==EWindowMode::Fullscreen)
        {
            TArray<FIntPoint> Supported;
            UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
            for (FIntPoint Size:Supported)
            {
                if (Size.X>=1024 && Size.Y>=600 && Size.X<=Desktop.X && Size.Y<=Desktop.Y) Resolutions.AddUnique(Size);
            }
            Resolutions.AddUnique(Desktop);
        }
        else
        {
            const FIntPoint Sizes[]={{960,540},{1024,576},{1152,648},{1280,720},{1280,800},{1366,768},
                {1440,810},{1440,900},{1600,900},{1680,1050},{1920,1080},{1920,1200},{2048,1152},{2304,1296},
                {2560,1080},{2560,1440},{2880,1620},{3200,1800},{3440,1440},{3840,2160}};
            for (FIntPoint Size:Sizes)
            {
                if (Size.X+16<=Desktop.X && Size.Y+48<=Desktop.Y) Resolutions.Add(Size);
            }
            if (Resolutions.IsEmpty()) Resolutions.Add({800,450});
            if (WindowSize.X>=800 && WindowSize.Y>=450 && WindowSize.X<Desktop.X && WindowSize.Y<Desktop.Y)
                Resolutions.AddUnique(WindowSize);
        }
        if (Mode==SavedMode && SavedSize.X>0 && SavedSize.Y>0) Resolutions.AddUnique(SavedSize);
        Resolutions.Sort([](const FIntPoint& A,const FIntPoint& B){return A.X==B.X?A.Y<B.Y:A.X<B.X;});
        SelectedSize=Mode==SavedMode?SavedSize:Mode==EWindowMode::Fullscreen?Desktop:WindowSize;
        if (!Resolutions.Contains(SelectedSize))
        {
            SelectedSize=Resolutions[0];
            for (auto R:Resolutions) if (R.X<=Desktop.X*.83f && R.Y<=Desktop.Y*.83f) SelectedSize=R;
        }
    }
    SizePage=FMath::Max(0,Resolutions.IndexOfByKey(SelectedSize))/9;
}

void FAnzuMenu::FState::SetVideo(EWindowMode::Type Mode,FIntPoint Size)
{
    auto* Options=UGameUserSettings::GetGameUserSettings();
    Options->SetFullscreenMode(Mode);
    Options->SetScreenResolution(Size);
    Options->ApplyResolutionSettings(false);
    Hover=Down=-1;
    Targets.Reset();
}

void FAnzuMenu::FState::KeepVideo()
{
    auto* Options=UGameUserSettings::GetGameUserSettings();
    Options->ConfirmVideoMode();
    Options->SaveSettings();
    if (SelectedMode==EWindowMode::Windowed) WindowSize=SelectedSize;
    SavedMode=SelectedMode;
    SavedSize=SelectedSize;
    PreviewEnd=0.;
    SaveSettings();
    M.Action(TEXT("upscale"));
}

void FAnzuMenu::FState::DisplayPage()
{
    using namespace AnzuMenuUI;
    const TCHAR* const Modes[] = {TEXT("全屏"), TEXT("无边框全屏"), TEXT("窗口化")};
    using namespace AnzuGraphics;
    const TCHAR* const Scalers[] = {TEXT("TSR"), TEXT("DLSS 质量"), TEXT("DLSS 均衡"), TEXT("DLSS 性能"), TEXT("DLAA"), TEXT("TAA"), TEXT("FXAA")};
    auto Caption = [this](const TCHAR* Name, float Y)
    {
        Text(Name, {222,Y,166,33}, 16, Ink, -1);
    };
    auto Option = [this](const FString& Label, FRect R, FName Command, int32 Value, bool bChosen)
    {
        const int32 State = Hit(R, Command, Value);
        Fill(R, State == 2 ? Pressed : (State || bChosen) ? Over : FLinearColor(1,1,1,.8f));
        const float Edge = bChosen ? 2.f : 1.f;
        Fill({R.X,R.Y+R.H-Edge,R.W,Edge}, bChosen ? Sage : Gold);
        Text(Label, R, 15, bChosen || State ? Sage : Ink);
    };
    auto Cell = [](int32 Index, int32 Count, float Y)
    {
        const float Step = 668.f / Count;
        return FRect{402+Step*Index,Y,Step-12,33};
    };
    if (Page==TEXT("Graphics"))
    {
        Caption(TEXT("画质预设"),218);
        for (int32 I=0;I<AnzuGraphics::Count;++I)
        {
            const int32 Id=AnzuGraphics::Order[I];
            Option(AnzuGraphics::Names[Id],Cell(I,AnzuGraphics::Count,218),TEXT("Quality"),Id,Id==M.Quality);
        }
        const int32 BaseMode=Profiles[M.Quality].Scaler;
        const bool bCustom=M.Graphics.Custom() || M.Upscale!=(M.bDLSS || !IsDLSS(BaseMode)?BaseMode:0);
        Text(Descriptions[M.Quality],{223,254,791,31},14,Sage,-1);
        Fill({196,289,888,1},Gold);
        Caption(TEXT("内部渲染比例"),299);
        if (IsDLSS(M.Upscale))
        {
            Text(TEXT("由 DLSS / DLAA 控制，可在「显示」切换抗锯齿方式"),{402,299,656,33},15,Ink,-1);
        }
        else
        {
            for (int32 I=0;I<UE_ARRAY_COUNT(Scales);++I)
            {
                const int32 N=Scales[I];
                const FString Name=N?FString::Printf(TEXT("%d%%"),N):FString(TEXT("自动"));
                Option(Name,Cell(I,UE_ARRAY_COUNT(Scales),299),TEXT("Scale"),N,N==M.Graphics.Scale);
            }
        }
        static const TCHAR* OptionLabels[]={TEXT("全局光照"),TEXT("反射与镜面"),TEXT("阴影"),TEXT("纹理细节"),TEXT("植被与视距"),TEXT("云雾、雨及水景")};
        static const TCHAR* Choices[][5]={
            {TEXT("关闭"),TEXT("基础"),TEXT("高"),TEXT("超高"),TEXT("电影")},
            {TEXT("关闭"),TEXT("屏幕空间"),TEXT("高"),TEXT("超高"),TEXT("电影")},
            {TEXT("关闭"),TEXT("低"),TEXT("高"),TEXT("超高"),TEXT("电影")},
            {TEXT("节省显存"),TEXT("低"),TEXT("标准"),TEXT("精细")},
            {TEXT("最简"),TEXT("近景"),TEXT("中景"),TEXT("完整")},
            {TEXT("最简"),TEXT("基础"),TEXT("高"),TEXT("完整")}
        };
        for (int32 I=0;I<AnzuGraphics::Options;++I)
        {
            const float Y=337.f+36.f*I;
            Caption(OptionLabels[I],Y);
            const int32 Value=M.Graphics.Get(M.Quality,AnzuGraphics::EOption(I));
            for (int32 J=0;J<=Maxima[I];++J)
                Option(Choices[I][J],Cell(J,Maxima[I]+1,Y),TEXT("Option"),10*I+J,J==Value);
        }
        Fill({196,553,888,1},Gold);
        const int32 Limit=M.Graphics.Limit<0?Profiles[M.Quality].FPS:M.Graphics.Limit;
        const FString Cap=Limit?FString::Printf(TEXT("上限 %d FPS"),Limit):FString(TEXT("不限帧"));
        Text(FString::Printf(TEXT("%s%s    %s   %.0f%%     %s"),AnzuGraphics::Names[M.Quality],
            bCustom?TEXT(" · 自定义"):TEXT(""),Scalers[M.Upscale],M.Graphics.ActualScale,*Cap),{222,569,594,39},15,Ink,-1);
        Option(TEXT("恢复本档默认值"),{833,571,226,36},TEXT("ResetPreset"),M.Quality,false);
        return;
    }
    Caption(TEXT("帧率上限"),218);
    for (int32 I=0;I<UE_ARRAY_COUNT(Caps);++I)
    {
        const int32 N=Caps[I];
        const FString Name=N<0?FString(TEXT("随预设")):N?FString::FromInt(N):FString(TEXT("不限"));
        Option(Name,Cell(I,UE_ARRAY_COUNT(Caps),218),TEXT("LimitFPS"),N,N==M.Graphics.Limit);
    }
    Caption(TEXT("抗锯齿与超分辨率"),259);
    constexpr int32 ScalerOrder[]={6,5,0,1,2,3,4};
    const int32 Available=M.bDLSS?7:3;
    for (int32 I=0;I<Available;++I)
    {
        const int32 Mode=ScalerOrder[I];
        Option(Scalers[Mode],Cell(I,Available,259),TEXT("Scaler"),Mode,Mode==M.Upscale);
    }

    Caption(TEXT("硬件光线追踪"),300);
    Caption(TEXT("显示实时帧率"),341);
    for (int32 I=0; I<2; ++I)
    {
        const TCHAR* Label = I ? TEXT("关") : TEXT("开");
        if (M.bRTSupported && M.UsesLumen())
        {
            Option(Label,Cell(I,2,300),TEXT("HardwareRT"),1-I,M.bHardwareRT==(I==0));
        }
        Option(Label,Cell(I,2,341),TEXT("ShowFPS"),1-I,M.bShowFPS==(I==0));
    }
    if (!M.bRTSupported || !M.UsesLumen()) Text(M.bRTSupported?TEXT("需先开启全局光照或高档反射"):TEXT("当前设备不可用"),{402,300,651,33},15,Ink,-1);
    Fill({196,383,888,1},Gold);
    Caption(TEXT("显示模式"),393);
    for (int32 I=0; I<3; ++I)
    {
        Option(Modes[2-I],Cell(I,3,393),TEXT("Mode"),2-I,int32(SelectedMode)==2-I);
    }
    Caption(TEXT("分辨率"),434);
    if (SelectedMode == EWindowMode::WindowedFullscreen)
    {
        Text(FString::Printf(TEXT("%d × %d     跟随桌面分辨率"),Desktop.X,Desktop.Y),{402,434,656,33},16,Sage,-1);
    }
    else
    {
        for (int32 I=0; I<9; ++I)
        {
            const int32 K=I+9*SizePage;
            if (!Resolutions.IsValidIndex(K)) { break; }
            const auto R=Resolutions[K];
            Option(FString::Printf(TEXT("%d × %d"),R.X,R.Y),Cell(I%3,3,434.f+38.f*(I/3)),TEXT("Size"),K,R==SelectedSize);
        }
        const int32 Pages=(Resolutions.Num()+8)/9;
        if (Pages>1)
        {
            Link(TEXT("上页"),{214,472,55,33},TEXT("SizePage"),(SizePage+Pages-1)%Pages,14);
            Text(FString::Printf(TEXT("%d / %d"),SizePage+1,Pages),{269,472,55,33},14);
            Link(TEXT("下页"),{324,472,55,33},TEXT("SizePage"),(SizePage+1)%Pages,14);
        }
    }
    Fill({196,553,888,1},Gold);
    Text(FString::Printf(TEXT("当前    %s     %d × %d"),Modes[SavedMode],SavedSize.X,SavedSize.Y),
        {222,575,470,38},16,Ink,-1);
    if (SelectedMode!=SavedMode || SelectedSize!=SavedSize)
    {
        Option(TEXT("应用显示模式与分辨率"),{829,575,229,38},TEXT("ApplyVideo"),0,true);
    }
    else { Text(TEXT("已应用"),{829,575,229,38},16,Sage,1); }
}

void FAnzuMenu::FState::Config()
{
    using namespace AnzuMenuUI;
    Full(TEXT("config"));
    Fill({196,202,888,1},Gold);
    auto Tab = [this](float X, FName Target, const TCHAR* Name, const TCHAR* Sub)
    {
        const int32 State=Hit({X,124,140,70},Target);
        const bool bActive=Page==Target || State==2;
        const FString ArtId=bActive ? TEXT("config_tab_game_on") :
            State ? TEXT("config_tab_game_over") : TEXT("config_tab_game_normal");
        const float Height=bActive?79.f:70.f;
        // Repeat the blank linen above the original caption, retaining the original pointer.
        Art(ArtId,{X,124,140,20},1,{0,0,1,20/Height});
        for (int32 Band=0; Band<2; ++Band)
        {
            Art(ArtId,{X,144.f+16*Band,140,16},1,{0,4/Height,1,16/Height});
        }
        Art(ArtId,{X,176,140,Height-52},1,{0,52/Height,1,(Height-52)/Height});
        const FLinearColor Color=bActive ? FLinearColor::White : Ink;
        Text(Name,{X,137,140,32},19,Color);
        Text(Sub,{X,169,140,13},8.5f,Color);
    };
    Tab(321,TEXT("Config"),TEXT("操作"),TEXT("CONTROLS"));
    Tab(487,TEXT("Sound"),TEXT("声音"),TEXT("SOUND"));
    Tab(653,TEXT("Graphics"),TEXT("画质"),TEXT("GRAPHICS"));
    Tab(819,TEXT("Display"),TEXT("显示"),TEXT("DISPLAY"));
    if (Page==TEXT("Display") || Page==TEXT("Graphics")) { DisplayPage(); return; }

    auto Level = [this](const TCHAR* Name, int32 Index, float Y, float Fraction, int32 Percent)
    {
        Text(Name,{223,Y,162,36},17,Ink,-1);
        const int32 State=Hit({402,Y,480,36},TEXT("Volume"),Index);
        Art(TEXT("config_slider_rail"),{402,Y+17,480,2});
        Fill({402,Y+17,480*Fraction,2},Sage);
        Art(Slider==Index ? TEXT("config_slider_on") : State ? TEXT("config_slider_over") : TEXT("config_slider_normal"),
            {389.5f+480*Fraction,Y+5.5f,25,25});
        Text(FString::Printf(TEXT("%d %%"),Percent),{898,Y,77,36},16,Ink,1);
    };
    if (Page==TEXT("Sound"))
    {
        const TCHAR* const Names[]={TEXT("背景音乐"),TEXT("角色语音"),TEXT("菜单音效"),TEXT("载具音效")};
        const float Values[]={M.Music,M.Voice,M.MenuVolume,M.EngineVolume};
        for (int32 I=0; I<4; ++I)
        {
            const float V=FMath::Clamp(Values[I],0.f,1.f);
            Level(Names[I],I==3?9:I,256.f+76*I,V,FMath::RoundToInt(V*100));
        }
        return;
    }

    if (ControlsPage>=3) { PadPage(); return; }
    Level(TEXT("鼠标灵敏度"),3,215,(M.Sensitivity-.2f)/2.8f,FMath::RoundToInt(M.Sensitivity*100));
    Link(TEXT("重置"),{991,215,74,36},TEXT("ResetMouse"),0,15);
    Fill({223,264,835,1},Gold);
    for (int32 I=0; I<12; ++I)
    {
        const int32 K=I+ControlsPage*12;
        if (!Bindings.IsValidIndex(K)) { break; }
        const float X=223.f+I/6*456, Y=278.f+I%6*45;
        Text(Labels[K],{X,Y,160,35},17,Ink,-1);
        const FRect KeyCell{X+170,Y,209,35};
        Fill(KeyCell,Editing==K ? Over : FLinearColor(1,1,1,.78f));
        Fill({X+170,Y+34,209,1},Gold);
        Link(Editing==K ? FString(TEXT("请按新键")) : KeyName(Bindings[K]),KeyCell,TEXT("Rebind"),K);
    }
    Fill({196,553,888,1},Gold);
    Fill({418,576,163,36},FLinearColor(1,1,1,.83f));
    Link(TEXT("手柄设置"),{418,576,163,36},TEXT("ControlsPage"),3,17);
    Link(TEXT("恢复默认按键"),{205,576,166,36},TEXT("ResetKeys"));
    Link(TEXT("上一页"),{763,576,107,36},TEXT("ControlsPage"),(ControlsPage+2)%3);
    Text(FString::Printf(TEXT("%d / 3"),ControlsPage+1),{876,576,76,36});
    Link(TEXT("下一页"),{955,576,107,36},TEXT("ControlsPage"),(ControlsPage+1)%3);
}

UTexture2D* FAnzuMenu::FState::Photo(int32 Id)
{
    using namespace AnzuMenuUI;
    if (Id >= Photos.Num()) { return M.Media->Image(Scenery(Id - Photos.Num())); }
    if (const auto* Found = Images.Find(Id)) { return Found->Get(); }
    UTexture2D* T = nullptr;
    if (Page == TEXT("Photo")) { T = FImageUtils::ImportFileAsTexture2D(Photos[Id]); }
    else
    {
        FImage Source;
        if (FImageUtils::LoadImage(*Photos[Id], Source) && Source.Format == ERawImageFormat::BGRA8)
        {
            int32 W = FMath::Min(Source.SizeX, Source.SizeY * 16 / 9);
            int32 H = FMath::Min(Source.SizeY, Source.SizeX * 9 / 16);
            const FColor* First = Source.AsBGRA8().GetData() + (Source.SizeY - H) / 2 * Source.SizeX + (Source.SizeX - W) / 2;
            TArray<FColor> Pixels, Thumb;
            Pixels.SetNumUninitialized(W * H);
            for (int32 Y = 0; Y < H; ++Y)
            {
                FMemory::Memcpy(Pixels.GetData() + Y * W, First + Y * Source.SizeX, W * sizeof(FColor));
            }
            FImageUtils::ImageResize(W, H, Pixels, 384, 216, Thumb, true);
            T = UTexture2D::CreateTransient(384, 216, PF_B8G8R8A8, NAME_None,
                TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Thumb.GetData()), int64(Thumb.Num()) * sizeof(FColor)));
            if (T) { T->UpdateResource(); }
        }
        else { T = FImageUtils::ImportFileAsTexture2D(Photos[Id]); }
    }
    Images.Add(Id, TStrongObjectPtr<UTexture2D>(T));
    return T;
}

void FAnzuMenu::FState::Album()
{
    using namespace AnzuMenuUI;
    if (Page == TEXT("Photo"))
    {
        Canvas->DrawRect(FLinearColor::Black, 0, 0, Width, Height);
        if (UTexture2D* T = Photo(PhotoIndex))
        {
            const float Fit = FMath::Min(Width / T->GetSizeX(), Height / T->GetSizeY()) / Scale;
            const float W = T->GetSizeX() * Fit, H = T->GetSizeY() * Fit;
            Image(T, {640-W*.5f,360-H*.5f,W,H});
        }
        Button(TEXT("config_back"), TEXT("Back"));
        return;
    }
    Full(TEXT("extra_cg"));
    Text(FString::Printf(TEXT("散步相册    /    %d 张照片    ·    4 张展望台明信片"), Photos.Num()), {72,70,900,34}, 16, Ink, -1);
    const int32 Count = Photos.Num() + 4, Pages = (Count + 14) / 15, Group = PhotoPage / 11;
    for (int32 I = 0; I < 15; ++I)
    {
        const int32 Id = PhotoPage * 15 + I;
        const FRect R = Layout.FindRef(FString::Printf(TEXT("extra_cg_item%d"), I));
        Art(TEXT("extra_cg_item0_normal"), R);
        if (Id >= Count) { continue; }
        Image(Photo(Id), {R.X+10,R.Y+13,192,108});
        Button(TEXT("extra_cg_item0_waku"), TEXT("Photo"), Id, false, true, R);
    }
    for (int32 I = 0; I < 11 && I + Group * 11 < Pages; ++I)
    {
        const int32 N = I + Group * 11;
        Button(FString::Printf(TEXT("extra_cg_page%02d"), I + 1), TEXT("PhotoPage"), N, PhotoPage == N);
    }
    if (Group) { Link(TEXT("前一组"), {180,593,90,36}, TEXT("PhotoPage"), (Group - 1) * 11); }
    if ((Group + 1) * 11 < Pages) { Link(TEXT("后一组"), {1010,593,90,36}, TEXT("PhotoPage"), (Group + 1) * 11); }
}

void FAnzuMenu::FState::Extra()
{
    using namespace AnzuMenuUI;
    Paper(TEXT("extra_bgm_bg_base"));
    Layer(TEXT("title_title_logo"));
    Text(TEXT("E X T R A"), {460,275,360,48}, 23, Ink);
    Fill({455,336,370,1}, Gold);
    const auto Choice = [&](float Y, const FString& Label, const FString& English, FName Command)
    {
        const FRect R{455,Y,370,83};
        const int32 Mode = Hit(R, Command);
        if (Mode) { Fill(R, Mode == 2 ? Pressed : Over); }
        Clover(472,Y+25,32);
        Text(Label, {524,Y+8,232,40}, 22, Mode ? Sage : Ink);
        Text(English, {524,Y+48,232,22}, 14, Gold);
        Fill({455,Y+83,370,1}, Gold);
    };
    Choice(337,TEXT("散步相册"),TEXT("Photo Album"),TEXT("Album"));
    Choice(421,TEXT("角色互动"),TEXT("Anzu"),TEXT("visit"));
    Layer(TEXT("config_dframe"));
    Button(TEXT("config_back"), TEXT("Back"));
}

void FAnzuMenu::FState::Help()
{
    using namespace AnzuMenuUI;
    auto K = [&](int32 I){ return KeyName(Bindings[I]); };
    const FString Walk = K(0) + K(2) + K(1) + K(3);
    const TArray<FString> Left = {
        TEXT("Esc 菜单    Tab 散步手册，装备或冥想"),
        FString(TEXT("方向键 / ")) + Walk + TEXT("   移动，滚轮拉近"),
        K(5) + TEXT("   奔跑，") + K(4) + TEXT("   跳跃 / 二段跳"),
        K(6) + TEXT("   下蹲 / 滑铲"),
        K(7) + TEXT("   开关门、互动、传送、入座和泡澡"),
        K(8) + TEXT(" / ") + K(9) + TEXT("   坐下 / 躺下，移动起身"),
        K(10) + TEXT(" / ") + K(11) + TEXT("   换装 / 鞋子     ") + K(29) + TEXT("   切换角色"),
        K(14) + TEXT("   表情、跳跃与舞蹈"),
        K(16) + TEXT("   俯卧撑，移动取消动作"),
        K(19) + TEXT("   户外骑猪或下地，池边投币"),
        K(20) + TEXT(" / ") + K(21) + TEXT("   花雨 / 海鸥"),
        K(17) + TEXT(" / ") + K(18) + TEXT("   载具回到道路 / 望远镜"),
        K(7) + TEXT(" 上下车    ") + Walk + TEXT(" 驾驶    ") + K(4) + TEXT(" 刹车")
    };
    const TArray<FString> Right = {
        TEXT("骑猪跟随镜头，按住右键环视"),
        K(5) + TEXT(" 冲刺，") + K(4) + TEXT(" 三段跳，") + K(6) + TEXT(" 刹车"),
        TEXT("右键取帽 / 经济学书，左键抛出"),
        TEXT("抛向路灯或灯塔可切换昼夜"),
        K(12) + TEXT("   摄影，") + K(13) + TEXT("   保存照片"),
        K(15) + TEXT(" 看镜头，滚轮变焦，") + K(8) + TEXT(" 双人合照"),
        K(4) + TEXT(" / ") + K(6) + TEXT("   升降，") + K(17) + TEXT("   恢复机位"),
        K(23) + TEXT(" / ") + K(24) + TEXT("   对准人物 / 九宫格"),
        TEXT("绘本树下可阅读，拍照可保存到相册"),
        K(25) + TEXT(" / ") + K(28) + TEXT("   地图 / 设置"),
        K(26) + TEXT("   隐藏提示     F3   切换画质"),
        K(27) + TEXT("   操作说明，") + K(22) + TEXT("   查看海报"),
        K(8) + TEXT(" 自动驾驶    ") + K(21) + TEXT(" 换视角，自动时可坐副驾")
    };
    for (int32 I = 0; I < Left.Num(); ++I)
    {
        Text(Left[I], {269,116.f+I*38,367,37}, 18, Ink, -1);
        Text(Right[I], {656,116.f+I*38,367,37}, 18, Ink, -1);
    }
    Fill({260,624,760,1}, Gold);
    Text(FString(TEXT("夹娃娃机    ")) + K(7) + TEXT(" 进入    ") + Walk + TEXT(" 移动    鼠标探身    ") +
        K(4) + TEXT(" 下爪    Esc 退出"), {260,634,760,30}, 17, Ink);
}

void FAnzuMenu::FState::Slip(FRect Source, FVector2f Center, float Size, float Alpha, float Angle)
{
    if (Alpha <= 0.f || Size <= 0.f) { return; }
    const float W = Source.W * Size, H = Source.H * Size;
    Canvas->DrawTexture(M.Media->Image(TEXT("Guide/Slips")), OX+(Center.X-W*.5f)*Scale, OY+(Center.Y-H*.5f)*Scale,
        W*Scale, H*Scale, Source.X/640.f, Source.Y/1024.f, Source.W/640.f, Source.H/1024.f,
        FLinearColor(1,1,1,Alpha), BLEND_Translucent, 1.f, false, Angle, FVector2D(.5,.5));
}

void FAnzuMenu::FState::Map()
{
    const bool bChoosing = M.Destination == INDEX_NONE;
    Paper(TEXT("extra_bgm_bg_base"));
    Canvas->DrawRect(FLinearColor(1.f,.95f,.88f,.44f), 0,0,Width,Height);
    Art(TEXT("Guide/Yamate"), {0,0,1280,720});
    const auto Here = bChoosing ? AnzuGuide::Position(M.Position,M.bCoast) : StartPin;
    const float Pulse = FMath::Sin(MapTime*4.f);
    const float Alpha = bChoosing ? 1.f : 1.f-FMath::SmoothStep(0.f,.19f,M.PassageTime);
    Slip({199,813,80,80}, Here, .73f+.04f*Pulse, Alpha, Pulse*3.f);
    int32 Id = 0;
    for (const auto& Stop : AnzuGuide::Stops)
    {
        const FVector2f P = Stop.Pin;
        const FVector2f L = Stop.Label;
        const int32 Mode = bChoosing
            ? Hit({L.X-3,L.Y-4,Stop.Width+6,41}, TEXT("TakeTrip"), Id, {P.X-26,P.Y-28,52,53})
            : int32(Id == M.Destination);
        const float Row = Id*52.f;
        if (Mode)
        {
            Slip({351,Row+1,50,50}, P, 1.08f);
        }
        const float Lift = Mode == 1 ? -2.5f : Mode == 2 ? 1.f : 0.f;
        Slip({Mode ? 174.f : 2.f,Row+6,Stop.Width+8,42}, {L.X+Stop.Width*.5f,L.Y+17+Lift});
        ++Id;
    }
    const bool bOver = bChoosing && Hit({1056,601,134,44},TEXT("Back"));
    Slip({450,bOver ? 60.f : 0.f,150,60}, {1123,623});
}

void FAnzuMenu::FState::Passage()
{
    const float T = M.PassageTime;
    const auto& Stop = AnzuGuide::Stops[M.Destination];
    const auto P = Stop.Pin;
    const auto Cream = FLinearColor::FromSRGBColor(FColor(250,240,223));
    const auto Vermilion = FLinearColor::FromSRGBColor(FColor(194,48,42));
    const float Spread = FMath::SmoothStep(.51f,.83f,T);
    const float Fade = 1.f-FMath::SmoothStep(1.09f,AnzuGuide::End,T);
    if (T < .83f)
    {
        Map();
        const auto Delta = P-StartPin;
        const float Length = Delta.Size();
        const float Arc = FMath::Min(96.f, Length*.28f);
        const float Run = FMath::SmoothStep(0.f,.445f,T);
        auto At = [&](float U)
        {
            return StartPin+Delta*U-FVector2f(0,4.f*Arc*U*(1.f-U));
        };
        const int32 Dots = FMath::CeilToInt(Length/13.f);
        for (int32 I=0; I<Dots && I<Run*Dots; ++I)
        {
            const auto A = At(float(I)/Dots);
            const auto B = At(FMath::Min((I+.48f)/Dots,Run));
            Canvas->DrawLine(OX+Scale*A.X,OY+Scale*A.Y,OX+Scale*B.X,OY+Scale*B.Y,Cream,6.f*Scale);
            Canvas->DrawLine(OX+Scale*A.X,OY+Scale*A.Y,OX+Scale*B.X,OY+Scale*B.Y,Vermilion,3.4f*Scale);
        }
        Slip({204,921,70,70}, At(Run), .51f, 1.f-Spread, Run*270.f);
        const float FarX = Width*.5f/Scale + FMath::Abs(P.X-640.f);
        const float FarY = Height*.5f/Scale + FMath::Abs(P.Y-360.f);
        Slip({386,776,240,240}, P, FMath::Sqrt(FarX*FarX+FarY*FarY)*Spread/115.f);
    }
    else
    {
        Canvas->DrawRect(FLinearColor(Cream.R,Cream.G,Cream.B,Fade),0,0,Width,Height);
    }
    const float Drop = FMath::SmoothStep(.34f,.49f,T);
    const float Lift = FMath::SmoothStep(.57f,.84f,T);
    const auto Center = P+(FVector2f(640,307)-P)*Lift;
    const float Size = 1.15f-.62f*Drop+.55f*Lift+.12f*(1.f-Fade);
    const float Print = 1.f-FMath::SmoothStep(1.12f,1.55f,T);
    Slip({1,800,188,188}, Center, Size, Drop*Print, (1.f-Drop)*25.f+Lift*7.f);
    const float SlipWidth = Stop.Width+8.f;
    Slip({2,M.Destination*52.f+6.f,SlipWidth,42}, {640,444.f-17.f*(1.f-Print)}, 1.28f, Lift*Print);
    if (M.LoadingFraction >= 0.f)
    {
        Fill({502,499,276,3},FLinearColor(.28f,.17f,.10f,.17f));
        Fill({502,499,276*M.LoadingFraction,3},Vermilion);
        Slip({204,921,70,70}, {502+276*M.LoadingFraction,500}, .32f, 1.f, 112.f*M.LoadingFraction);
    }
    if (T > 1.06f)
    {
        const float U = FMath::SmoothStep(1.06f,AnzuGuide::End,T);
        for (int32 I=0; I<10; ++I)
        {
            const float Angle = I*2.4f+.72f*U;
            const float R = 81.f+(206.f+I*24.f)*U;
            const auto Q = Center+FVector2f(FMath::Cos(Angle),FMath::Sin(Angle))*R;
            Slip({204,921,70,70}, Q, .17f+.034f*(I%4), .61f*FMath::Sin(PI*U), I*49.f+U*164.f);
        }
    }
}

#include "AnzuMeditation.inl"

void FAnzuMenu::FState::Backpack()
{
    using namespace AnzuMenuUI;
    const int32 Item=M.Equipment[M.bAnri?1:0];
    Canvas->DrawRect(FLinearColor(.038f,.023f,.014f,.34f),0,0,Width,Height);
    Art(TEXT("Gear/paper"),{250,142,780,435});
    Text(TEXT("随身装备"),{335,170,172,47},32,Ink,-1);
    Text(TEXT("WALKING  KIT"),{337,215,173,17},12,Gold,-1);
    Text(M.bAnri?TEXT("杏璃   /   左手"):TEXT("杏铃   /   左手"),{639,180,178,35},17,Ink,1);
    Text(AnzuGear::Entries[Item].Name,{825,180,103,35},20,Sage);
    const int32 Exit=Hit({954,171,42,42},TEXT("Back"));
    Text(TEXT("×"),{954,171,42,42},30,Exit?Sage:Gold);
    int32 Preview=Item;
    for (int32 Id=1;Id<AnzuGear::Count;++Id)
    {
        const auto& Entry=AnzuGear::Entries[Id];
        const float X=284.f+180.f*(Id-1);
        const FRect Card{X,255,170,193.5f};
        const bool OverCard=Hit(Card,TEXT("Equip"),Id)!=0;
        const bool Selected=Id==Item;
        if (OverCard) { Preview=Id; }
        Art(Selected?TEXT("Gear/chosen"):OverCard?TEXT("Gear/focus"):TEXT("Gear/slot"),Card);
        Image(M.Media->Image(Entry.Art),{X+31,268,108,108});
        Text(Entry.Name,{X+12,378,146,32},21,Selected?Sage:Ink);
        Text(Selected?(OverCard?TEXT("左键卸下"):TEXT("已装备")):TEXT("左键装备"),{X+8,411,154,23},14,Selected?Sage:Gold);
    }

    Text(Preview?AnzuGear::Entries[Preview].Detail:TEXT("悬停查看效果，左键装备"),{291,475,505,35},18,Ink,-1);
    Text(TEXT("左键装备或卸下    ·    Esc 返回    ·    Tab 关闭"),{291,514,515,24},15,Gold,-1);
    if (Item)
    {
        const FRect Stow{837,482,150,46};
        const int32 Mode=Hit(Stow,TEXT("Equip"),Item);
        Fill(Stow,Mode?Ink:Sage);
        Text(TEXT("卸下装备"),Stow,17,FLinearColor::White);
    }
}

void FAnzuMenu::FState::DrawPage()
{
    using namespace AnzuMenuUI;
    Targets.Reset();
    if (M.Destination != INDEX_NONE) { Passage(); return; }
    if (M.LoadingFraction>=0.f) { LoadingPage(); return; }
    const float Standard = Scale;
    const float X = OX, Y = OY;
    if (Page == TEXT("Title")) { Title(); }
    else if (Page == TEXT("Extra")) { Extra(); }
    else if (Page == TEXT("Menu")) { Side(); }
    else if (Page==TEXT("FieldKit") || Page==TEXT("Meditation")) { FieldKit(); }
    else if (Page == TEXT("Backpack")) { Backpack(); }
    else if (Page == TEXT("Expression") || Page == TEXT("Pose") || Page == TEXT("Duo")) { Selector(); }
    else if (Page == TEXT("Save") || Page == TEXT("Load")) { Cards(); }
    else if (IsSettings(Page)) { Config(); }
    else if (Page == TEXT("Album") || Page == TEXT("Photo")) { Album(); }
    else if (Page == TEXT("Map")) { Map(); }
    else if (Page == TEXT("Help"))
    {
        Full(TEXT(""));
        Clover(244,38,55);
        Text(TEXT("操作说明"), {301,34,475,64}, 25, Ink, -1);
        Text(TEXT("YAMATE   /   GUIDE"), {688,39,332,58}, 16, Ink, 1);
        Fill({260,104,760,1}, Gold);
        Help();
    }
    Scale = Standard;
    OX = X;
    OY = Y;
    if (!Question.IsEmpty())
    {
        Targets.Reset();
        Canvas->DrawRect(FLinearColor(.018f,.005f,.002f,.39f),0,0,Width,Height);
        Layer(TEXT("dialog_window"));
        Text(Question, {437,300,407,36}, 18);
        Button(TEXT("dialog_yes"), TEXT("Yes"));
        Button(TEXT("dialog_no"), TEXT("Back"));
    }
}

void FAnzuMenu::Draw(AHUD* HUD, float W, float H)
{
    if ((!Active() && LoadingFraction<0.f && Destination == INDEX_NONE) || State->Capture.IsValid() || W <= 0 || H <= 0) { return; }
    FState& S = *State;
    S.Canvas = HUD;
    S.Width = W;
    S.Height = H;
    S.Scale = FMath::Min(W / 1280.f, H / 720.f);
    S.OX = (W - S.Scale * 1280) * .5f;
    S.OY = (H - S.Scale * 720) * .5f;
    S.DrawPage();
    if (Pad.bUsing && S.Targets.IsValidIndex(S.Focus))
    {
        const auto& Area=S.Targets[S.Focus].Area;
        const float D=FMath::Max(1.f,2.f*S.Scale);
        const auto C=AnzuMenuUI::Sage;
        HUD->DrawRect(C,Area.X,Area.Y-D,Area.W,D);
        HUD->DrawRect(C,Area.X,Area.Y+Area.H,Area.W,D);
        HUD->DrawRect(C,Area.X-D,Area.Y-D,D,Area.H+2*D);
        HUD->DrawRect(C,Area.X+Area.W,Area.Y-D,D,Area.H+2*D);
    }
    S.Canvas = nullptr;
}

#if !UE_BUILD_SHIPPING
bool FAnzuMenu::ReviewDisplay(int32 Phase)
{
    auto& S=*State;
    auto* V=GEngine->GameViewport->Viewport;
    const FIntPoint Small(1280,720);
    switch (Phase)
    {
        case 0:
            S.Change(TEXT("Config"));
            S.Execute(TEXT("Display"));
            S.Execute(TEXT("Mode"),int32(EWindowMode::WindowedFullscreen));
            if (S.SelectedSize!=S.Desktop || S.Resolutions.Num()!=1) return false;
            S.Execute(TEXT("Mode"),int32(EWindowMode::Fullscreen));
            if (!S.Resolutions.Contains(S.Desktop)) return false;
            S.Execute(TEXT("Mode"),int32(EWindowMode::Windowed));
            return S.Resolutions.Contains(Small);
        case 1:
        {
            S.Execute(TEXT("Config"));
            S.Rail={30,100,280,20};
            S.Slider=3;
            S.MX=170;
            S.Volume();
            S.Slider=-1;
            S.Execute(TEXT("Display"));
            S.Execute(TEXT("Scaler"),0);
            FAnzuMenu Copy;
            Copy.Init(false);
            UE_LOG(LogTemp,Display,TEXT("Anzu reloaded mouse=%.3f upscale=%d"),Copy.Sensitivity,Copy.Upscale);
            return FMath::IsNearlyEqual(Copy.Sensitivity,1.6f,.0001f) && Copy.Upscale==0;
        }
        case 2:
            S.Execute(TEXT("ResetMouse"));
            S.Execute(TEXT("Scaler"),1);
            if (!S.Resolutions.Contains(Small)) return false;
            S.Execute(TEXT("Size"),S.Resolutions.IndexOfByKey(Small));
            S.Execute(TEXT("ApplyVideo"));
            return S.PreviewEnd>0. && Sensitivity==1.f && (Upscale==1 || !bDLSS);
        case 3:
            UE_LOG(LogTemp,Display,TEXT("Anzu display preview %s target %s"),*V->GetSizeXY().ToString(),*Small.ToString());
            return V->GetSizeXY()==Small && V->GetWindowMode()==EWindowMode::Windowed;
        case 4:
            S.Back();
            return S.PreviewEnd==0. && S.Question.IsEmpty();
        case 5:
            return V->GetSizeXY()==S.SavedSize && V->GetWindowMode()==S.SavedMode;
        default:
            S.Execute(TEXT("Scaler"),Phase-6);
            return Upscale==(bDLSS?Phase-6:0);
    }
}

bool FAnzuMenu::ReviewSlot(bool bRead)
{
    using namespace AnzuMenuUI;
    if (!FParse::Param(FCommandLine::Get(),TEXT("AnzuReview"))) return false;
    if (!bRead)
    {
        State->Store(80);
        return FPaths::FileExists(SlotPath(80)) && FPaths::FileExists(SlotPath(-1));
    }
    const auto Record=Read(SlotPath(80));
    if (!Record || !Record->HasField(TEXT("thumb"))) return false;
    Apply(Record);
    return true;
}
#endif
