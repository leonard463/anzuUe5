#pragma once

#include "CoreMinimal.h"

namespace AnzuGuide
{
    struct FStop
    {
        const TCHAR* Name;
        bool bCape;
        FVector Feet;
        float Yaw;
        FVector2f Pin;
        FVector2f Label;
        float Width;
    };

    inline const FStop Stops[] = {
#include "AnzuStops.inl"
    };

    inline constexpr float Covered = .86f;
    inline constexpr float End = 1.73f;
    FVector2f Position(const FVector& World, bool bCape);
}
