#pragma once

#include "CoreMinimal.h"
#include "EdMode.h"

class ABuildingGeneratorBase;

/**
 * Editor mode for drawing a building footprint spline in the viewport: left-click places points, Enter
 * finishes, Esc cancels, Backspace removes the last point. Activated by the panel's "Draw Spline" button.
 * On enter it spawns the configured Building (empty spline); on finish it updates the spline + runs
 * Generate (which spawns the floors).
 */
class FBuildingSplineDrawMode : public FEdMode
{
public:
	static const FEditorModeID EM_BuildingSplineDraw;

	// FEdMode
	virtual void Enter() override;
	virtual void Exit() override;
	virtual bool HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* HitProxy, const FViewportClick& Click) override;
	virtual bool InputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key, EInputEvent Event) override;
	virtual void Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI) override;
	virtual bool UsesToolkits() const override { return false; }

private:
	/** Finish drawing: commit (>=2 points) updates the spline + runs Generate; otherwise the actor is
	 *  discarded. Either way the mode deactivates. */
	void Finish(bool bCommit);

	/** Ray -> world point: line-trace against geometry, falling back to the Z=0 plane. */
	bool TraceWorld(const FVector& Origin, const FVector& Dir, FVector& OutLocation) const;

	TWeakObjectPtr<ABuildingGeneratorBase> Target;
	TArray<FVector> Points; // world-space points placed so far (for render feedback)
};
