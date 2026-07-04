#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Building_Module.h"
#include "BuildingGeneratorLibrary.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/** Which local axis of the mesh runs along the segment (its "length"/repeat direction). */
UENUM(BlueprintType)
enum class EBuildMeshAxis : uint8
{
	X UMETA(DisplayName = "X"),
	Y UMETA(DisplayName = "Y"),
	Z UMETA(DisplayName = "Z")
};

/** One planned module placement along a segment: the (shell) module class, its transform relative to the
 *  building, and the pattern letter (Role) at this position. Spawn it, set the module's Role from this,
 *  then the module reads its data tables by Role to pick the Main mesh. */
USTRUCT(BlueprintType)
struct FBuildingModulePlacement
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Building Generator")
	TSubclassOf<ABuilding_Module> ModuleClass;

	UPROPERTY(BlueprintReadOnly, Category = "Building Generator")
	FTransform RelativeTransform = FTransform::Identity;

	/** The pattern letter at this position (A/B/D...). Set the spawned module's Role from this. */
	UPROPERTY(BlueprintReadOnly, Category = "Building Generator")
	FName Role;
};

/** General-purpose helpers for tiling meshes (not tied to the building actor). */
UCLASS()
class BUILDINGGENERATORRUNTIME_API UBuildingGeneratorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Tile a mesh end-to-end from Start to End by adding instances to InstancedMesh, returning how many
	 * were placed.
	 * - Start/End are in InstancedMesh's local space (e.g. spline points read with space = Local).
	 * - LengthAxis: which local axis of the mesh is its length/run direction. The mesh is measured along
	 *   it and oriented so that axis follows the segment. (Flat wall meshes are often thin on X, so pick
	 *   the axis that's actually long — the log prints the mesh's X/Y/Z size to help.)
	 * - Mesh: null = use the component's existing mesh. Padding: extra space added per tile.
	 * - bStretchToFit: scale each tile along LengthAxis so a whole number fills the span (no gap).
	 * Mesh pivot is assumed centered. Call Clear Instances on the component before re-running.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	static int32 SpawnBetweenPoint(UInstancedStaticMeshComponent* InstancedMesh, FVector Start, FVector End,
		UStaticMesh* Mesh = nullptr, EBuildMeshAxis LengthAxis = EBuildMeshAxis::X, float Padding = 0.f, bool bStretchToFit = true);

	/**
	 * Lay out a segment from a pattern string (e.g. "ABBA") using ONE shell module for every tile. Each
	 * pattern letter becomes a tile tagged with its letter (Role) — set the spawned module's Role from it
	 * so the module can pick its Main mesh from its own data tables. The FillerLetter (default "A") expands
	 * to fill the space left by the fixed letters; the row is centered. Tiles are a uniform width (the
	 * shell's size on LengthAxis, or its Width). Returns one placement (shell class + transform + Role) per
	 * tile. Start/End are in the building's local space; tiles are oriented with LengthAxis along the
	 * segment and Z up.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	static TArray<FBuildingModulePlacement> PlanSegment(TSubclassOf<ABuilding_Module> ModuleClass,
		FVector Start, FVector End, const FString& Pattern, FName FillerLetter = TEXT("A"),
		EBuildMeshAxis LengthAxis = EBuildMeshAxis::Y, bool bFlipFacing = false);

	/**
	 * Return the Static Mesh of every row of DataTable where Role, Section, Thematic AND Size all match
	 * (exact; enum columns matched by their value name, case-insensitive). Works with a Blueprint row
	 * struct — columns are matched by their authored names "Role"/"Section"/"Thematic"/"Size", and the
	 * mesh is read from the row's StaticMesh property. Usually you'll take index 0 of the result.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	static TArray<UStaticMesh*> FindSectionMeshes(const UDataTable* DataTable, FName Role, FName Section, FName Thematic, int32 Size = 1);

	/**
	 * First row of DataTable whose Role, Section AND Thematic match (enum columns matched by their value
	 * name, case-insensitive). Fills OutMesh (the row's Static Mesh), OutSize (the row's Size, clamped to
	 * >= 1) and OutCornerDeform (the row's "CornerDeformation" bool) and returns true. Unlike
	 * FindSectionMeshes, Size is NOT a filter here — it's returned so a caller can span that many section
	 * slots. Returns false (OutMesh null, OutSize 1, OutCornerDeform false) if nothing matches.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	static bool FindSection(const UDataTable* DataTable, FName Role, FName Section, FName Thematic,
		UStaticMesh*& OutMesh, int32& OutSize, bool& OutCornerDeform);

	/**
	 * Static Mesh of the row at Index (0 = first row, in the table's row order). Ignores Role/Section/etc.
	 * — just "give me the mesh of row N". Returns null if the table is null or Index is out of range.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	static UStaticMesh* GetSectionMeshAtIndex(const UDataTable* DataTable, int32 Index);

	/**
	 * Material of the first row whose Thematic, Material's Name AND Material Variante all match (enum matched
	 * by value name, strings exact; case-insensitive). Columns matched by authored name "Thematic" /
	 * "Material's Name" / "Material Variante"; the material is read from the row's Material property. Returns
	 * null if nothing matches.
	 */
	UFUNCTION(BlueprintCallable, Category = "Building Generator")
	static UMaterialInterface* FindMaterial(const UDataTable* DataTable, FName Thematic, FName MaterialName, FName Variant);
};
