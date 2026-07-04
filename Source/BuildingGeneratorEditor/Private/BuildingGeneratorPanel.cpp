#include "BuildingGeneratorPanel.h"
#include "BuildingGeneratorSettings.h"
#include "BuildingGeneratorBase.h"
#include "Building_Module.h"
#include "BuildingSpline.h"
#include "BuildingTemplate.h"
#include "BuildingSplineDrawMode.h"
#include "BuildingSegmentVisualizer.h"
#include "PropertyCustomizationHelpers.h" // SObjectPropertyEntryBox

#include "Editor.h"
#include "EditorModeManager.h"   // GLevelEditorModeTools()->ActivateMode
#include "Selection.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "PropertyEditorDelegates.h"
#include "IDetailsView.h"

#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Styling/AppStyle.h"
#include "Textures/SlateIcon.h"

#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "BuildingGeneratorPanel"

namespace
{
	const FName GTabName(TEXT("BuildingGeneratorPanel"));
	TSharedPtr<IDetailsView> GDetails;        // follows the editor selection
	FDelegateHandle GSelectionHandle;
	TWeakObjectPtr<UBuildingTemplate> GSelectedTemplate; // template asset chosen in the panel

	/** Point the details view at the selected Building Spline(s), so selecting one loads its params. */
	void RefreshSelectionDetails()
	{
		if (!GDetails.IsValid())
		{
			return;
		}
		TArray<UObject*> Objs;
		if (GEditor)
		{
			if (USelection* Sel = GEditor->GetSelectedActors())
			{
				TArray<AActor*> Actors;
				Sel->GetSelectedObjects<AActor>(Actors);
				for (AActor* A : Actors)
				{
					if (A && (A->IsA<ABuildingGeneratorBase>() || A->IsA<ABuilding_Module>())) { Objs.Add(A); }
				}
			}
		}
		GDetails->SetObjects(Objs);
	}

	void OnSelectionChanged(UObject*)
	{
		RefreshSelectionDetails();
	}

	/** Whitelist: only show properties in the Building / Floor / Module categories (and sub-groups like
	 *  "Module|Sections"); hide everything else (Transform, HLOD, Spline, Tags, Rendering, Cooking, ...). */
	bool IsAllowedCategory(const FProperty* Prop)
	{
		if (!Prop) { return false; }
		FString Cat = Prop->GetMetaData(TEXT("Category"));
		if (Cat.IsEmpty()) { return false; }
		int32 Bar;
		if (Cat.FindChar(TEXT('|'), Bar)) { Cat = Cat.Left(Bar); } // root of "Module|Sections", etc.
		return Cat == TEXT("Building") || Cat == TEXT("Floor") || Cat == TEXT("Module");
	}

	bool IsBlueprintVar(const FPropertyAndParent& PropertyAndParent)
	{
		if (IsAllowedCategory(&PropertyAndParent.Property))
		{
			return true;
		}
		// Struct/array-element fields defer to their containing property's category (e.g. a "Floor" vector's
		// X/Y/Z, or a "Floor" array's elements). But do NOT descend into an object/component reference: a
		// component exposed in an allowed category (e.g. SegmentPicker, Category="Floor") would otherwise
		// drag its whole Rendering/Physics/LOD/Tags/... sub-tree into the panel.
		for (const FProperty* Parent : PropertyAndParent.ParentProperties)
		{
			if (CastField<FObjectPropertyBase>(Parent)) { return false; }
		}
		for (const FProperty* Parent : PropertyAndParent.ParentProperties)
		{
			if (IsAllowedCategory(Parent)) { return true; }
		}
		return false;
	}

	/** Fixed-size toolbar button (icon slot). bEnabled=false makes an empty reserved placeholder. */
	TSharedRef<SWidget> ToolButton(const FText& Label, const FText& Tip, bool bEnabled, TFunction<void()> Fn)
	{
		return SNew(SBox).WidthOverride(90.f).HeightOverride(32.f)
		[
			SNew(SButton)
			.ToolTipText(Tip)
			.IsEnabled(bEnabled)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda([Fn]() { if (Fn) { Fn(); } return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Label)
			]
		];
	}

