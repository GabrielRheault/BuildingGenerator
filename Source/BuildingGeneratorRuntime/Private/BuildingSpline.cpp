#include "BuildingSpline.h"
#include "Building_Floor.h"
#include "Building_Roof.h"
#include "BuildingTemplate.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"

#include "Curve/GeneralPolygon2.h"
#include "Curve/PolygonIntersectionUtils.h"
#include "ConstrainedDelaunay2.h"

namespace
{
	using namespace UE::Geometry;

	/** Build a CCW general polygon from a floor's XY points (reversed if the input winds clockwise). */
	FGeneralPolygon2d MakeCCWPolygon(const TArray<FVector>& Pts)
	{
		const int32 N = Pts.Num();
		double A2 = 0.0;
		for (int32 i = 0; i < N; ++i)
		{
			const FVector& a = Pts[i];
			const FVector& b = Pts[(i + 1) % N];
			A2 += a.X * b.Y - b.X * a.Y;
		}
		FPolygon2d Outer;
		if (A2 >= 0.0)
		{
			for (const FVector& P : Pts) { Outer.AppendVertex(FVector2d(P.X, P.Y)); }
		}
		else
		{
			for (int32 i = N - 1; i >= 0; --i) { Outer.AppendVertex(FVector2d(Pts[i].X, Pts[i].Y)); }
		}
		return FGeneralPolygon2d(Outer);
	}

	/** Exposed area (Lower − Upper) triangulated into a flat cap (verts at local Z=0). False if nothing is
	 *  exposed (shapes match, or Upper covers Lower). Holes (Upper fully inside) are preserved. */
	bool ComputeSetbackGeometry(const TArray<FVector>& LowerPts, const TArray<FVector>& UpperPts,
		TArray<FVector>& OutVerts, TArray<int32>& OutTris)
	{
		if (LowerPts.Num() < 3)
		{
			return false;
		}
		TArray<FGeneralPolygon2d> Pos; Pos.Add(MakeCCWPolygon(LowerPts));
		TArray<FGeneralPolygon2d> Neg;
		if (UpperPts.Num() >= 3) { Neg.Add(MakeCCWPolygon(UpperPts)); }

		TArray<FGeneralPolygon2d> Result;
		if (Neg.Num() == 0)
		{
			Result = Pos; // no floor above → the whole floor is exposed
		}
		else if (!PolygonsDifference(Pos, Neg, Result))
		{
			return false;
		}

		for (const FGeneralPolygon2d& GP : Result)
		{
			TArray<FVector2d> V2;
			const TArray<FIndex3i> Tris = ConstrainedDelaunayTriangulateWithVertices<double>(GP, V2);
			const int32 Base = OutVerts.Num();
			OutVerts.Reserve(OutVerts.Num() + V2.Num());
			for (const FVector2d& V : V2) { OutVerts.Add(FVector(V.X, V.Y, 0.0)); }
			OutTris.Reserve(OutTris.Num() + Tris.Num() * 3);
			for (const FIndex3i& T : Tris) { OutTris.Add(Base + T.A); OutTris.Add(Base + T.B); OutTris.Add(Base + T.C); }
		}
		return OutTris.Num() > 0;
	}
}

#if WITH_EDITOR
void ABuildingSpline::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);

	// When a new Floors element is added (the + button), seed it from DefaultFloor instead of leaving it blank.
	if (PropertyChangedEvent.ChangeType == EPropertyChangeType::ArrayAdd
		&& PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(ABuildingSpline, Floors))
	{
		const int32 Index = PropertyChangedEvent.GetArrayIndex(TEXT("Floors"));
		if (Floors.IsValidIndex(Index))
		{
			Floors[Index] = DefaultFloor;
		}
	}
}
#endif

void ABuildingSpline::ClearFloors()
{
	for (ABuilding_Floor* F : SpawnedFloors)
	{
		if (IsValid(F))
		{
			F->Destroy();
		}
	}
	SpawnedFloors.Reset();

	for (ABuilding_Roof* R : SpawnedRoofs)
	{
		if (IsValid(R))
		{
			R->Destroy();
		}
	}
	SpawnedRoofs.Reset();
}

void ABuildingSpline::SaveFloorShapes()
{
	// Keep one shape slot per spawned floor (index-matched to Floors / spawn order).
	if (FloorShapes.Num() < SpawnedFloors.Num())
	{
		FloorShapes.SetNum(SpawnedFloors.Num());
	}
	for (int32 i = 0; i < SpawnedFloors.Num(); ++i)
	{
		if (IsValid(SpawnedFloors[i]))
		{
			FloorShapes[i].Points = SpawnedFloors[i]->GetShapePoints();
		}
	}
}

void ABuildingSpline::ApplyFloorShape(int32 FloorIndex, ABuilding_Floor* Floor)
{
	if (!Floor)
	{
		return;
	}
	if (FloorShapes.IsValidIndex(FloorIndex) && FloorShapes[FloorIndex].Points.Num() > 0)
	{
		Floor->ApplyShape(FloorShapes[FloorIndex].Points); // restore stored shape
	}
	else
	{
		Floor->CopyShapeFrom(Spline); // first time / no stored shape: use the building footprint
	}
}

