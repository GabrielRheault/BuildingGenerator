#pragma once

#include "CoreMinimal.h"
#include "ComponentVisualizer.h"

class ABuilding_Floor;

/** Which floor + segment the user last clicked. Read by the panel to show/edit that segment's pattern. */
namespace BuildingSegmentSelection
{
	extern TWeakObjectPtr<ABuilding_Floor> SelectedFloor;
	extern int32 SelectedSegment;

	bool IsValid();
	/** The selected segment's override pattern (empty if none). */
	FString GetPattern();
	/** Write the override onto the floor + persist it on the building (Floors[i]), then rebuild the floor. */
	void SetPattern(const FString& Pattern);
	/** e.g. "Floor 0 — segment 2". */
	FString Describe();
}

/** Draws a clickable marker at each spline-segment midpoint of an ABuilding_Floor; clicking selects it. */
class FBuildingSegmentVisualizer : public FComponentVisualizer
{
public:
	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
	virtual bool VisProxyHandleClick(FEditorViewportClient* InViewportClient, HComponentVisProxy* VisProxy, const FViewportClick& Click) override;
};
