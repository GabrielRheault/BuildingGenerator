#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BuildingModuleLibrary.generated.h"

class ABuilding_Module;
class UBuildingThematics;

/** A named group of module Blueprints (e.g. "Wall", "Door", "Garage Door"). Break this in Blueprint to
 *  get its Name + Modules. */
USTRUCT(BlueprintType)
struct FBuildingModuleCategory
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modules")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modules")
	TArray<TSubclassOf<ABuilding_Module>> Modules;
};

/**
 * Catalog of module Blueprints for one thematic, grouped into named categories. Each library is its own
 * thematic (set Thematic once). Modules resolve by their own Letter (first match wins).
 */
UCLASS(BlueprintType)
class BUILDINGGENERATORRUNTIME_API UBuildingModuleLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The thematics list (a DA_Thematics asset) that drives the Thematic dropdown below. Point all your
	 *  libraries at the SAME asset so their thematic names stay consistent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modules")
	TObjectPtr<UBuildingThematics> Thematics;

	/** This whole library's thematic (dropdown of the names in the Thematics asset). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modules", meta = (GetOptions = "GetThematicNames"))
	FName Thematic;

	/** Module Blueprints grouped into named categories. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modules")
	TArray<FBuildingModuleCategory> Categories;

	/** Option list for the Thematic dropdown: "None" + the names in the Thematics asset. */
	UFUNCTION()
	TArray<FName> GetThematicNames() const;

	/** Every module class across all categories (category then list order). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Modules")
	TArray<TSubclassOf<ABuilding_Module>> GetAllModules() const;

	/** First module whose Letter matches (case-insensitive), or null. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Modules")
	TSubclassOf<ABuilding_Module> GetModule(const FString& Letter) const;
};
