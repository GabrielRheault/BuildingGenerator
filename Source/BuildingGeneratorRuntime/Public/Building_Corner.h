#pragma once

#include "CoreMinimal.h"
#include "Building_Module.h"
#include "Building_Corner.generated.h"

class USceneComponent;
class UDataTable;

/**
 * A corner piece: a Building_Module spawned at a footprint corner. The floor sets this corner's spline data
 * (Start/End + incoming/outgoing tangents, in the floor's local space) via SetCornerData; your BP_Corner
 * Generate then builds the bent pieces with AddCornerMesh (inherited) using those values. All corner-specific
 * authoring lives in the BP_Corner Blueprint — spawn it at each corner and work inside it.
 */
UCLASS(Blueprintable)
class BUILDINGGENERATORRUNTIME_API ABuilding_Corner : public ABuilding_Module
{
	GENERATED_BODY()

public:
	/** Corner spline endpoints/tangents (floor-local), set by the floor when it spawns this corner. Feed
	 *  them straight into AddCornerMesh in your BP_Corner Generate. */
	UPROPERTY(BlueprintReadOnly, Category = "Corner")
	FVector CornerStart = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Corner")
	FVector CornerEnd = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Corner")
	FVector CornerStartTangent = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Corner")
	FVector CornerEndTangent = FVector::ZeroVector;

	/** Store the corner's spline data (called by the floor's SpawnCorner before Build). */
	UFUNCTION(BlueprintCallable, Category = "Corner")
	void SetCornerData(FVector Start, FVector End, FVector StartTangent, FVector EndTangent);

	/**
	 * Build the whole corner from one data table (all four sections in it) — the corner counterpart of
	 * AssembleSections. For each child mesh component of SectionRoot (the BBox and any non-mesh child are
	 * skipped), it looks up the row by RoleLetter + the child's name (Bottom/Main/Top/Header) + Thematic
	 * (same filter as FindSection), and spawns a spline-mesh bent along this corner at the child's relative
	 * Z (so the component heights in your BP become the section offsets). Clears previous corner meshes first.
	 */
	UFUNCTION(BlueprintCallable, Category = "Corner")
	void AssembleCorner(const UDataTable* CornerTable, USceneComponent* SectionRoot, FName RoleLetter, FName Thematic);
};
