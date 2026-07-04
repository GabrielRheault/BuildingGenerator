#include "BuildingGeneratorEditorModule.h"
#include "BuildingGeneratorPanel.h"
#include "BuildingSplineDrawMode.h"
#include "BuildingSegmentVisualizer.h"
#include "BuildingSegmentPicker.h"

#include "ToolMenus.h"
#include "EditorModeRegistry.h"
#include "Framework/Commands/UIAction.h"
#include "Textures/SlateIcon.h"
#include "UnrealEdGlobals.h"        // GUnrealEd
#include "Editor/UnrealEdEngine.h"  // UUnrealEdEngine::Register/UnregisterComponentVisualizer
#include "Misc/CoreDelegates.h"     // OnPostEngineInit (GUnrealEd may not exist yet at module load)

#define LOCTEXT_NAMESPACE "BuildingGenerator"

IMPLEMENT_MODULE(FBuildingGeneratorEditorModule, BuildingGeneratorEditor)

void FBuildingGeneratorEditorModule::StartupModule()
{
	UE_LOG(LogTemp, Log, TEXT("[BuildingGenerator] editor module loaded (built %s %s)"), TEXT(__DATE__), TEXT(__TIME__));

	if (UToolMenus::IsToolMenuUIEnabled())
	{
		UToolMenus::RegisterStartupCallback(
			FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FBuildingGeneratorEditorModule::RegisterMenus));
	}

	// Spline-draw editor mode (hidden from the modes toolbar; activated by the panel's Draw Spline button).
	FEditorModeRegistry::Get().RegisterMode<FBuildingSplineDrawMode>(
		FBuildingSplineDrawMode::EM_BuildingSplineDraw,
		LOCTEXT("DrawModeName", "Building Spline Draw"),
		FSlateIcon(),
		/*bVisible=*/false);

	// Clickable per-segment markers on a floor's SegmentPicker component. GUnrealEd may not exist yet at
	// this loading phase, so register now if it does, otherwise defer until after engine init.
	auto RegisterSegmentVis = []()
	{
		if (GUnrealEd)
		{
			TSharedPtr<FBuildingSegmentVisualizer> SegmentVis = MakeShareable(new FBuildingSegmentVisualizer());
			GUnrealEd->RegisterComponentVisualizer(UBuildingSegmentPicker::StaticClass()->GetFName(), SegmentVis);
			SegmentVis->OnRegister();
		}
	};
	if (GUnrealEd) { RegisterSegmentVis(); }
	else { FCoreDelegates::OnPostEngineInit.AddLambda(RegisterSegmentVis); }

	BuildingGeneratorPanel::Register();
}

void FBuildingGeneratorEditorModule::ShutdownModule()
{
	BuildingGeneratorPanel::Unregister();

	if (GUnrealEd)
	{
		GUnrealEd->UnregisterComponentVisualizer(UBuildingSegmentPicker::StaticClass()->GetFName());
	}

	if (UObjectInitialized())
	{
		FEditorModeRegistry::Get().UnregisterMode(FBuildingSplineDrawMode::EM_BuildingSplineDraw);
	}

	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
}

void FBuildingGeneratorEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenu* ToolsMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
	if (!ToolsMenu)
	{
		return;
	}

	FToolMenuSection& Section = ToolsMenu->FindOrAddSection("BuildingGenerator");
	Section.AddMenuEntry(
		"BuildingGenerator",
		LOCTEXT("BuildingGenerator", "Building Generator"),
		LOCTEXT("BuildingGeneratorTip", "Open the Building Generator panel (draw a spline, then generate)."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateStatic(&BuildingGeneratorPanel::Open)));
}

#undef LOCTEXT_NAMESPACE
