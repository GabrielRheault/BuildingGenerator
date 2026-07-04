using UnrealBuildTool;

public class BuildingGeneratorEditor : ModuleRules
{
	public BuildingGeneratorEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",               // GEditor, actor spawning/selection, FEdMode, FViewportClick
			"EditorFramework",        // FEditorModeInfo (RegisterMode)
			"InputCore",              // EKeys (click/Enter/Esc/Backspace handling)
			"LevelEditor",
			"ToolMenus",              // Tools menu entry
			"Slate",
			"SlateCore",
			"PropertyEditor",         // details view in the panel
			"WorkspaceMenuStructure", // Window-menu category for the panel tab
			"DeveloperSettings",      // UBuildingGeneratorSettings
			"BuildingGeneratorRuntime", // ABuildingSpline
		});
	}
}
