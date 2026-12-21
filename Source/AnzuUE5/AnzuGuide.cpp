#include "AnzuGuide.h"

FVector2f AnzuGuide::Position(const FVector& World, bool bCape)
{
    if (!bCape)
    {
#include "AnzuGuideGrid.inl"
        const auto Sample=[](const auto& Axis,float Value)
        {
            constexpr int32 Size=UE_ARRAY_COUNT(Axis);
            for (int32 I=1;I<Size;++I)
            {
                if (Value>Axis[I][0]) { continue; }
                const float F=FMath::Max(0.f,(Value-Axis[I-1][0])/(Axis[I][0]-Axis[I-1][0]));
                return FMath::Lerp(Axis[I-1][1],Axis[I][1],F);
            }
            return Axis[Size-1][1];
        };
        const float X=float(World.X)*.01f,Y=float(World.Y)*.01f;
        return {Sample(EastScale,Y)+Sample(WestScale,X), Sample(SouthScale,X)+Sample(TiltScale,Y)};
    }
    FVector2f Sum = FVector2f::ZeroVector;
    float Weight = 0.f;
    auto Anchor = [&](const FVector& Foot, const FVector2f& Mark)
    {
        const float East = float(World.Y - Foot.Y) * .01f;
        const float South = float(World.X - Foot.X) * .01f;
        const float D2 = East * East + South * South;
        const float W = 1.f / FMath::Square(1.f + D2);
        const FVector2f Offset(East * 17.f + South * 1.6f, -East * 8.f + South * .08f);
        Sum += (Mark + Offset.GetClampedToMaxSize(34.f)) * W;
        Weight += W;
    };
    for (const auto& Stop : Stops)
    {
        if (Stop.bCape == bCape)
        {
            Anchor(Stop.Feet, Stop.Pin);
        }
    }
    if (bCape)
    {
        Anchor({5600,0,0},{930,503});
        Anchor({8400,0,0},{973,509});
        Anchor({11200,0,0},{1026,502});
        Anchor({13900,0,0},{1070,491});
    }
    return Sum / Weight;
}
