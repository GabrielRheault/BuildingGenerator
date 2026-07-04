#include "BuildingSplineDrawMode.h"
#include "BuildingGeneratorBase.h"
#include "BuildingSpline.h"
#include "BuildingGeneratorSettings.h"

#include "Editor.h"
#include "EditorViewportClient.h"   // FViewportClick
#include "EditorModeManager.h"      // FEditorModeTools::DeactivateMode
#include "Engine/World.h"
#include "Components/SplineComponent.h"
#include "SceneManagement.h"        // FPrimitiveDrawInterface, SDPG_

const FEditorModeID FBuildingSplineDrawMode::EM_BuildingSplineDraw(TEXT("EM_BuildingSplineDraw"));

void FBuildingSplineDrawMode::Enter()
{
	FEdMode::Enter();
	Points.Reset();
	Target.Reset();

	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return;
	}

	const UBuildingGeneratorSettings* S = GetDefault<UBuildingGeneratorSettings>();
	UClass* Cls = S->BuildingClass.IsNull() ? nullptr : S->BuildingClass.LoadSynchronous();
	if (!Cls)
	{
		Cls = ABuildingSpline::StaticClass();
		UE_LOG(LogTemp, Warning, TEXT("[BuildingGenerator] no Building Class set; drawing onto the C++ base (generates nothing)."));
	}

	if (ABuildingGeneratorBase* Building = World->SpawnActor<ABuildingGeneratorBase>(Cls, FVector::ZeroVector, FRotator::ZeroRotator))
	{
		if (Building->Spline)
		{
			Building->Spline->ClearSplinePoints(true);
		}
		Target = Building;
		if (GEditor)
		{
			GEditor->SelectNone(/*bNoteSelectionChange=*/false, /*bDeselectBSPSurfs=*/true, /*bWarnAboutManyActors=*/false);
			GEditor->SelectActor(Building, /*bSelected=*/true, /*bNotify=*/true);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[BuildingGenerator] draw mode: left-click to add points, Enter to finish, Esc to cancel, Backspace to undo."));
}

void FBuildingSplineDrawMode::Exit()
{
	// If the mode is exited some other way (e.g. switching modes) with a half-drawn actor, drop it.
	if (Target.IsValid() && Points.Num() < 2)
	{
		if (UWorld* World = Target->GetWorld())
		{
			World->EditorDestroyActor(Target.Get(), /*bShouldModifyLevel=*/true);
		}
	}
	Target.Reset();
	Points.Reset();
	FEdMode::Exit();
}

bool FBuildingSplineDrawMode::HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* /*HitProxy*/, const FViewportClick& Click)
{
	if (Click.GetKey() != EKeys::LeftMouseButton)
	{
		return false;
	}
	FVector Loc;
	if (TraceWorld(Click.GetOrigin(), Click.GetDirection(), Loc))
	{
		// Keep the footprint level: the first click sets the height, every later point snaps to that Z so
		// uneven ground doesn't tilt the walls.
		if (Points.Num() > 0)
		{
			Loc.Z = Points[0].Z;
		}
		Points.Add(Loc);
		if (ABuildingGeneratorBase* B = Target.Get())
		{
			if (B->Spline)
			{
				B->Spline->AddSplinePoint(Loc, ESplineCoordinateSpace::World, /*bUpdateSpline=*/true);
				// Straight walls: force the new point to Linear (no curve tangents).
				const int32 NewIndex = B->Spline->GetNumberOfSplinePoints() - 1;
				B->Spline->SetSplinePointType(NewIndex, ESplinePointType::Linear, /*bUpdateSpline=*/true);
			}
		}
		if (InViewportClient)
		{
			InViewportClient->Invalidate();
		}
	}
	return true; // consume the click so it doesn't select/deselect actors
}

bool FBuildingSplineDrawMode::InputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key, EInputEvent Event)
{
	if (Event == IE_Pressed)
	{
		if (Key == EKeys::Enter)
		{
			Finish(/*bCommit=*/true);
			return true;
		}
		if (Key == EKeys::Escape)
		{
			Finish(/*bCommit=*/false);
			return true;
		}
		if (Key == EKeys::BackSpace && Points.Num() > 0)
		{
			Points.Pop();
			if (ABuildingGeneratorBase* B = Target.Get())
			{
				const int32 N = B->Spline ? B->Spline->GetNumberOfSplinePoints() : 0;
				if (N > 0)
				{
					B->Spline->RemoveSplinePoint(N - 1, /*bUpdateSpline=*/true);
				}
			}
			if (ViewportClient)
			{
				ViewportClient->Invalidate();
			}
			return true;
		}
	}
	return FEdMode::InputKey(ViewportClient, Viewport, Key, Event);
}

void FBuildingSplineDrawMode::Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI)
{
	FEdMode::Render(View, Viewport, PDI);
	const FLinearColor Col = FLinearColor::Yellow;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		PDI->DrawPoint(Points[i], Col, 12.f, SDPG_Foreground);
		if (i > 0)
		{
			PDI->DrawLine(Points[i - 1], Points[i], Col, SDPG_Foreground, 2.f);
		}
	}
}

void FBuildingSplineDrawMode::Finish(bool bCommit)
{
	if (ABuildingGeneratorBase* B = Target.Get())
	{
		if (!bCommit || Points.Num() < 2)
		{
			if (UWorld* World = B->GetWorld())
			{
				World->EditorDestroyActor(B, /*bShouldModifyLevel=*/true);
			}
		}
		else
		{
			if (B->Spline)
			{
				B->Spline->SetClosedLoop(true, /*bUpdateSpline=*/false); // closed building footprint
				B->Spline->UpdateSpline();
			}
			B->CenterPivotXY(); // pivot at the footprint center (before any floors exist)
			B->Generate();      // build along the finished spline
		}
	}
	Target.Reset();
	Points.Reset();

	if (FEditorModeTools* Manager = GetModeManager())
	{
		Manager->DeactivateMode(EM_BuildingSplineDraw);
	}
}

bool FBuildingSplineDrawMode::TraceWorld(const FVector& Origin, const FVector& Dir, FVector& OutLocation) const
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return false;
	}
	const FVector End = Origin + Dir * 1.0e7;
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("BuildingSplineDraw")), /*bTraceComplex=*/true);
	if (World->LineTraceSingleByChannel(Hit, Origin, End, ECC_Visibility, Params))
	{
		OutLocation = Hit.ImpactPoint;
		return true;
	}
	// Fall back to the Z=0 ground plane.
	if (!FMath::IsNearlyZero(Dir.Z))
	{
		const double T = -Origin.Z / Dir.Z;
		if (T > 0.0)
		{
			OutLocation = Origin + Dir * T;
			return true;
		}
	}
	return false;
}
