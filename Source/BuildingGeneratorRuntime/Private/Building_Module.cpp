#include "Building_Module.h"
#include "BuildingGeneratorLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"

ABuilding_Module::ABuilding_Module()
{
	PrimaryActorTick.bCanEverTick = false;

	// Root (also the collision root). BBox below defines the bounding box used for sizing.
	Root = CreateDefaultSubobject<UBoxComponent>(TEXT("Root"));
	RootComponent = Root;

	// Section meshes; all attach to Root. Assign a mesh per section in the derived Blueprint.
	Bottom = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bottom"));
	Bottom->SetupAttachment(Root);

	Main = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Main"));
	Main->SetupAttachment(Root);

	Top = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Top"));
	Top->SetupAttachment(Root);

	Header = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Header"));
	Header->SetupAttachment(Root);

	// The bbox box you scale/move to fit the module; sizing reads from this (not Root, not the sections).
	BBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BBox"));
	BBox->SetupAttachment(Root);
}

FVector ABuilding_Module::GetModuleSize() const
{
	return BBox ? BBox->GetScaledBoxExtent() * 2.0 : FVector::ZeroVector; // scaled half-extent -> full size
}

void ABuilding_Module::CacheDefaultSectionMeshes()
{
	if (bSectionDefaultsCached)
	{
		return;
	}
	UStaticMeshComponent* Comps[4] = { Bottom, Main, Top, Header };
	DefaultSectionMeshes.SetNum(4);
	for (int32 i = 0; i < 4; ++i)
	{
		DefaultSectionMeshes[i] = Comps[i] ? Comps[i]->GetStaticMesh() : nullptr;
	}
	bSectionDefaultsCached = true;
}

void ABuilding_Module::AssembleSections(const UDataTable* BottomTable, const UDataTable* MainTable,
	const UDataTable* TopTable, const UDataTable* HeaderTable, FName RoleLetter, FName Thematic)
{
	// Remember the Blueprint-authored meshes once, so sections with no matching row (or that stop matching
	// on a re-run) fall back to their default instead of whatever we last set.
	CacheDefaultSectionMeshes();

	// Slots bottom -> top: one table per section. SectionNames still match a Section column if the table has
	// one (harmless if it doesn't).
	UStaticMeshComponent* Comps[4] = { Bottom, Main, Top, Header };
	const UDataTable* Tables[4] = { BottomTable, MainTable, TopTable, HeaderTable };
	const FName SectionNames[4] = { TEXT("Bottom"), TEXT("Main"), TEXT("Top"), TEXT("Header") };

	UStaticMesh* Meshes[4] = { nullptr, nullptr, nullptr, nullptr };
	int32 Sizes[4] = { 1, 1, 1, 1 };
	bool bFound[4] = { false, false, false, false };

	SectionCornerDeform.Init(false, 4); // per-section CornerDeformation flag for a later corner pass

	// 1) Resolve each section from its table.
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMesh* M = nullptr;
		int32 S = 1;
		bool bDeform = false;
		if (UBuildingGeneratorLibrary::FindSection(Tables[i], RoleLetter, SectionNames[i], Thematic, M, S, bDeform))
		{
			Meshes[i] = M;
			Sizes[i] = FMath::Max(1, S);
			bFound[i] = true;
			SectionCornerDeform[i] = bDeform;
		}
	}

	// 2) A found section with Size N covers the N-1 slots above it. Process bottom-up; a covered slot is
	//    cleared and does not get to expand (the lower, taller section wins the shared slots).
	bool bCovered[4] = { false, false, false, false };
	for (int32 i = 0; i < 4; ++i)
	{
		if (bCovered[i] || !bFound[i])
		{
			continue;
		}
		for (int32 j = i + 1; j < i + Sizes[i] && j < 4; ++j)
		{
			bCovered[j] = true;
		}
	}

	// 3) Apply: clear covered slots (no mesh = no render, no collision), set matched meshes, restore
	//    defaults where nothing matched. Covered slots are restorable on a re-run from the cached defaults.
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* C = Comps[i];
		if (!C)
		{
			continue;
		}
		if (bCovered[i])
		{
			C->SetStaticMesh(nullptr);
			continue;
		}
		C->SetStaticMesh((bFound[i] && Meshes[i]) ? Meshes[i] : DefaultSectionMeshes[i].Get());
	}
}

void ABuilding_Module::SetSectionCornerDeform(UStaticMeshComponent* Section, bool bDeform)
{
	if (SectionCornerDeform.Num() < 4)
	{
		SectionCornerDeform.Init(false, 4);
	}
	UStaticMeshComponent* Comps[4] = { Bottom, Main, Top, Header };
	for (int32 i = 0; i < 4; ++i)
	{
		if (Comps[i] == Section)
		{
			SectionCornerDeform[i] = bDeform;
			return;
		}
	}
}

void ABuilding_Module::ClearCornerMeshes()
{
	for (USplineMeshComponent* SM : CornerSplineMeshes)
	{
		if (SM) { SM->DestroyComponent(); }
	}
	CornerSplineMeshes.Reset();
}

USplineMeshComponent* ABuilding_Module::AddCornerMesh(UStaticMesh* Mesh, FVector Start, FVector End,
	FVector StartTangent, FVector EndTangent, float ZOffset)
{
	if (!Mesh)
	{
		return nullptr;
	}
	USplineMeshComponent* SM = NewObject<USplineMeshComponent>(this);
	SM->SetMobility(EComponentMobility::Movable);
	SM->SetupAttachment(Root);
	SM->RegisterComponent();
	AddInstanceComponent(SM); // so it shows up on the editor-spawned actor
	SM->SetStaticMesh(Mesh);
	SM->SetForwardAxis(ESplineMeshAxis::Y, /*bUpdateMesh=*/false); // run axis = Y (PlanSegment default)

	FVector S = Start; S.Z += ZOffset;
	FVector E = End;   E.Z += ZOffset;
	SM->SetStartAndEnd(S, StartTangent, E, EndTangent, /*bUpdateMesh=*/true);

	CornerSplineMeshes.Add(SM);
	return SM;
}

void ABuilding_Module::BuildCorner(FVector Start, FVector End, FVector StartTangent, FVector EndTangent)
{
	ClearCornerMeshes();

	UStaticMeshComponent* Comps[4] = { Bottom, Main, Top, Header };
	const bool bHaveFlags = (SectionCornerDeform.Num() >= 4);

	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* C = Comps[i];
		if (!C) { continue; }

		if (bHaveFlags && SectionCornerDeform[i])
		{
			AddCornerMesh(C->GetStaticMesh(), Start, End, StartTangent, EndTangent);
		}
		// A corner module shows only its deformed pieces: hide every flat section.
		C->SetVisibility(false);
	}
}

void ABuilding_Module::Generate_Implementation()
{
	// Default: nothing. Override in the Blueprint to set/swap section child-actor classes.
}

void ABuilding_Module::Build()
{
	Generate();
}

void ABuilding_Module::OnPlaced_Implementation(int32 InFloorIndex, int32 InFloorCount)
{
	FloorIndex = InFloorIndex;
	FloorCount = InFloorCount;
	// Override in the Blueprint to adapt (e.g. if FloorIndex == FloorCount-1, swap the Header).
}