	TSharedRef<SWidget> ActionButton(const FText& Label, const FText& Tip, TFunction<void()> Fn)
	{
		return SNew(SButton)
			.ToolTipText(Tip)
			.HAlign(HAlign_Center)
			.ContentPadding(FMargin(6.f, 4.f))
			.OnClicked_Lambda([Fn]() { Fn(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Label)
			];
	}

	/** Enter the in-viewport spline-draw mode (spawns a building + lets you click points; Enter finishes). */
	void StartDrawSpline()
	{
		GLevelEditorModeTools().ActivateMode(FBuildingSplineDrawMode::EM_BuildingSplineDraw);
	}

	/** Call Generate() on every selected Building Spline. */
	void GenerateSelected()
	{
		if (!GEditor)
		{
			return;
		}
		int32 Count = 0;
		if (USelection* Sel = GEditor->GetSelectedActors())
		{
			TArray<AActor*> Actors;
			Sel->GetSelectedObjects<AActor>(Actors);
			for (AActor* A : Actors)
			{
				if (ABuildingGeneratorBase* B = Cast<ABuildingGeneratorBase>(A))
				{
					B->Generate();
					++Count;
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[BuildingGenerator] Generate called on %d actor(s)."), Count);
	}

	/** The selected buildings (ABuildingSpline) in the level. */
	TArray<ABuildingSpline*> GetSelectedBuildings()
	{
		TArray<ABuildingSpline*> Out;
		if (GEditor)
		{
			if (USelection* Sel = GEditor->GetSelectedActors())
			{
				Sel->GetSelectedObjects<ABuildingSpline>(Out);
			}
		}
		return Out;
	}

	/** Capture the first selected building's style into the chosen template asset. */
	void SaveTemplateFromSelection()
	{
		UBuildingTemplate* T = GSelectedTemplate.Get();
		if (!T) { return; }
		TArray<ABuildingSpline*> Buildings = GetSelectedBuildings();
		if (Buildings.Num() > 0 && Buildings[0])
		{
			Buildings[0]->SaveToTemplate(T);
			UE_LOG(LogTemp, Log, TEXT("[BuildingGenerator] Saved template '%s' from '%s'."), *T->GetName(), *Buildings[0]->GetName());
		}
	}

	/** Apply the chosen template to every selected building, then regenerate. */
	void ApplyTemplateToSelection()
	{
		UBuildingTemplate* T = GSelectedTemplate.Get();
		if (!T) { return; }
		int32 Count = 0;
		for (ABuildingSpline* B : GetSelectedBuildings())
		{
			if (B)
			{
				B->ApplyTemplate(T);
				B->Generate();
				++Count;
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[BuildingGenerator] Applied template '%s' to %d building(s)."), *T->GetName(), Count);
	}

	TSharedRef<SDockTab> SpawnPanelTab(const FSpawnTabArgs&)
	{
		FPropertyEditorModule& PE = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		FDetailsViewArgs Args;
		Args.bAllowSearch = false;
		Args.bHideSelectionTip = true;
		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		GDetails = PE.CreateDetailView(Args);
		GDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateStatic(&IsBlueprintVar));
		RefreshSelectionDetails();

		if (!GSelectionHandle.IsValid())
		{
			GSelectionHandle = USelection::SelectionChangedEvent.AddStatic(&OnSelectionChanged);
		}

		return SNew(SDockTab)
			.TabRole(ETabRole::NomadTab)
			.OnTabClosed_Lambda([](TSharedRef<SDockTab>)
			{
				if (GSelectionHandle.IsValid())
				{
					USelection::SelectionChangedEvent.Remove(GSelectionHandle);
					GSelectionHandle.Reset();
				}
				GDetails.Reset();
			})
			[
				SNew(SVerticalBox)

				// --- Top: spline tool(s) ---
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
						[
							SNew(STextBlock).Text(LOCTEXT("ToolsHdr", "Spline Tool"))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
							[
								// Button 1: Draw Spline -> enters the in-viewport draw mode (click points, Enter to finish).
								ToolButton(LOCTEXT("Draw", "Draw Spline"),
									LOCTEXT("DrawTip", "Draw mode: left-click in the viewport to add spline points, Enter to finish (Esc cancels, Backspace undoes). Spawns the configured Building Class and runs Generate when you finish."),
									true, []() { StartDrawSpline(); })
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
							[
								ToolButton(FText::GetEmpty(), LOCTEXT("Reserved", "(reserved)"), false, nullptr)
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
							[
								ToolButton(FText::GetEmpty(), LOCTEXT("Reserved2", "(reserved)"), false, nullptr)
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								ToolButton(FText::GetEmpty(), LOCTEXT("Reserved3", "(reserved)"), false, nullptr)
							]
						]
					]
				]

				// --- Middle: filtered details (only the Building / Floor / Module groups show) ---
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(8.f, 8.f, 8.f, 2.f)
				[
					GDetails.ToSharedRef()
				]

				// --- Selected segment pattern (appears after clicking a wall marker on a selected floor) ---
				+ SVerticalBox::Slot().AutoHeight().Padding(8.f, 0.f, 8.f, 8.f)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.f)
					.Visibility_Lambda([]() { return BuildingSegmentSelection::IsValid() ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
						[
							SNew(STextBlock).Text_Lambda([]() { return FText::FromString(BuildingSegmentSelection::Describe()); })
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SEditableTextBox)
							.HintText(LOCTEXT("SegPatHint", "Pattern (e.g. ABBA) — empty = floor default"))
							.Text_Lambda([]() { return FText::FromString(BuildingSegmentSelection::GetPattern()); })
							.OnTextCommitted_Lambda([](const FText& InText, ETextCommit::Type) { BuildingSegmentSelection::SetPattern(InText.ToString()); })
						]
					]
				]

				// --- Template: pick an asset, save the selected building into it or apply it ---
				+ SVerticalBox::Slot().AutoHeight().Padding(8.f, 0.f, 8.f, 8.f)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
						[
							SNew(STextBlock).Text(LOCTEXT("TemplateHdr", "Template"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
						[
							SNew(SObjectPropertyEntryBox)
							.AllowedClass(UBuildingTemplate::StaticClass())
							.DisplayThumbnail(false)
							.ObjectPath_Lambda([]() { return GSelectedTemplate.IsValid() ? GSelectedTemplate->GetPathName() : FString(); })
							.OnObjectChanged_Lambda([](const FAssetData& Asset) { GSelectedTemplate = Cast<UBuildingTemplate>(Asset.GetAsset()); })
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
							[
								ActionButton(LOCTEXT("SaveTemplate", "Save Template"),
									LOCTEXT("SaveTemplateTip", "Store the selected building's Thematic + role patterns into the chosen template asset."),
									[]() { SaveTemplateFromSelection(); })
							]
							+ SHorizontalBox::Slot().FillWidth(1.f)
							[
								ActionButton(LOCTEXT("ApplyTemplate", "Apply Template"),
									LOCTEXT("ApplyTemplateTip", "Apply the chosen template to the selected building(s) and regenerate."),
									[]() { ApplyTemplateToSelection(); })
							]
						]
					]
				]

				// --- Bottom: generate ---
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
					.Padding(8.f)
					[
						ActionButton(LOCTEXT("Generate", "Generate"),
							LOCTEXT("GenerateTip", "Call Generate() on the selected Building Spline(s)."),
							[]() { GenerateSelected(); })
					]
				]
			];
	}
}

void BuildingGeneratorPanel::Register()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(GTabName, FOnSpawnTab::CreateStatic(&SpawnPanelTab))
		.SetDisplayName(LOCTEXT("PanelTitle", "Building Generator"))
		.SetTooltipText(LOCTEXT("PanelTooltip", "Draw a spline and generate a building along it."))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Settings"));
}

void BuildingGeneratorPanel::Unregister()
{
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(GTabName);
	}
}

void BuildingGeneratorPanel::Open()
{
	FGlobalTabmanager::Get()->TryInvokeTab(GTabName);
}

#undef LOCTEXT_NAMESPACE
