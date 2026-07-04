#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BuildingSpline.h"
#include "BuildingGeneratorSettings.generated.h"

/**
 * Settings for the Building Generator (Project Settings -> Yes Chef -> Building Generator).
 */
UCLASS(config = EditorPerProjectUserSettings, defaultconfig, meta = (DisplayName = "Building Generator"))
class UBuildingGeneratorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Yes Chef"); }

	/** Building class the spline tool spawns -- your Blueprint derived from ABuildingSpline (e.g. BP_Building).
	 *  You draw its footprint; its Generate then spawns the floors. Defaults to the C++ base (which generates
	 *  nothing) until you point it at your building Blueprint. */
	UPROPERTY(EditAnywhere, config, Category = "Building Generator", meta = (MetaClass = "/Script/BuildingGeneratorRuntime.BuildingSpline"))
	TSoftClassPtr<ABuildingSpline> BuildingClass;
};