ABuilding_Floor* ABuildingSpline::SpawnFloor(TSubclassOf<ABuilding_Floor> FloorClass, FTransform RelativeTransform)
{
	if (!FloorClass)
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
	ABuilding_Floor* Floor = World->SpawnActor<ABuilding_Floor>(FloorClass, FTransform::Identity, Params);
	if (Floor)
	{
		Floor->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Floor->SetActorRelativeTransform(RelativeTransform);
		Floor->FloorIndex = SpawnedFloors.Num(); // index into Floors (spawn order)

		// Restore the persisted per-segment pattern overrides onto the fresh floor, so a regenerate keeps
		// the segments you edited with the click-a-segment tool (which writes them to Floors[i]).
		if (Floors.IsValidIndex(Floor->FloorIndex))
		{
			Floor->SegmentPatterns = Floors[Floor->FloorIndex].SegmentPatterns;
		}
#if WITH_EDITOR
		// Stable, index-based label so a regenerate keeps the same names. Floor 0 = ground (RDC); the roof
		// is labelled separately in SpawnRoof.
		Floor->SetActorLabel(Floor->FloorIndex == 0
			? FString(TEXT("BP_RDC"))
			: FString::Printf(TEXT("BP_Floor_%d"), Floor->FloorIndex));
#endif
		SpawnedFloors.Add(Floor);
	}
	return Floor;
}

ABuilding_Roof* ABuildingSpline::SpawnRoof(TSubclassOf<ABuilding_Roof> RoofClass, FTransform RelativeTransform)
{
	if (!RoofClass)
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
	ABuilding_Roof* Roof = World->SpawnActor<ABuilding_Roof>(RoofClass, FTransform::Identity, Params);
	if (Roof)
	{
		Roof->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Roof->SetActorRelativeTransform(RelativeTransform);

		// Match the roof outline to the TOP floor's actual footprint (floors can be reshaped individually),
		// falling back to the building's base footprint if no floors were spawned.
		if (SpawnedFloors.Num() > 0 && SpawnedFloors.Last() && SpawnedFloors.Last()->Spline)
		{
			Roof->CopyShapeFrom(SpawnedFloors.Last()->Spline);
		}
		else if (Spline)
		{
			Roof->CopyShapeFrom(Spline);
		}
#if WITH_EDITOR
		Roof->SetActorLabel(FString(TEXT("BP_Roof")));
#endif
		SpawnedRoofs.Add(Roof);
	}
	return Roof;
}

void ABuildingSpline::ApplyTemplate(const UBuildingTemplate* Template)
{
	if (!Template)
	{
		return;
	}
	const int32 N = Floors.Num();
	for (int32 i = 0; i < N; ++i)
	{
		Floors[i].Theme = Template->Thematic;
		if (i == 0)
		{
			Floors[i].Pattern = Template->GroundPattern; // ground floor (RDC)
		}
		else if (i == N - 1)
		{
			Floors[i].Pattern = Template->TopPattern;    // last floor wins over "middle"
		}
		else
		{
			Floors[i].Pattern = Template->MiddlePattern; // in-between floors
		}
	}
	Modify();
}

void ABuildingSpline::SaveToTemplate(UBuildingTemplate* Template) const
{
	if (!Template || Floors.Num() == 0)
	{
		return;
	}
	const int32 N = Floors.Num();
	Template->Thematic = Floors[0].Theme;
	Template->GroundPattern = Floors[0].Pattern;
	Template->TopPattern = Floors[N - 1].Pattern;
	if (N > 2)
	{
		Template->MiddlePattern = Floors[1].Pattern; // first in-between floor
	}
	Template->Modify();
}

void ABuildingSpline::SpawnSetbackRoofs(TSubclassOf<ABuilding_Roof> RoofClass)
{
	if (!RoofClass)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (int32 i = 0; i + 1 < SpawnedFloors.Num(); ++i)
	{
		ABuilding_Floor* Lower = SpawnedFloors[i];
		ABuilding_Floor* Upper = SpawnedFloors[i + 1];
		if (!IsValid(Lower) || !IsValid(Upper))
		{
			continue;
		}

		TArray<FVector> Verts;
		TArray<int32> Tris;
		if (!ComputeSetbackGeometry(Lower->GetShapePoints(), Upper->GetShapePoints(), Verts, Tris))
		{
			continue; // shapes match or the floor above is bigger → nothing exposed
		}

		FActorSpawnParameters Params;
		Params.Owner = this;
		ABuilding_Roof* Cap = World->SpawnActor<ABuilding_Roof>(RoofClass, FTransform::Identity, Params);
		if (!Cap)
		{
			continue;
		}
		// Sit on the lower floor's ceiling, as a child so it moves with that floor.
		Cap->AttachToComponent(Lower->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		Cap->SetActorRelativeLocation(FVector(0.0, 0.0, Lower->GetFloorHeight()));
		Cap->BuildCapFromTriangles(Verts, Tris);
#if WITH_EDITOR
		Cap->SetActorLabel(FString::Printf(TEXT("BP_SetbackRoof_%d"), i));
#endif
		SpawnedRoofs.Add(Cap); // tracked so ClearFloors removes it on the next Generate
	}
}
