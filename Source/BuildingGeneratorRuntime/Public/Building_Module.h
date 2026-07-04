#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Building_Module.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USplineMeshComponent;
class UBuildingModuleLibrary;
class UStaticMesh;
class UDataTable;

/**
 * A single wall module: four stacked sections (Header on top -> Bottom at base), each a static mesh you
 * set (e.g. from your mesh library) in the Blueprint. BBox defines the module's bounding box. Override
 * Generate to set / swap section meshes (e.g. a different Header on the roof floor).
 */
UCLASS(Blueprintable)
class BUILDINGGENERATORRUNTIME_API ABuilding_Module : public AActor
{
	GENERATED_BODY()

public:
	ABuilding_Module();

	/** Box collision = the module's bounding box. Size it in your Blueprint; Width/Height read from it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Module")
	TObjectPtr<UBoxComponent> Root;

	// Section meshes, stacked bottom->top. All attach to Root. Set a mesh per section in your Module BP
	// (e.g. from your mesh library); swap one in Generate (e.g. the Header on the roof floor).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Module|Sections")
	TObjectPtr<UStaticMeshComponent> Bottom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Module|Sections")
	TObjectPtr<UStaticMeshComponent> Main;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Module|Sections")
	TObjectPtr<UStaticMeshComponent> Top;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Module|Sections")
	TObjectPtr<UStaticMeshComponent> Header;

	/** A box you scale and move to define the module's bounding box — Width (run axis) and Height read from
	 *  its scaled extent. Separate from Root so you can fit it to the sections without affecting collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Module")
	TObjectPtr<UBoxComponent> BBox;

	/** Module catalog this module reads in its Blueprint (fetch it, break Categories, pick section BPs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Module")
	TObjectPtr<UBuildingModuleLibrary> ModuleLibrary;

	/** The pattern letter at this position (A/B/D...), set by the floor from the placement's Role. Your
	 *  Generate reads this to pick the Main mesh from the data tables. (Named PatternLetter, not Role,
	 *  because AActor already has a 'Role' member.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Module")
	FName PatternLetter;

	/** The letter this module answers to in a pattern string (e.g. "A" = wall, "D" = door). One character. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Module")
	FString Letter = TEXT("A");

	/** Module width along the run axis (uu). 0 = use the Root box size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Module")
	float Width = 0.f;

	/** Filler module (plain wall): in a pattern its letter expands to fill leftover space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Module")
	bool bIsFiller = false;

	// Floor context, set by the building/floor right after spawning (read in OnPlaced / Generate).
	UPROPERTY(BlueprintReadWrite, Category = "Module")
	int32 FloorIndex = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Module")
	int32 FloorCount = 1;

	/** Per-section "CornerDeformation" flag from the last AssembleSections, indexed Bottom, Main, Top,
	 *  Header. A corner pass reads this to decide which sections bend along the corner spline. */
	UPROPERTY(BlueprintReadOnly, Category = "Module")
	TArray<bool> SectionCornerDeform;

	/** Set the corner-deform flag for one section component (Bottom/Main/Top/Header). Use after you override
	 *  a section's mesh yourself (e.g. a roof Header via Set Static Mesh) so it carries the right flag —
	 *  AssembleSections only fills the flags for the meshes it resolved from the tables. */
	UFUNCTION(BlueprintCallable, Category = "Module")
	void SetSectionCornerDeform(UStaticMeshComponent* Section, bool bDeform);

	/** Spline-mesh copies of the sections we bent around a corner (so a rebuild can clear them). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> CornerSplineMeshes;

	/**
	 * Bend this module's corner-flagged sections around a corner. For each section with SectionCornerDeform
	 * true (and a mesh), it spawns a SplineMeshComponent deforming that mesh from Start to End with the given
	 * tangents (incoming/outgoing wall directions) and hides the flat section. Non-flagged sections are
	 * hidden too (a corner module shows only its deformed pieces). Start/End/tangents are in this module's
	 * local space — spawn the corner module at identity and pass the floor-local corner values from
	 * GetCorners. Forward axis is Y (the run axis), matching PlanSegment's default.
	 */
	UFUNCTION(BlueprintCallable, Category = "Module")
	void BuildCorner(FVector Start, FVector End, FVector StartTangent, FVector EndTangent);

	/**
	 * Spawn ONE spline-mesh at a corner for an explicit mesh — the low-level building block, independent of
	 * AssembleSections. Deforms Mesh from Start to End with the given tangents (add ZOffset to raise it to a
	 * section band; the mesh's own authored Z is kept). Returns the component (tracked for ClearCornerMeshes).
	 * Loop your corners × sections and call this with whatever mesh you want at each.
	 */
	UFUNCTION(BlueprintCallable, Category = "Module")
	USplineMeshComponent* AddCornerMesh(UStaticMesh* Mesh, FVector Start, FVector End,
		FVector StartTangent, FVector EndTangent, float ZOffset = 0.f);

	/** Destroy every spline-mesh made by AddCornerMesh / BuildCorner (call before re-adding on a rebuild). */
	UFUNCTION(BlueprintCallable, Category = "Module")
	void ClearCornerMeshes();

	/** Full size (XYZ) of the Root box = the module's bounding box. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Module")
	FVector GetModuleSize() const;

	/**
	 * Resolve all four sections and apply them in one call — one data table per section (Bottom/Main/Top/
	 * Header). For each, it finds the row matching Role + Thematic (a Section column, if present, is also
	 * matched) and reads its mesh and Size. A section with Size N spans N slots upward (itself + the N-1
	 * above), so those upper sections are cleared. Sections with no matching row (or a null table) keep the
	 * default mesh you set on the component. Call this from your Blueprint Generate as one node.
	 */
	UFUNCTION(BlueprintCallable, Category = "Module")
	void AssembleSections(const UDataTable* BottomTable, const UDataTable* MainTable,
		const UDataTable* TopTable, const UDataTable* HeaderTable, FName RoleLetter, FName Thematic);

	/** Assemble / rebuild the module. Override in your Blueprint to set or swap section meshes (e.g. swap
	 *  the Header on the roof floor) without replacing the whole module. */
	UFUNCTION(BlueprintNativeEvent, CallInEditor, Category = "Module")
	void Generate();
	virtual void Generate_Implementation();

	/** Plain callable that triggers Generate() (callable cross-Blueprint, e.g. from the floor). */
	UFUNCTION(BlueprintCallable, Category = "Module")
	void Build();

	/** Called by the building after placement. Default stores the floor info; override to adapt. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Module")
	void OnPlaced(int32 InFloorIndex, int32 InFloorCount);
	virtual void OnPlaced_Implementation(int32 InFloorIndex, int32 InFloorCount);

private:
	/** The mesh each section component had before AssembleSections first ran (the Blueprint defaults), so a
	 *  re-run can restore a section that no longer matches a row. Indexed Bottom, Main, Top, Header. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> DefaultSectionMeshes;

	UPROPERTY(Transient)
	bool bSectionDefaultsCached = false;

	/** Capture the current section meshes as the defaults once (before we start swapping them). */
	void CacheDefaultSectionMeshes();
};
