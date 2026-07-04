#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BuildingThematics.generated.h"

/**
 * The editable list of thematic names. Create one of these (e.g. DA_Thematics), type your thematics in,
 * and point your libraries at it — their Thematic fields become a dropdown of these names, so the strings
 * always match. Add a thematic just by editing this asset (no rebuild).
 */
UCLASS(BlueprintType)
class BUILDINGGENERATORRUNTIME_API UBuildingThematics : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Your thematic names (e.g. "Brick", "Luxury", "Industrial"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thematics")
	TArray<FName> Thematics;
};
