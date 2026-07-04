#pragma once

#include "CoreMinimal.h"
#include "BuildingGeneratorBase.h"
#include "Building_Roof.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

/**
 * A roof cap: triangulates its (closed) spline outline into a single flat surface to close the top of a
 * building. Shape its spline like a floor, then Generate to fill it. Concave footprints are handled
 * (ear-clipping). Drive it like the floor/building (panel Generate or its own Generate button).
 */
UCLASS(Blueprintable)
class BUILDINGGENERATORRUNTIME_API ABuilding_Roof : public ABuildingGeneratorBase
{
	GENERATED_BODY()

public:
	ABuilding_Roof();

	/** The generated flat cap. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UProceduralMeshComponent> CapMesh;

	/** Material applied to the cap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	TObjectPtr<UMaterialInterface> Material;

	/** Flip the cap's facing if it renders upside-down (back-face culled when viewed from above). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	bool bFlipFacing = false;

	/** Triangulate the spline outline and (re)build the flat cap mesh. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void BuildCap();

	/** Build the flat cap directly from pre-triangulated geometry (verts + triangle indices), bypassing the
	 *  spline. Used for setback caps whose exposed shape (with holes) is computed by a polygon difference. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void BuildCapFromTriangles(const TArray<FVector>& Verts, const TArray<int32>& Tris);

	// Generate builds the cap by default (override in Blueprint if you want).
	virtual void Generate_Implementation() override;
};
