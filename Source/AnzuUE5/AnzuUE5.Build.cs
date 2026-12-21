using UnrealBuildTool;

public class AnzuUE5 : ModuleRules
{
    public AnzuUE5(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "InputCore", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new string[] { "SlateCore", "Slate", "ImageWrapper", "PhysicsCore", "RenderCore", "RHI", "Niagara" });
        if (Target.Platform == UnrealTargetPlatform.Win64) PrivateDependencyModuleNames.Add("DLSSBlueprint");
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "Chaos", "ChaosClothAsset", "ChaosClothAssetDataflowNodes", "DataflowCore", "GeometryCollectionEngine", "MeshDescription", "MeshConversion", "StaticMeshDescription", "AssetRegistry" });
        }
    }
}
