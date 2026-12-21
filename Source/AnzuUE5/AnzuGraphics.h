#pragma once

#include "CoreMinimal.h"

// Persistent IDs 0..2 are in existing settings.json files and command lines.
namespace AnzuGraphics
{
    enum EProfile : int32 { High, Ultra, Cinema, Balanced, Low, Integrated, Count };
    inline constexpr int32 Order[]={Integrated,Low,Balanced,High,Ultra,Cinema};
    inline constexpr const TCHAR* Names[]={TEXT("高"),TEXT("超高"),TEXT("电影"),TEXT("均衡"),TEXT("低"),TEXT("核显")};
    inline constexpr const TCHAR* Descriptions[]={
        TEXT("高画质光照、反射与完整街景"),
        TEXT("更细的软阴影及体积效果"),
        TEXT("电影级光照、反射和阴影，支持 DLSS 质量"),
        TEXT("屏幕空间反射、中距植被和简化天气"),
        TEXT("近景阴影、精简植被与轻量天空"),
        TEXT("轻量模型，关闭动态阴影和实时反射，建议窗口 1280 × 720")
    };
    enum EOption : int32 { GI, Reflection, Shadow, Texture, Scenery, Effects, Options };
    inline constexpr const TCHAR* Keys[]={TEXT("indirect"),TEXT("reflection"),TEXT("shadow"),TEXT("texture"),TEXT("scenery"),TEXT("effects")};
    inline constexpr int32 Maxima[]={4,4,4,3,3,3};
    // 0 TSR, 1..4 DLSS modes, 5 TAA, 6 FXAA.
    struct FProfile
    {
        int32 Base, AA, Scale, Scaler, FPS;
        int32 Values[Options];
    };
    inline constexpr FProfile Profiles[]={
        {2,3, 83,0, 0, {2,2,2,3,3,2}},
        {3,3, 94,0, 0, {3,3,3,3,3,3}},
        {3,4,100,1, 0, {4,4,4,3,3,3}},
        {1,2, 75,5,60, {0,1,2,2,2,1}},
        {0,1, 62,5,45, {0,0,1,1,1,0}},
        {0,0, 50,6,30, {0,0,0,0,0,0}}
    };
    inline constexpr int32 Caps[]={-1,30,45,60,90,120,0};
    inline constexpr int32 Scales[]={0,40,50,60,67,75,85,100};
    static_assert(UE_ARRAY_COUNT(Profiles)==Count && UE_ARRAY_COUNT(Order)==Count);
    static_assert(UE_ARRAY_COUNT(Maxima)==Options && UE_ARRAY_COUNT(Keys)==Options);

    inline int32 Safe(int32 Id) { return Id>=0 && Id<Count?Id:High; }
    inline int32 Next(int32 Id)
    {
        for (int32 I=0;I<Count;++I) if (Order[I]==Id) return Order[(I+1)%Count];
        return High;
    }
    inline bool IsDLSS(int32 Mode) { return Mode>=1 && Mode<=4; }
    inline int32 TreeMesh(int32 Index,int32 Level)
    {
        // Never mix leaf, branch or trunk meshes. Each family has four authored LODs.
        if (Level>=3) return Index;
        if (Index>=137 && Index<=148)
        {
            const int32 First=Index-(Index-137)%4;
            return FMath::Max(Index,First+(3-Level));
        }
        if (Index>=242 && Index<=289)
        {
            const int32 First=Index-(Index-242)%4;
            return FMath::Max(Index,First+(3-Level));
        }
        return Index;
    }
    struct FTuning
    {
        int32 Values[Options]={-1,-1,-1,-1,-1,-1};
        int32 Scale=0,Limit=-1;
        float ActualScale=100.f;
        int32 Get(int32 Profile,EOption Field) const
        {
            const int32 V=Values[Field];
            return V<0?Profiles[Safe(Profile)].Values[Field]:FMath::Min(V,Maxima[Field]);
        }
        bool Custom() const
        {
            for (int32 V:Values) if (V>=0) return true;
            return Scale>0 || Limit>=0;
        }
    };
}
