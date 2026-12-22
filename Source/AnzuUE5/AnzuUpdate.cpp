#include "AnzuUpdate.h"
#include "Misc/Paths.h"

FAnzuUpdate::~FAnzuUpdate()
{
    Close();
}

void FAnzuUpdate::Close()
{
    if (Busy()) { FPlatformProcess::CloseProc(Worker); }
    if (Pipe) { FPlatformProcess::ClosePipe(Pipe, nullptr); Pipe = nullptr; }
    Buffer.Reset();
    Progress = -1.f;
}

void FAnzuUpdate::Start()
{
    if (Busy()) { return; }
#if PLATFORM_WINDOWS && !WITH_EDITOR
    const FString Root = FPaths::ConvertRelativePathToFull(FPlatformProcess::BaseDir(), TEXT("../../.."));
    const FString Exe = Root / TEXT("AnzuUpdate.exe");
    const FString Arguments = FString::Printf(TEXT("--game %u"), FPlatformProcess::GetCurrentProcessId());
    void* Write = nullptr;
    if (FPlatformProcess::CreatePipe(Pipe, Write))
    {
        Worker = FPlatformProcess::CreateProc(*Exe, *Arguments, true, true, true, nullptr, 0, *Root, Write);
        FPlatformProcess::ClosePipe(nullptr, Write);
        if (Busy())
        {
            Status = TEXT("正在检查 GitHub 更新…");
            return;
        }
    }
    Close();
    Status = TEXT("无法启动更新，请检查 AnzuUpdate.exe");
#else
    Status = TEXT("请在 Windows 正式版中更新");
#endif
}

void FAnzuUpdate::Cancel()
{
    if (Busy() && !bReady)
    {
        FPlatformProcess::TerminateProc(Worker);
        Close();
        Status = TEXT("已取消更新");
    }
}

void FAnzuUpdate::ReadStatus()
{
    Buffer += FPlatformProcess::ReadPipe(Pipe);
    int32 End;
    while (Buffer.FindChar('\n', End))
    {
        const FString Line = Buffer.Left(End).TrimStartAndEnd();
        Buffer.RightChopInline(End + 1);
        if (Line == TEXT("ready"))
        {
            bReady = true;
            Status = TEXT("校验通过，正在安装并重启…");
        }
        else if (Line.StartsWith(TEXT("download ")) || Line.StartsWith(TEXT("verify ")))
        {
            const int32 Pct = FMath::Clamp(FCString::Atoi(*Line.Mid(Line.Find(TEXT(" ")) + 1)), 0, 100);
            Progress = Pct / 100.f;
            Status = FString::Printf(TEXT("%s  %d%%"), Line.StartsWith(TEXT("verify")) ? TEXT("正在校验并合成文件") : TEXT("正在下载增量包"), Pct);
        }
    }
}

bool FAnzuUpdate::Poll()
{
    if (!Busy() || bReady || FPlatformTime::Seconds() < NextPoll) { return false; }
    NextPoll = FPlatformTime::Seconds() + .15;
    ReadStatus();
    if (bReady) { return true; }
    int32 Code = -1;
    if (!FPlatformProcess::GetProcReturnCode(Worker, &Code)) { return false; }
    Close();
    switch (Code)
    {
    case 0: Status = TEXT("已是最新版本"); break;
    case 2: Status = TEXT("连接 GitHub 失败，请稍后重试"); break;
    case 3: Status = TEXT("暂无适用的增量包，请下载完整包"); break;
    case 4: Status = TEXT("文件校验失败，更新已停止"); break;
    case 5: Status = TEXT("请检查磁盘空间与目录写入权限"); break;
    case 6: Status = TEXT("更新器正在运行"); break;
    case 7: Status = TEXT("请关闭游戏后运行 AnzuUpdate.exe 恢复"); break;
    default: Status = TEXT("更新失败，请稍后重试"); break;
    }
    return false;
}
