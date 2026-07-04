#include "BuildingSegmentVisualizer.h"
#include "BuildingSegmentPicker.h"
#include "Building_Floor.h"
#include "BuildingSpline.h"
#include "Components/SplineComponent.h"
#include "SceneManagement.h" // FPrimitiveDrawInterface, SDPG_, HComponentVisProxy via ComponentVisualizer

/** Hit proxy for one segment marker. Stores the segment index; the component comes from HComponentVisProxy. */
struct HBuildingSegmentProxy : public HComponentVisProxy
{
	DECLARE_HIT_PROXY();
	int32 SegmentIndex;
	HBuildingSegmentProxy(const UActorComponent* InComponent, int32 InSegment)
		: HComponentVisProxy(InComponent, HPP_Wireframe)
		, SegmentIndex(InSegment)
	{}
};
IMPLEMENT_HIT_PROXY(HBuildingSegmentProxy, HComponentVisProxy);

namespace BuildingSegmentSelection
{
	TWeakObjectPtr<ABuilding_Floor> SelectedFloor;
	int32 SelectedSegment = INDEX_NONE;

	bool IsValid()
	{
		return SelectedFloor.IsValid() && SelectedSegment >= 0;
	}

	FString GetPattern()
	{
		const ABuilding_Floor* F = SelectedFloor.Get();
		if (F && F->SegmentPatterns.IsValidIndex(SelectedSegment))
		{
			return F->SegmentPatterns[SelectedSegment];
		}
		return FString();
	}

	void SetPattern(const FString& Pattern)
	{
		ABuilding_Floor* F = SelectedFloor.Get();
		if (!F || SelectedSegment < 0)
		{
			return;
		}
		if (F->SegmentPatterns.Num() <= SelectedSegment) { F->SegmentPatterns.SetNum(SelectedSegment + 1); }
		F->SegmentPatterns[SelectedSegment] = Pattern;

		// Persist on the building (so it survives a regenerate that respawns the floor).
		if (ABuildingSpline* B = Cast<ABuildingSpline>(F->GetOwner()))
		{
			if (B->Floors.IsValidIndex(F->FloorIndex))
			{
				TArray<FString>& SP = B->Floors[F->FloorIndex].SegmentPatterns;
				if (SP.Num() <= SelectedSegment) { SP.SetNum(SelectedSegment + 1); }
				SP[SelectedSegment] = Pattern;
				B->Modify();
			}
		}
		F->Build(); // live rebuild of just this floor
	}

	FString Describe()
	{
		const ABuilding_Floor* F = SelectedFloor.Get();
		if (!F) { return TEXT("(no segment selected)"); }
		return FString::Printf(TEXT("Floor %d — segment %d"), F->FloorIndex, SelectedSegment);
	}
}

void FBuildingSegmentVisualizer::DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI)
{
	const UBuildingSegmentPicker* Picker = Cast<UBuildingSegmentPicker>(Component);
	if (!Picker)
	{
		return;
	}
	ABuilding_Floor* Floor = Cast<ABuilding_Floor>(Picker->GetOwner());
	if (!Floor || !Floor->Spline)
	{
		return;
	}
	USplineComponent* S = Floor->Spline;
	const int32 N = S->GetNumberOfSplinePoints();
	if (N < 2)
	{
		return;
	}
	const int32 Count = S->IsClosedLoop() ? N : N - 1;
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector A = S->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::World);
		const FVector B = S->GetLocationAtSplinePoint((i + 1) % N, ESplineCoordinateSpace::World);
		const FVector Mid = (A + B) * 0.5;
		const bool bSel = (BuildingSegmentSelection::SelectedFloor.Get() == Floor && BuildingSegmentSelection::SelectedSegment == i);

		PDI->SetHitProxy(new HBuildingSegmentProxy(Picker, i));
		PDI->DrawPoint(Mid, bSel ? FLinearColor::Yellow : FLinearColor(0.2f, 0.8f, 1.0f), 20.0f, SDPG_Foreground);
		PDI->SetHitProxy(nullptr);
	}
}

bool FBuildingSegmentVisualizer::VisProxyHandleClick(FEditorViewportClient* InViewportClient, HComponentVisProxy* VisProxy, const FViewportClick& Click)
{
	if (VisProxy && VisProxy->IsA(HBuildingSegmentProxy::StaticGetType()))
	{
		HBuildingSegmentProxy* Proxy = static_cast<HBuildingSegmentProxy*>(VisProxy);
		if (const UBuildingSegmentPicker* Picker = Cast<UBuildingSegmentPicker>(Proxy->Component.Get()))
		{
			BuildingSegmentSelection::SelectedFloor = Cast<ABuilding_Floor>(Picker->GetOwner());
			BuildingSegmentSelection::SelectedSegment = Proxy->SegmentIndex;
			return true;
		}
	}
	return false;
}
