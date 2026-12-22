#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"

class FAnzuUpdate final
{
public:
    ~FAnzuUpdate();
    void Start();
    void Cancel();
    bool Poll();
    bool Busy() const { return Worker.IsValid(); }
    FString Status;
    float Progress = -1.f;

private:
    void Close();
    void ReadStatus();
    FProcHandle Worker;
    void* Pipe = nullptr;
    FString Buffer;
    double NextPoll = 0.;
    bool bReady = false;
};
