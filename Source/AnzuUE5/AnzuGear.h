#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;
class USpotLightComponent;

namespace AnzuGear
{
    enum EItem : int32 { Empty,Torch,Clover,Bell,Wand,Count };
    struct FEntry
    {
        const TCHAR* Name;
        const TCHAR* Art;
        const TCHAR* Detail;
    };
    inline constexpr FEntry Entries[Count]={
        {TEXT("空手"),TEXT(""),TEXT("")},
        {TEXT("手电筒"),TEXT("Gear/torch"),TEXT("常亮的聚光灯，照亮面朝的方向")},
        {TEXT("四叶草"),TEXT("Gear/clover"),TEXT("行走时留下一串青绿色的幸运星")},
        {TEXT("手铃"),TEXT("Gear/bell"),TEXT("随着步伐轻轻摇响的黄铜铃")},
        {TEXT("泡泡棒"),TEXT("Gear/wand"),TEXT("迎风行走，留下一串彩色泡泡")}
    };
    struct FMote
    {
        FVector Location;
        FVector Velocity;
        float Age,Radius;
        bool bBubble;
    };
    struct FKit
    {
        UProceduralMeshComponent* Items[Count]{};
        UProceduralMeshComponent* Book=nullptr;
        UProceduralMeshComponent* Trail=nullptr;
        USpotLightComponent* Beam=nullptr;
        TArray<FMote> Motes;
        int32 Active=Empty;
        float Distance=0.f,Chime=0.f;
    };
}
