#include "AnzuBakeCommandlet.h"
#include "AnzuData.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSourceData.h"
#include "Engine/EngineTypes.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/PackageName.h"
#include "AssetCompilingManager.h"
#endif

UAnzuBakeCommandlet::UAnzuBakeCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UAnzuBakeCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    using namespace AnzuData;
    auto Scene=Read(TEXT("scene.json"));
    const bool bFacades=FParse::Param(FCommandLine::Get(),TEXT("AnzuFacades"));
    auto Library=bFacades ? Read(TEXT("../../Intermediate/StreetFacades/kit.json")) : Scene;
    const auto& Meshes=Library->GetArrayField(TEXT("meshes"));
    const auto& Materials=Scene->GetArrayField(TEXT("materials"));
    TSet<int32> Transparent;
    TSet<int32> Collision;
    TArray<TArray<int32>> DefaultSlots;
    DefaultSlots.SetNum(Meshes.Num());
    for (auto& Item:Library->GetArrayField(TEXT("nodes")))
    {
        auto N=Item->AsObject();
        const int32 MeshId=N->GetIntegerField(TEXT("mesh"));
        if (MeshId!=INDEX_NONE)
        {
            const bool bFirst=DefaultSlots[MeshId].IsEmpty();
            for (auto& Slot:N->GetArrayField(TEXT("slots")))
            {
                const int32 MatId=int32(Slot->AsNumber());
                if (bFirst) { DefaultSlots[MeshId].Add(MatId); }
                auto M=Materials[MatId]->AsObject();
                if (M->GetBoolField(TEXT("translucent")) || M->GetStringField(TEXT("shader")).StartsWith(TEXT("Yamate/")))
                {
                    Transparent.Add(MeshId);
                }
            }
        }
        for (auto& C:N->GetArrayField(TEXT("colliders")))
        {
            Collision.Add(C->AsObject()->GetIntegerField(TEXT("mesh")));
        }
    }
    int32 Baked=0;
    const bool bStreetOnly=FParse::Param(FCommandLine::Get(),TEXT("AnzuStreetOnly"));
    const bool bHouseOnly=FParse::Param(FCommandLine::Get(),TEXT("AnzuHouseOnly"));
    for (int32 Id=0;Id<Meshes.Num();++Id)
    {
        auto M=Meshes[Id]->AsObject();
        if (M->GetBoolField(TEXT("skin"))) { continue; }
        const bool bVilla=M->GetStringField(TEXT("label")).StartsWith(TEXT("SM_House")) && !Transparent.Contains(Id);
        const FString Label=M->GetStringField(TEXT("label"));
        const bool bStreet=(Label.StartsWith(TEXT("District ")) || Label.StartsWith(TEXT("SM_Ishikawa")) ||
            Label.StartsWith(TEXT("SM_Utility")) || Label.StartsWith(TEXT("SM_Parking"))) && !Transparent.Contains(Id);
        if ((bHouseOnly && !bVilla) || (bStreetOnly && !bStreet)) { continue; }
        const FString Name=bFacades ? Label : MeshName(Id);
        const FString Path=(bFacades ? TEXT("/Game/Anzu/Architecture/") : TEXT("/Game/Anzu/Geometry/"))+Name;
        UPackage* Pkg=CreatePackage(*Path);
        Pkg->FullyLoad();
        auto* Asset=FindObject<UStaticMesh>(Pkg,*Name);
        if (!Asset)
        {
            Asset=NewObject<UStaticMesh>(Pkg,*Name,RF_Public|RF_Standalone);
            FAssetRegistryModule::AssetCreated(Asset);
        }
        Asset->SetNumSourceModels(1);
        Asset->GetStaticMaterials().Reset();
        const bool bCollision=Collision.Contains(Id);
        FShape S;
        S.Load(M);
        FMeshDescription Desc;
        FStaticMeshAttributes Attrs(Desc);
        Attrs.Register();
        FMeshDescriptionBuilder Builder;
        Builder.SetMeshDescription(&Desc);
        Builder.SetNumUVLayers(1);
        Desc.ReserveNewVertices(S.Count);
        Desc.ReserveNewVertexInstances(S.IndexCount);
        Desc.ReserveNewTriangles(S.IndexCount/3);
        Desc.ReserveNewPolygons(S.IndexCount/3);
        TArray<FVertexID> IDs;
        IDs.Reserve(S.Count);
        for (int32 I=0;I<S.Count;++I)
        {
            IDs.Add(Builder.AppendVertex(S.Vertices[I].Position()));
        }
        int32 First=0;
        int32 SlotIndex=0;
        for (auto& Count:M->GetArrayField(TEXT("sections")))
        {
            FName Slot(*FString::Printf(TEXT("Part%d"),SlotIndex));
            UMaterialInterface* Interface=UMaterial::GetDefaultMaterial(MD_Surface);
            bool bVertexTint=false;
            if (DefaultSlots[Id].IsValidIndex(SlotIndex))
            {
                const int32 MatId=DefaultSlots[Id][SlotIndex];
                const FString Shader=Materials[MatId]->AsObject()->GetStringField(TEXT("shader"));
                bVertexTint=Shader==TEXT("Anzu/VertexLit") || Shader==TEXT("Anzu/CatchFelt");
                Interface=LoadObject<UMaterialInterface>(nullptr,*MaterialPath(MatId));
                if (!Interface)
                {
                    UE_LOG(LogTemp,Error,TEXT("Missing material %s. Run Materials.py before baking geometry."),*MaterialPath(MatId));
                    return 3;
                }
            }
            FStaticMaterial& Surface=Asset->GetStaticMaterials().AddDefaulted_GetRef();
            Surface.MaterialInterface=Interface;
            Surface.MaterialSlotName=Slot;
            Surface.ImportedMaterialSlotName=Slot;
            ++SlotIndex;
            const FPolygonGroupID Group=Builder.AppendPolygonGroup(Slot);
            const int32 End=First+int32(Count->AsNumber());
            for (int32 I=First;I<End;I+=3)
            {
                const int32* Tri=S.Indices+I;
                if (Tri[0]==Tri[1] || Tri[0]==Tri[2] || Tri[1]==Tri[2]) { continue; }
                FVector AlongU,AlongV;
                if (bFacades)
                {
                    // Use the individual UV island even for overlapping metal folds and fasteners.
                    const auto& A=S.Vertices[Tri[0]];
                    const auto& B=S.Vertices[Tri[1]];
                    const auto& C=S.Vertices[Tri[2]];
                    const FVector AB=B.Position()-A.Position(),AC=C.Position()-A.Position();
                    const FVector2D U=B.UV()-A.UV(),V=C.UV()-A.UV();
                    const double Winding=FMath::Sign(U.X*V.Y-U.Y*V.X);
                    AlongU=(AB*V.Y-AC*U.Y)*Winding;
                    AlongV=(AC*U.X-AB*V.X)*Winding;
                }
                FVertexInstanceID Corners[3];
                for (int32 K=0;K<3;++K)
                {
                    const auto& V=S.Vertices[Tri[K]];
                    const auto Corner=Builder.AppendInstance(IDs[Tri[K]]);
                    Corners[K]=Corner;
                    Builder.SetInstanceUV(Corner,V.UV(),0);
                    if (bFacades)
                    {
                        const FVector N=V.Normal();
                        FVector T=(AlongU-N*FVector::DotProduct(AlongU,N)).GetSafeNormal();
                        if (T.IsNearlyZero()) { FVector Binormal; N.FindBestAxisVectors(T,Binormal); }
                        const float Sign=FVector::DotProduct(FVector::CrossProduct(N,T),AlongV)<0.?-1.f:1.f;
                        Builder.SetInstanceTangentSpace(Corner,N,T,Sign);
                    }
                    else { Builder.SetInstanceNormal(Corner,V.Normal()); }
                    const FLinearColor C=bVertexTint?V.MeshDescriptionColor():FLinearColor::White;
                    Builder.SetInstanceColor(Corner,FVector4f(C.R,C.G,C.B,C.A));
                }
                Desc.CreateTriangle(Group,TArrayView<const FVertexInstanceID>(Corners,3));
            }
            First=End;
        }
        FMeshBuildSettings& Build=Asset->GetSourceModel(0).BuildSettings;
        Build.bGenerateLightmapUVs=false;
        Build.bRecomputeNormals=false;
        Build.bRecomputeTangents=!bFacades;
        Build.bUseFullPrecisionUVs=true;
        Build.bUseMikkTSpace=true;
        FMeshNaniteSettings Nanite=Asset->GetNaniteSettings();
        Nanite.bEnabled=(S.IndexCount>27000 && !Transparent.Contains(Id) && !bCollision) ||
            (bVilla && S.IndexCount>3000) || bStreet;
        if (bFacades)
        {
            Nanite.bEnabled=!Transparent.Contains(Id);
            Nanite.FallbackTarget=ENaniteFallbackTarget::PercentTriangles;
            // Keep the small bevels and the glazing islands in the ray tracing fallback.
            Nanite.bExplicitTangents=true;
            Nanite.FallbackPercentTriangles=1.f;
            Nanite.FallbackRelativeError=0.f;
            UE_LOG(LogTemp,Display,TEXT("Anzu facade %s: %d triangles and %d material sections"),*Name,S.IndexCount/3,SlotIndex);
        }
        if (bCollision && Nanite.bEnabled)
        {
            Nanite.FallbackTarget=ENaniteFallbackTarget::PercentTriangles;
            Nanite.FallbackPercentTriangles=1.f;
            Nanite.FallbackRelativeError=0.f;
        }
        Asset->SetNaniteSettings(Nanite);
        Asset->SetLightMapCoordinateIndex(0);
        Asset->CreateMeshDescription(0,MoveTemp(Desc));
        Asset->CommitMeshDescription(0);
        Asset->CreateBodySetup();
        auto* Body=Asset->GetBodySetup();
        Body->CollisionTraceFlag=bCollision?CTF_UseComplexAsSimple:CTF_UseSimpleAsComplex;
        Body->bNeverNeedsCookedCollisionData=!bCollision;
        Body->bMeshCollideAll=bCollision;
        Body->bDoubleSidedGeometry=bCollision;
        Body->InvalidatePhysicsData();
        Asset->Build(true,nullptr);
        FAssetCompilingManager::Get().FinishAllCompilation();
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        const FString Output=FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension());
        if (!UPackage::SavePackage(Pkg,Asset,*Output,Args)) { return 2; }
        if (++Baked%20==0) { CollectGarbage(RF_NoFlags); }
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu geometry saved: %d static meshes"),Baked);
    return Baked>0?0:1;
#else
    return 1;
#endif
}
