using UnrealBuildTool;

public class BuildingGeneratorRuntime : ModuleRules
{
	public BuildingGeneratorRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",                    // AActor, USplineComponent
			"ProceduralMeshComponent",   // roof cap mesh
			"GeometryCore",              // FGeneralPolygon2d (setback footprint math)
			"GeometryAlgorithms",        // PolygonsDifference + FConstrainedDelaunay2 (setback caps)
		});
	}
}
