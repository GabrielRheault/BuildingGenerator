#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingGeneratorBase.generated.h"

class USplineComponent;

/**
 * Shared base for the spline-driven actors in the Building Generator: a single closed-loop Spline as the
 * root plus a Generate() event the editor can call. Concrete subclasses are ABuilding_Floor (builds
 * modules along its spline) and ABuildingSpline (spawns + stacks floors). Abstract: don't place directly.
 */
UCLASS(Abstract, Blueprintable)
class BUILDINGGENERATORRUNTIME_API ABuildingGeneratorBase : public AActor
{
	GENERATED_BODY()

public:
	ABuildingGeneratorBase();

	/** The path this actor follows (a floor's footprint, or the building's base footprint). Closed loop. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building Generator")
	TObjectPtr<USplineComponent> Spline;

	/** Build (or rebuild). Override in your Blueprint to drive the build from the Generate button. The
	 *  default just re-runs the Construction Script. Called by the panel's Generate and the draw tool. */
	UFUNCTION(BlueprintNativeEvent, CallInEditor, Category = "Building Generator")
	void Generate();
	virtual void Generate_Implementation();

	/** Plain callable that triggers Generate() — use this to build one actor from another Blueprint (a
	 *  BlueprintNativeEvent like Generate doesn't show in the cross-Blueprint call menu; this does). */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void Build();

	/** Replace this actor's spline points with a copy of Source's (local space, point types + closed-loop).
	 *  Use it to copy the building footprint into a freshly spawned floor/roof. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void CopyShapeFrom(USplineComponent* Source);

	/** Replace this actor's spline points with these local-space points (Linear, closed loop). No-op if empty. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void ApplyShape(const TArray<FVector>& InPoints);

	/** This actor's current spline points in local space. */
	UFUNCTION(BlueprintPure, Category = "Building Generator")
	TArray<FVector> GetShapePoints() const;

	/** Move the pivot to the XY center of the spline's bounding box (Z stays at the base), keeping the
	 *  spline geometry in the same world place. The draw tool calls this right after you finish drawing. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void CenterPivotXY();
};
