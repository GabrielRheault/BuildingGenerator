#include "BuildingGeneratorBase.h"
#include "Components/SplineComponent.h"

ABuildingGeneratorBase::ABuildingGeneratorBase()
{
	PrimaryActorTick.bCanEverTick = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;

	// Footprints are closed loops; the draw tool also forces points to Linear (straight walls).
	Spline->SetClosedLoop(true);
}

void ABuildingGeneratorBase::Generate_Implementation()
{
	// Default (used only if the Blueprint doesn't override Generate): re-run the Construction Script.
	RerunConstructionScripts();
}

void ABuildingGeneratorBase::Build()
{
	Generate();
}

void ABuildingGeneratorBase::CopyShapeFrom(USplineComponent* Source)
{
	if (!Source || !Spline)
	{
		return;
	}
	Spline->ClearSplinePoints(/*bUpdateSpline=*/false);
	const int32 Num = Source->GetNumberOfSplinePoints();
	for (int32 i = 0; i < Num; ++i)
	{
		const FVector Loc = Source->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		Spline->AddSplinePoint(Loc, ESplineCoordinateSpace::Local, /*bUpdateSpline=*/false);
		Spline->SetSplinePointType(i, Source->GetSplinePointType(i), /*bUpdateSpline=*/false);
	}
	Spline->SetClosedLoop(Source->IsClosedLoop(), /*bUpdateSpline=*/false);
	Spline->UpdateSpline();
}

void ABuildingGeneratorBase::ApplyShape(const TArray<FVector>& InPoints)
{
	if (!Spline || InPoints.Num() == 0)
	{
		return;
	}
	Spline->ClearSplinePoints(/*bUpdateSpline=*/false);
	for (int32 i = 0; i < InPoints.Num(); ++i)
	{
		Spline->AddSplinePoint(InPoints[i], ESplineCoordinateSpace::Local, /*bUpdateSpline=*/false);
		Spline->SetSplinePointType(i, ESplinePointType::Linear, /*bUpdateSpline=*/false);
	}
	Spline->SetClosedLoop(true, /*bUpdateSpline=*/false);
	Spline->UpdateSpline();
}

TArray<FVector> ABuildingGeneratorBase::GetShapePoints() const
{
	TArray<FVector> Out;
	if (Spline)
	{
		const int32 N = Spline->GetNumberOfSplinePoints();
		for (int32 i = 0; i < N; ++i)
		{
			Out.Add(Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local));
		}
	}
	return Out;
}

void ABuildingGeneratorBase::CenterPivotXY()
{
	if (!Spline)
	{
		return;
	}
	const int32 N = Spline->GetNumberOfSplinePoints();
	if (N == 0)
	{
		return;
	}

	// XY bounding-box center of the spline points (local space).
	FVector2D Min(TNumericLimits<double>::Max(), TNumericLimits<double>::Max());
	FVector2D Max(TNumericLimits<double>::Lowest(), TNumericLimits<double>::Lowest());
	for (int32 i = 0; i < N; ++i)
	{
		const FVector P = Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		Min.X = FMath::Min(Min.X, P.X); Min.Y = FMath::Min(Min.Y, P.Y);
		Max.X = FMath::Max(Max.X, P.X); Max.Y = FMath::Max(Max.Y, P.Y);
	}
	const FVector Offset((Min.X + Max.X) * 0.5, (Min.Y + Max.Y) * 0.5, 0.0); // XY only, base Z unchanged
	if (Offset.IsNearlyZero())
	{
		return;
	}

	// Re-center the footprint on the local origin...
	for (int32 i = 0; i < N; ++i)
	{
		const FVector P = Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		Spline->SetLocationAtSplinePoint(i, P - Offset, ESplineCoordinateSpace::Local, /*bUpdateSpline=*/false);
	}
	Spline->UpdateSpline();

	// ...and move the actor by the same amount so the geometry stays put in the world.
	SetActorLocation(GetActorLocation() + GetActorTransform().TransformVector(Offset));
}
