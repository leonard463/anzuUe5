#include "AnzuGuide.h"

FVector2f AnzuGuide::Position(const FVector& World, bool bCape)
{
    FVector2f Sum = FVector2f::ZeroVector;
    float Weight = 0.f;
    auto Anchor = [&](const FVector& Foot, const FVector2f& Mark)
    {
        const float East = float(World.Y - Foot.Y) * .01f;
        const float South = float(World.X - Foot.X) * .01f;
        const float D2 = East * East + South * South;
        const float W = 1.f / FMath::Square(1.f + D2);
        const auto Delta = FVector2f(East, South);
        const auto Offset = bCape ? FVector2f(East * 17.f + South * 1.6f, -East * 8.f + South * .08f)
                                  : FVector2f(Delta.X * 7.f, Delta.Y * 3.2f - Delta.X * .82f);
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
    else
    {
        Anchor({-1786,-24600,0},{462,503});
        Anchor({-1786,-19800,0},{508,455});
        Anchor({-1786,-15000,0},{550,408});
        Anchor({-1786,-10300,0},{610,360});
        Anchor({-8600,-9000,0},{624,281});
        Anchor({-19500,-9000,0},{587,229});
        Anchor({-31000,-9000,0},{557,202});
        Anchor({-4500,-29000,0},{380,448});
    }
    return Sum / Weight;
}
