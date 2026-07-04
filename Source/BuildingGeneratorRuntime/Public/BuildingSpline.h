#pragma once

#include "CoreMinimal.h"
#include "BuildingGeneratorBase.h"
#include "BuildingSpline.generated.h"

class ABuilding_Floor;
class ABuilding_Roof;
class ABuilding_Module;
class UBuildingModuleLibrary;
class UBuildingTemplate;

/** One floor's stored spline points (local space). Held in a separate array matched to Floors by index. */
USTRUCT(BlueprintType)
struct FBuildingFloorShape
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	TArray<FVector> Points;
};

/** Per-floor options edited (and reordered) on the building. The floor's index is its position in
 *  ABuildingSpline::Floors; move entries to move floors around. */
USTRUCT(BlueprintType)
struct FBuildingFloorDef
{
	GENERATED_BODY()

	/** Which Building_Floor Blueprint to spawn for this floor (e.g. a standard floor vs a roof floor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	TSubclassOf<ABuilding_Floor> FloorClass;

	/** Module catalog this floor resolves its pattern against. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	TObjectPtr<UBuildingModuleLibrary> ModuleLibrary;

	/** Default segment pattern for this floor, e.g. "ABBA" (A = filler). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	FString Pattern;

	/** Per-segment pattern overrides (by spline segment index); empty entry = use Pattern. The
	 *  click-a-segment tool edits these; the building pushes them onto the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	TArray<FString> SegmentPatterns;

	/** Theme tag passed to the floor (your Blueprint maps it to materials / variants). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	FName Theme;

	/** Optional height override (uu) for stacking. 0 = use the floor's auto-measured GetFloorHeight(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Floor")
	float HeightOverride = 0.f;
};

/**
 * The building: a footprint Spline plus a list of floors. Generate spawns one ABuilding_Floor per entry
 * in Floors, copies the footprint into it, stacks it vertically (by each floor's height), and attaches it
 * as a child so moving the building moves every floor. Drive the spawn/stack loop from the Generate event
 * using SpawnFloor; reshape an individual floor's spline afterwards for a non-uniform building.
 */
UCLASS(Blueprintable)
class BUILDINGGENERATORRUNTIME_API ABuildingSpline : public ABuildingGeneratorBase
{
	GENERATED_BODY()

public:
	/** The building's floors, bottom to top — one entry per floor, each with its own options. Add/remove
	 *  or reorder entries to change the building. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	TArray<FBuildingFloorDef> Floors;

	/** Template copied into a Floors element each time you add one, so new floors aren't blank. Set it
	 *  once with your usual FloorClass / ModuleLibrary / Pattern. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	FBuildingFloorDef DefaultFloor;

#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent) override;
#endif

	/** Stored spline points per floor, matched to Floors by index. Captured on regenerate (SaveFloorShapes)
	 *  so reshaped floors keep their position instead of snapping back to the footprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	TArray<FBuildingFloorShape> FloorShapes;

	/** Floor actors spawned by SpawnFloor, tracked so ClearFloors can remove them on the next Generate. */
	UPROPERTY()
	TArray<TObjectPtr<ABuilding_Floor>> SpawnedFloors;

	/** Roof actors spawned by SpawnRoof, tracked so ClearFloors removes them too. */
	UPROPERTY()
	TArray<TObjectPtr<ABuilding_Roof>> SpawnedRoofs;

	/** Destroy every floor AND roof spawned. Call this FIRST in your Generate logic so rebuilds don't stack. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void ClearFloors();

	/** Spawn a floor actor attached to this building at RelativeTransform, tracked for ClearFloors. Returns
	 *  it so you can copy the footprint into it (CopyShapeFrom), set its ModuleLibrary/Pattern/Theme, and Generate. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	ABuilding_Floor* SpawnFloor(TSubclassOf<ABuilding_Floor> FloorClass, FTransform RelativeTransform);

	/** Spawn a roof actor attached to this building at RelativeTransform, tracked for ClearFloors. Returns
	 *  it so you can CopyShapeFrom(self.Spline) + Build to cap the top. Call at the end of the floor loop. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	ABuilding_Roof* SpawnRoof(TSubclassOf<ABuilding_Roof> RoofClass, FTransform RelativeTransform);

	/**
	 * Spawn a flat cap on each floor that a smaller floor above leaves exposed (a setback/terrace). For each
	 * floor i, computes the 2D difference (floor i footprint − floor i+1 footprint) and, if non-empty, spawns
	 * a RoofClass cap of exactly that exposed shape (holes included) as a child of floor i at its top. No cap
	 * where the shapes match or the floor above is bigger. Call after the floor loop (floors must be shaped).
	 */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void SpawnSetbackRoofs(TSubclassOf<ABuilding_Roof> RoofClass);

	/**
	 * Stamp a style template onto this building: sets every floor's Theme = Template.Thematic and its Pattern
	 * by role — ground floor (index 0) gets GroundPattern, the last floor gets TopPattern (priority), the rest
	 * get MiddlePattern. Does not touch the footprint. The Thematic Variante lives on your Blueprint, so read
	 * Template.ThematicVariante and set your variant variable after calling this. Call before Generate.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void ApplyTemplate(const UBuildingTemplate* Template);

	/** Capture this building's per-role patterns + Thematic into Template (Ground = floor 0, Top = last,
	 *  Middle = an in-between floor). Set Template.ThematicVariante from your Blueprint variable separately. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void SaveToTemplate(UBuildingTemplate* Template) const;

	/** Capture each currently-spawned floor's spline points into FloorShapes[index]. Call FIRST in Generate
	 *  (before ClearFloors) so manual reshaping is stored on the building before the floors are destroyed. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void SaveFloorShapes();

	/** Give the floor its stored shape (FloorShapes[FloorIndex]) if any, else copy the building footprint.
	 *  Call after SpawnFloor for each floor. */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	void ApplyFloorShape(int32 FloorIndex, ABuilding_Floor* Floor);
};
