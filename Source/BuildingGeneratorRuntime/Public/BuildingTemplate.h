#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BuildingTemplate.generated.h"

/**
 * A reusable building "style": the thematic (+ optional variant) and the pattern for the ground floor
 * (RDC, index 0), the in-between floors, and the top floor (last index). Save a building you like into one,
 * then apply it to any other building to stamp the same look regardless of its shape or floor count.
 * Top wins over Middle when a floor is both (e.g. a 2-floor building: ground + top, no middle).
 */
UCLASS(BlueprintType)
class BUILDINGGENERATORRUNTIME_API UBuildingTemplate : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Thematic applied to every floor (maps to your materials / meshes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Template")
	FName Thematic;

	/** Thematic variant, if any (blank = none). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Template")
	FString ThematicVariante;

	/** Pattern for the ground floor (RDC, index 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Template")
	FString GroundPattern;

	/** Pattern for the in-between floors (not first, not last). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Template")
	FString MiddlePattern;

	/** Pattern for the top floor (last index). Takes priority over MiddlePattern when a floor is both. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Template")
	FString TopPattern;
};
