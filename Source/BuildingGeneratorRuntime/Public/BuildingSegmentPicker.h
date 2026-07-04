#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "BuildingSegmentPicker.generated.h"

/**
 * Marker component whose only job is to give the editor a place to hang the segment-picking visualizer
 * (which draws a clickable marker per spline segment). Has no runtime behaviour. Lives on ABuilding_Floor.
 */
UCLASS(ClassGroup = (BuildingGenerator), meta = (BlueprintSpawnableComponent))
class BUILDINGGENERATORRUNTIME_API UBuildingSegmentPicker : public USceneComponent
{
	GENERATED_BODY()
};
