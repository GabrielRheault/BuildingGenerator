#pragma once

#include "CoreMinimal.h"
#include "BuildingGeneratorBase.h"
#include "Building_Floor.generated.h"

class ABuilding_Module;
class ABuilding_Corner;
class UBuildingModuleLibrary;
class UBuildingSegmentPicker;
class USplineComponent;

/** One corner of a floor's footprint: the deform endpoints + tangents (floor-local space) to feed a corner
 *  module's BuildCorner. Start/End sit half a corner-width back along the incoming / forward along the
 *  outgoing wall; the tangents are those wall directions (length ~ the span). */
USTRUCT(BlueprintType)
struct FBuildingCorner
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Floor") FVector Start = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Floor") FVector End = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Floor") FVector StartTangent = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Floor") FVector EndTangent = FVector::ZeroVector;
};

/**
 * A single floor: builds modules along its own spline. Derive a Blueprint from this (e.g. reparent your
 * old BP_SplineMesh here), set its ModuleLibrary/Pattern, and drive the build from the Generate event using
 * PlanSegment + SpawnModule. The building (ABuildingSpline) spawns one of these per floor, copies a
 * footprint into it, stacks it by GetFloorHeight(), and attaches it as a child so the whole building
 * moves together. Reshape an individual floor's spline for a non-uniform building.
 */
UCLASS(Blueprintable)
class BUILDINGGENERATORRUNTIME_API ABuilding_Floor : public ABuildingGeneratorBase
{
	GENERATED_BODY()

public:
	ABuilding_Floor();

	/** Gives the editor's segment-picker visualizer a component to draw on. No runtime behaviour. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Floor")
	TObjectPtr<UBuildingSegmentPicker> SegmentPicker;

	/** This floor's index in the building's Floors array, set by the building when it spawns the floor.
	 *  The click-a-segment tool uses it to write the edited pattern back to the building (persistent). */
	UPROPERTY(BlueprintReadWrite, Category = "Floor")
	int32 FloorIndex = 0;

	/** The module catalog this floor resolves its pattern against. Assign your Module Library asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	TObjectPtr<UBuildingModuleLibrary> ModuleLibrary;

	/** Default segment pattern for this floor, e.g. "ABBA" (A = filler). Used by any segment without an
	 *  override in SegmentPatterns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	FString Pattern;

	/** Per-segment pattern overrides, indexed by spline segment. An empty entry (or out-of-range) falls
	 *  back to Pattern. The click-a-segment tool edits these. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	TArray<FString> SegmentPatterns;

	/** Pattern for a segment: its SegmentPatterns entry if set, otherwise the floor's default Pattern.
	 *  Use this (with the segment index) in your build loop instead of Pattern. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	FString GetSegmentPattern(int32 SegmentIndex) const;

	/** True if the footprint spline winds clockwise (viewed from above). Feed this into PlanSegment's
	 *  bFlipFacing (directly or negated, whichever makes your meshes face outward) so the facing no longer
	 *  depends on which way you drew the spline. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	bool IsFootprintClockwise() const;

	/**
	 * Find the footprint's corners (points where the wall changes direction by more than AngleThresholdDeg)
	 * and return the deform endpoints/tangents for each. HalfWidth is how far the corner piece reaches back
	 * along each wall (≈ half a module); TangentScale tunes how bulged the bend is. Loop the result, spawn a
	 * corner module at identity, AssembleSections it, then call BuildCorner with each entry's values.
	 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	TArray<FBuildingCorner> GetCorners(float HalfWidth = 100.f, float TangentScale = 1.f, float AngleThresholdDeg = 5.f) const;

	/**
	 * Spawn a corner piece at identity (so the floor-local corner data lines up), store its spline data, and
	 * track it for ClearModules. Loop GetCorners, call this per corner, then Build() it — its BP_Corner
	 * Generate reads CornerStart/End/tangents and builds the bent meshes via AddCornerMesh.
	 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	ABuilding_Corner* SpawnCorner(TSubclassOf<ABuilding_Corner> CornerClass, FVector Start, FVector End,
		FVector StartTangent, FVector EndTangent);

	/** Theme tag for this floor — your Blueprint maps it to materials / module variants. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	FName Theme;

	/** This floor is the ground floor (rez-de-chaussée). Branch on it in your build logic (e.g. a door). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	bool bIsGroundFloor = false;

	/** This floor is the top / roof floor. Branch on it (e.g. a different header, or roof modules). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	bool bIsRoof = false;

	/** Modules spawned by SpawnModule, tracked so ClearModules can remove them on the next Generate. */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> SpawnedModules;

	/** Destroy everything SpawnModule made. Call this FIRST in your Generate logic so rebuilds don't stack. */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void ClearModules();

	// Also clean up our modules when the floor itself is destroyed (e.g. ClearFloors on the building) —
	// attached actors aren't auto-destroyed with their parent, so without this they'd orphan in the level.
	virtual void Destroyed() override;

	/** Spawn a module actor attached to this floor at RelativeTransform, tracked for ClearModules. Returns
	 *  it so you can call OnPlaced. */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	ABuilding_Module* SpawnModule(TSubclassOf<ABuilding_Module> ModuleClass, FTransform RelativeTransform);

	/** Auto-measured floor height (uu) = the tallest library module's total stacked-section Z size. The
	 *  building uses this to stack floors. Returns 0 if nothing measurable. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	float GetFloorHeight() const;

	// CopyShapeFrom / ApplyShape / GetShapePoints are inherited from ABuildingGeneratorBase.
};
