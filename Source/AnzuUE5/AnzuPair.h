#pragma once
#include "CoreMinimal.h"

namespace AnzuPair
{
    enum EShot : int32 { Solo, Hug, Ride, Heart, Wave, Jacks, Sanwei, Waiting };
    struct FShot
    {
        const TCHAR* Command;
        const TCHAR* Label;
        float HalfSpacing;
        float Focus;
        float Distance;
    };

    inline constexpr FShot Shots[]={
        {TEXT("pairSolo"),TEXT("让杏璃先回去"),0,85,270},
        {TEXT("pairHug"),TEXT("抱抱摸头"),18.5f,59,204},
        {TEXT("pairRide"),TEXT("骑肩指远方"),0,85,278},
        {TEXT("pairHeart"),TEXT("并肩坐比心"),20.5f,45,160},
        {TEXT("pairWave"),TEXT("俯身招手"),-25.f,81,256},
        {TEXT("pairJacks"),TEXT("同步开合跳"),72.f,91,304},
        {TEXT("pairSanwei"),TEXT("双人捂鼻散味舞"),39.f,77.f,244.f}
    };
    static_assert(UE_ARRAY_COUNT(Shots)==Waiting);
}
