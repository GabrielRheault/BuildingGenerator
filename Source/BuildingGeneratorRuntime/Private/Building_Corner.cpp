#include "Building_Corner.h"
#include "BuildingGeneratorLibrary.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"

void ABuilding_Corner::SetCornerData(FVector Start, FVector End, FVector StartTangent, FVector EndTangent)
{
	CornerStart = Start;
	CornerEnd = End;
	CornerStartTangent = StartTangent;
	CornerEndTangent = EndTangent;
}

void ABuilding_Corner::AssembleCorner(const UDataTable* CornerTable, USceneComponent* SectionRoot, FName RoleLetter, FName Thematic)
{
	ClearCornerMeshes();
	if (!SectionRoot)
	{
		return;
	}

	TArray<USceneComponent*> ChildComps;
	SectionRoot->GetChildrenComponents(/*bIncludeAllDescendants=*/false, ChildComps);

	for (USceneComponent* Child : ChildComps)
	{
		// Only static-mesh children are sections; this skips the BBox (a UBoxComponent) and anything else.
		if (!Cast<UStaticMeshComponent>(Child))
		{
			continue;
		}

		const FName SectionName(*Child->GetName());                          // "Bottom"/"Main"/"Top"/"Header"
		const float ZOffset = static_cast<float>(Child->GetRelativeLocation().Z); // the band offset

		UStaticMesh* Mesh = nullptr;
		int32 Size = 1;
		bool bDeform = false;
		if (UBuildingGeneratorLibrary::FindSection(CornerTable, RoleLetter, SectionName, Thematic, Mesh, Size, bDeform) && Mesh)
		{
			AddCornerMesh(Mesh, CornerStart, CornerEnd, CornerStartTangent, CornerEndTangent, ZOffset);
		}
	}
}
