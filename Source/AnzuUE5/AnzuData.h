#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace AnzuData
{
    using FObject = TSharedPtr<FJsonObject>;
    inline FString Root() { return FPaths::ProjectContentDir() / TEXT("AnzuData"); }
    inline FObject Read(const FString& File)
    {
        FString Source;
        FObject Result;
        if (!FFileHelper::LoadFileToString(Source, *(Root()/File)) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Result))
        {
            UE_LOG(LogTemp, Fatal, TEXT("Missing or invalid scene file %s"), *File);
        }
        return Result;
    }
    inline FVector XYZ(const FObject& V)
    {
        return FVector(V->GetNumberField(TEXT("z")), V->GetNumberField(TEXT("x")), V->GetNumberField(TEXT("y")));
    }
    inline FVector Point(const FObject& V) { return XYZ(V) * 100.; }
    inline FTransform Transform(const FObject& N)
    {
        auto R=N->GetObjectField(TEXT("rotation"));
        FVector Axis=XYZ(R);
        FQuat Q(Axis.X,Axis.Y,Axis.Z,R->GetNumberField(TEXT("w")));
        return FTransform(Q.GetNormalized(),Point(N->GetObjectField(TEXT("position"))),XYZ(N->GetObjectField(TEXT("scale"))));
    }
    inline FString MeshName(int32 Id) { return FString::Printf(TEXT("SM_%04d"),Id); }
    inline FString MatName(int32 Id) { return FString::Printf(TEXT("MI_%04d"),Id); }
    inline FString MaterialPath(int32 Id)
    {
        const FString Name=MatName(Id);
        return TEXT("/Game/Anzu/Materials/")+Name+TEXT(".")+Name;
    }

    struct FSourceVertex
    {
        float X,Y,Z,Nx,Ny,Nz,U,V;
        uint8 R,G,B,A;
        FVector Position() const { return FVector(Z,X,Y)*100.; }
        FVector Normal() const { return FVector(Nz,Nx,Ny).GetSafeNormal(); }
        FVector2D UV() const { return FVector2D(U,1.f-V); }
        FLinearColor MeshDescriptionColor() const { return FLinearColor::FromSRGBColor(FColor(R,G,B,A)); }
    };
    struct FInfluence
    {
        uint16 Joint[4];
        float Weight[4];
    };
    static_assert(sizeof(FSourceVertex)==36 && sizeof(FInfluence)==24);
    struct FShape
    {
        TArray<uint8> Data;
        int32 Count=0,IndexCount=0,MorphCount=0;
        FSourceVertex* Vertices=nullptr;
        const int32* Indices=nullptr;
        const FInfluence* Skin=nullptr;
        const FVector3f* Morphs=nullptr;

        void Load(const FObject& Mesh)
        {
            if (!FFileHelper::LoadFileToArray(Data,*(Root()/Mesh->GetStringField(TEXT("file")))))
            {
                UE_LOG(LogTemp,Fatal,TEXT("Cannot load %s"),*Mesh->GetStringField(TEXT("label")));
            }
            auto* Header=reinterpret_cast<int32*>(Data.GetData());
            Count=Header[0];
            IndexCount=Header[1];
            MorphCount=Header[3];
            auto* VertexData=reinterpret_cast<FSourceVertex*>(Header+4);
            auto* Triangles=reinterpret_cast<int32*>(VertexData+Count);
            for (int32 I=0;I<IndexCount;I+=3) { Swap(Triangles[I+1],Triangles[I+2]); }
            Vertices=VertexData;
            Indices=Triangles;
            if (Header[2])
            {
                Skin=reinterpret_cast<const FInfluence*>(Indices+IndexCount);
                Morphs=reinterpret_cast<const FVector3f*>(Skin+Count);
            }
        }
    };
}
