#include "Building_Floor.h"
#include "Building_Module.h"
#include "Building_Corner.h"
#include "BuildingModuleLibrary.h"
#include "BuildingSegmentPicker.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"

namespace
{
	/** A module's height = the Z size of its Root box. */
	double ModuleHeight(const ABuilding_Module* CDO)
	{
		return CDO ? CDO->GetModuleSize().Z : 0.0;
	}
}

ABuilding_Floor::ABuilding_Floor()
{
	SegmentPicker = CreateDefaultSubobject<UBuildingSegmentPicker>(TEXT("SegmentPicker"));
	SegmentPicker->SetupAttachment(RootComponent); // RootComponent is the Spline (base ctor)
}

void ABuilding_Floor::ClearModules()
{
	for (AActor* A : SpawnedModules)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	SpawnedModules.Reset();
}

void ABuilding_Floor::Destroyed()
{
	ClearModules(); // take our module actors with us (ClearFloors destroys floors, not their modules)
	Super::Destroyed();
}

FString ABuilding_Floor::GetSegmentPattern(int32 SegmentIndex) const
{
	if (SegmentPatterns.IsValidIndex(SegmentIndex) && !SegmentPatterns[SegmentIndex].IsEmpty())
	{
		return SegmentPatterns[SegmentIndex];
	}
	return Pattern;
}

bool ABuilding_Floor::IsFootprintClockwise() const
{
	if (!Spline)
	{
		return false;
	}
	const int32 N = Spline->GetNumberOfSplinePoints();
	if (N < 3)
	{
		return false;
	}
	// Shoelace signed area in local XY. Positive = CCW, negative = CW (standard math axes).
	double Area2 = 0.0;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector A = Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		const FVector B = Spline->GetLocationAtSplinePoint((i + 1) % N, ESplineCoordinateSpace::Local);
		Area2 += (A.X * B.Y - B.X * A.Y);
	}
	return Area2 < 0.0;
}

TArray<FBuildingCorner> ABuilding_Floor::GetCorners(float HalfWidth, float TangentScale, float AngleThresholdDeg) const
{
	TArray<FBuildingCorner> Out;
	if (!Spline)
	{
		return Out;
	}
	const int32 N = Spline->GetNumberOfSplinePoints();
	if (N < 3)
	{
		return Out;
	}
	const bool bClosed = Spline->IsClosedLoop();
	const float CosThresh = FMath::Cos(FMath::DegreesToRadians(AngleThresholdDeg));

	for (int32 i = 0; i < N; ++i)
	{
		if (!bClosed && (i == 0 || i == N - 1)) { continue; } // open spline: endpoints aren't corners

		const int32 Prev = (i - 1 + N) % N;
		const int32 Next = (i + 1) % N;
		const FVector P = Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		const FVector A = Spline->GetLocationAtSplinePoint(Prev, ESplineCoordinateSpace::Local);
		const FVector B = Spline->GetLocationAtSplinePoint(Next, ESplineCoordinateSpace::Local);

		FVector InDir = P - A;  InDir.Z = 0.0;
		FVector OutDir = B - P; OutDir.Z = 0.0;
		if (!InDir.Normalize() || !OutDir.Normalize()) { continue; }
		if (FVector::DotProduct(InDir, OutDir) >= CosThresh) { continue; } // straight enough → not a corner

		FBuildingCorner C;
		C.Start = P - InDir * HalfWidth;
		C.End = P + OutDir * HalfWidth;
		C.StartTangent = InDir * (HalfWidth * 2.0f * TangentScale);
		C.EndTangent = OutDir * (HalfWidth * 2.0f * TangentScale);
		Out.Add(C);
	}
	return Out;
}

ABuilding_Module* ABuilding_Floor::SpawnModule(TSubclassOf<ABuilding_Module> ModuleClass, FTransform RelativeTransform)
{
	if (!ModuleClass)
	{
		return nullptr;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	ABuilding_Module* Module = World->SpawnActor<ABuilding_Module>(ModuleClass, FTransform::Identity, Params);
	if (Module)
	{
		Module->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Module->SetActorRelativeTransform(RelativeTransform);
		SpawnedModules.Add(Module);
	}
	return Module;
}

ABuilding_Corner* ABuilding_Floor::SpawnCorner(TSubclassOf<ABuilding_Corner> CornerClass, FVector Start, FVector End,
	FVector StartTangent, FVector EndTangent)
{
	if (!CornerClass)
	{
		return nullptr;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	ABuilding_Corner* Corner = World->SpawnActor<ABuilding_Corner>(CornerClass, FTransform::Identity, Params);
	if (Corner)
	{
		// Identity relative transform: the corner spline data is in the floor's local space.
		Corner->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Corner->SetActorRelativeTransform(FTransform::Identity);
		Corner->SetCornerData(Start, End, StartTangent, EndTangent);
		SpawnedModules.Add(Corner); // tracked so ClearModules removes it
	}
	return Corner;
}

float ABuilding_Floor::GetFloorHeight() const
{
	double Tallest = 0.0;

	// Height = the tallest spawned module's BBox (the box you scale/move), via GetModuleSize.
	for (const AActor* A : SpawnedModules)
	{
		if (const ABuilding_Module* M = Cast<ABuilding_Module>(A))
		{
			Tallest = FMath::Max(Tallest, static_cast<double>(M->GetModuleSize().Z));
		}
	}

	// Fallback (nothing spawned yet): measure the library modules' BBox.
	if (Tallest <= 0.0 && ModuleLibrary)
	{
		for (const TSubclassOf<ABuilding_Module>& Cls : ModuleLibrary->GetAllModules())
		{
			if (!Cls) { continue; }
			Tallest = FMath::Max(Tallest, ModuleHeight(Cls.GetDefaultObject()));
		}
	}

	return static_cast<float>(Tallest);
}

// CopyShapeFrom / ApplyShape / GetShapePoints are implemented on ABuildingGeneratorBase.
