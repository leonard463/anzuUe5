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
#include "AnzuClimateBake.inl"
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
    if (FParse::Param(FCommandLine::Get(),TEXT("AnzuClimate"))) return AnzuClimateBake::Run();
    using namespace AnzuData;
    auto Scene=Read(TEXT("scene.json"));
    const bool bPlan=FParse::Param(FCommandLine::Get(),TEXT("AnzuPlan"));
    const bool bFacades=bPlan || FParse::Param(FCommandLine::Get(),TEXT("AnzuFacades"));
    auto Library=bPlan ? Read(TEXT("../../Intermediate/YamatePlan/kit.json")) : bFacades ? Read(TEXT("../../Intermediate/StreetFacades/kit.json")) : Scene;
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
    const bool bHomeOnly=bFacades && !bPlan && FParse::Param(FCommandLine::Get(),TEXT("AnzuHomeOnly"));
    const bool bStreetOnly=FParse::Param(FCommandLine::Get(),TEXT("AnzuStreetOnly"));
    const bool bHouseOnly=FParse::Param(FCommandLine::Get(),TEXT("AnzuHouseOnly"));
    for (int32 Id=0;Id<Meshes.Num();++Id)
    {
        auto M=Meshes[Id]->AsObject();
        if (M->GetBoolField(TEXT("skin"))) { continue; }
        const bool bVilla=M->GetStringField(TEXT("label")).StartsWith(TEXT("SM_House")) && !Transparent.Contains(Id);
        const FString Label=M->GetStringField(TEXT("label"));
        const bool bStreet=(Label==TEXT("Park-m28-91b654") || Label.StartsWith(TEXT("District ")) || Label.StartsWith(TEXT("SM_Ishikawa")) ||
            Label.StartsWith(TEXT("SM_Utility")) || Label.StartsWith(TEXT("SM_Parking"))) && !Transparent.Contains(Id);
        if ((bHouseOnly && !bVilla) || (bStreetOnly && !bStreet)) { continue; }
        const FString Name=bFacades ? Label : MeshName(Id);
        if (bHomeOnly && Name!=TEXT("SM_Detail_0108") && Name!=TEXT("SM_Detail_0109") && Name!=TEXT("SM_Detail_0115") &&
            Name!=TEXT("SM_Detail_0120") && Name!=TEXT("SM_Detail_0123")) { continue; }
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
            FVector Point=S.Vertices[I].Position();
            if (!bFacades && Label==TEXT("District 15 Verge") && FMath::IsNearlyEqual(Point.Y,-2524.,.1))
            {
                Point.Y=-3040.;
            }
            if (!bFacades && Label==TEXT("Park-m28-91b654") && Point.X> -985. && Point.Y> -3050.)
            {
                Point.X-=FMath::SmoothStep(-985.,-728.,Point.X)*102.;
            }
            IDs.Add(Builder.AppendVertex(Point));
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
                const bool bDrinkPrint=MatId==191 && (Name==TEXT("SM_Detail_0083") || Name==TEXT("SM_Atelier_2514"));
                FString Finish=bDrinkPrint ? FString(TEXT("/Game/Anzu/Materials/M_YamateDrinks.M_YamateDrinks")) : MaterialPath(MatId);
                if (bPlan)
                {
                    const auto Node=Library->GetArrayField(TEXT("nodes"))[Id]->AsObject();
                    const FString Coat=Node->GetArrayField(TEXT("paint"))[SlotIndex]->AsString();
                    if (!Coat.IsEmpty())
                        Finish=TEXT("/Game/Anzu/Architecture/MI_Bluff_")+Coat+TEXT(".MI_Bluff_")+Coat;
                }
                Interface=LoadObject<UMaterialInterface>(nullptr,*Finish);
                if (!Interface)
                {
                    UE_LOG(LogTemp,Error,TEXT("Missing material %s. Run Materials.py before baking geometry."),*Finish);
                    return 3;
                }
            }
            FStaticMaterial& Surface=Asset->GetStaticMaterials().AddDefaulted_GetRef();
            // Keep the solid frame shadows and window collision, but let
            // directional light pass through the house's clear glass.
            if (Name==TEXT("SM_Detail_0120") || Name==TEXT("SM_Detail_0109"))
            {
                FMeshSectionInfo Info(SlotIndex);
                Info.bCastShadow=DefaultSlots[Id][SlotIndex]!=132;
                Info.bAffectDistanceFieldLighting=Info.bCastShadow;
                Info.bVisibleInRayTracing=Info.bCastShadow;
                Info.bEnableCollision=bCollision;
                Asset->GetSectionInfoMap().Set(0,SlotIndex,Info);
                Asset->GetOriginalSectionInfoMap().Set(0,SlotIndex,Info);
            }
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
            if (bPlan)
            {
                Nanite.PositionPrecision=6;
                if (Name.StartsWith(TEXT("SM_Yamate_Glass_"))) Nanite.bEnabled=false;
            }
            Nanite.FallbackTarget=ENaniteFallbackTarget::PercentTriangles;
            // Keep the small bevels and the glazing islands in the ray tracing fallback.
            Nanite.bExplicitTangents=true;
            if (Name.StartsWith(TEXT("SM_Atelier_25")) && Name!=TEXT("SM_Atelier_2513"))
            {
                Nanite.ShapePreservation=ENaniteShapePreservation::PreserveArea;
                Nanite.PositionPrecision=5;
            }
            Nanite.FallbackPercentTriangles=1.f;
            Nanite.FallbackRelativeError=0.f;
            UE_LOG(LogTemp,Display,TEXT("Anzu architecture %s: %d triangles and %d material sections"),*Name,S.IndexCount/3,SlotIndex);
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
    return (bHomeOnly?Baked==5:Baked>0)?0:1;
#else
    return 1;
#endif
}
