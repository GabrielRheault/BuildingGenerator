#include "BuildingGeneratorLibrary.h"
#include "Engine/DataTable.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	double AxisValue(const FVector& V, EBuildMeshAxis Axis)
	{
		return Axis == EBuildMeshAxis::X ? V.X : Axis == EBuildMeshAxis::Y ? V.Y : V.Z;
	}

	/** A module's width along the run axis: its manual Width if set, else the Root box size on that axis. */
	double ModuleWidth(const ABuilding_Module* CDO, EBuildMeshAxis Axis)
	{
		if (!CDO) { return 0.0; }
		if (CDO->Width > 0.f) { return CDO->Width; }
		return AxisValue(CDO->GetModuleSize(), Axis);
	}

	/** Find a row-struct property by its authored name (handles Blueprint structs' name mangling). */
	const FProperty* FindPropByAuthoredName(const UScriptStruct* RowStruct, const FString& AuthoredName)
	{
		for (TFieldIterator<FProperty> It(RowStruct); It; ++It)
		{
			if (It->GetAuthoredName() == AuthoredName) { return *It; }
		}
		return nullptr;
	}

	/** A row property's value as a comparable string. Enums use their value name (so "A"/"Main"/"Brick"). */
	FString RowPropAsString(const FProperty* Prop, const void* RowData)
	{
		if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
		{
			const void* ValuePtr = EnumProp->ContainerPtrToValuePtr<void>(RowData);
			const int64 Val = EnumProp->GetUnderlyingProperty()->GetSignedIntPropertyValue(ValuePtr);
			if (const UEnum* Enum = EnumProp->GetEnum())
			{
				return Enum->GetDisplayNameTextByValue(Val).ToString();
			}
		}
		if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
		{
			if (ByteProp->Enum)
			{
				const uint8 Val = ByteProp->GetPropertyValue_InContainer(RowData);
				return ByteProp->Enum->GetDisplayNameTextByValue(Val).ToString();
			}
		}
		FString Out;
		Prop->ExportText_InContainer(0, Out, RowData, RowData, nullptr, PPF_None);
		return Out;
	}

	/** First StaticMesh referenced by the row (hard or soft object property). */
	UStaticMesh* ReadRowStaticMesh(const UScriptStruct* RowStruct, const void* RowData)
	{
		for (TFieldIterator<FProperty> It(RowStruct); It; ++It)
		{
			if (const FObjectProperty* ObjProp = CastField<FObjectProperty>(*It))
			{
				if (UStaticMesh* Mesh = Cast<UStaticMesh>(ObjProp->GetObjectPropertyValue_InContainer(RowData)))
				{
					return Mesh;
				}
			}
			else if (const FSoftObjectProperty* SoftProp = CastField<FSoftObjectProperty>(*It))
			{
				const FSoftObjectPtr& Ptr = SoftProp->GetPropertyValue_InContainer(RowData);
				if (UStaticMesh* Mesh = Cast<UStaticMesh>(Ptr.LoadSynchronous()))
				{
					return Mesh;
				}
			}
		}
		return nullptr;
	}

	/** First MaterialInterface referenced by the row (hard or soft object property). */
	UMaterialInterface* ReadRowMaterial(const UScriptStruct* RowStruct, const void* RowData)
	{
		for (TFieldIterator<FProperty> It(RowStruct); It; ++It)
		{
			if (const FObjectProperty* ObjProp = CastField<FObjectProperty>(*It))
			{
				if (UMaterialInterface* Mat = Cast<UMaterialInterface>(ObjProp->GetObjectPropertyValue_InContainer(RowData)))
				{
					return Mat;
				}
			}
			else if (const FSoftObjectProperty* SoftProp = CastField<FSoftObjectProperty>(*It))
			{
				const FSoftObjectPtr& Ptr = SoftProp->GetPropertyValue_InContainer(RowData);
				if (UMaterialInterface* Mat = Cast<UMaterialInterface>(Ptr.LoadSynchronous()))
				{
					return Mat;
				}
			}
		}
		return nullptr;
	}
}

int32 UBuildingGeneratorLibrary::SpawnBetweenPoint(UInstancedStaticMeshComponent* InstancedMesh, FVector Start, FVector End,
	UStaticMesh* Mesh, EBuildMeshAxis LengthAxis, float Padding, bool bStretchToFit)
{
	if (!InstancedMesh)
	{
		return 0;
	}
	if (Mesh && InstancedMesh->GetStaticMesh() != Mesh)
	{
		InstancedMesh->SetStaticMesh(Mesh);
	}
	UStaticMesh* Use = InstancedMesh->GetStaticMesh();
	if (!Use)
	{
		return 0;
	}

	const FVector Delta = End - Start;
	const double SegLen = Delta.Size();
	if (SegLen <= UE_KINDA_SMALL_NUMBER)
	{
		return 0;
	}
	const FVector Dir = Delta / SegLen;

	// Mesh length + tile orientation depend on which local axis is the "run" direction. Constrain the
	// mesh's Z to world-up so wall pieces stay upright (MakeFrom*Z keeps Z up while the chosen axis
	// follows the segment) instead of rolling flat.
	const FVector Ext = Use->GetBounds().BoxExtent;
	const FVector Up = FVector::UpVector;
	double MeshLen = 0.0;
	FRotator Rot;
	int32 ScaleIdx = 0; // which scale component to stretch (0=X,1=Y,2=Z)
	switch (LengthAxis)
	{
	case EBuildMeshAxis::Y: MeshLen = Ext.Y * 2.0; Rot = FRotationMatrix::MakeFromYZ(Dir, Up).Rotator(); ScaleIdx = 1; break;
	case EBuildMeshAxis::Z: MeshLen = Ext.Z * 2.0; Rot = FRotationMatrix::MakeFromZX(Dir, Up).Rotator(); ScaleIdx = 2; break;
	default:                MeshLen = Ext.X * 2.0; Rot = FRotationMatrix::MakeFromXZ(Dir, Up).Rotator(); ScaleIdx = 0; break;
	}

	const double TileLen = MeshLen + Padding;
	if (TileLen <= UE_KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[BuildingGenerator] SpawnBetweenPoint: '%s' is ~0 along the chosen Length Axis (size X=%.0f Y=%.0f Z=%.0f). Pick the long axis."),
			*Use->GetName(), Ext.X * 2.0, Ext.Y * 2.0, Ext.Z * 2.0);
		return 0;
	}

	int32 Count = FMath::FloorToInt(SegLen / TileLen);
	if (Count < 1)
	{
		Count = 1; // always place at least one so short spans aren't empty
	}

	double Step = TileLen;     // spacing between tile centers along the segment
	double AxisScale = 1.0;    // stretch on LengthAxis when filling exactly
	if (bStretchToFit && MeshLen > UE_KINDA_SMALL_NUMBER)
	{
		Step = SegLen / Count;
		AxisScale = Step / MeshLen;
	}

	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Loc = Start + Dir * (i * Step + Step * 0.5); // centered tile
		FVector Scale(1.0, 1.0, 1.0);
		if (bStretchToFit)
		{
			Scale[ScaleIdx] = AxisScale;
		}
		const FTransform T(Rot, Loc, Scale);
		InstancedMesh->AddInstance(T, /*bWorldSpace=*/false); // Start/End are actor-local, instances too
	}
	return Count;
}

TArray<FBuildingModulePlacement> UBuildingGeneratorLibrary::PlanSegment(TSubclassOf<ABuilding_Module> ModuleClass,
	FVector Start, FVector End, const FString& Pattern, FName FillerLetter, EBuildMeshAxis LengthAxis, bool bFlipFacing)
{
	TArray<FBuildingModulePlacement> Out;
	const ABuilding_Module* CDO = ModuleClass ? ModuleClass.GetDefaultObject() : nullptr;
	if (!CDO)
	{
		return Out;
	}

	const double W = FMath::Max(1.0, ModuleWidth(CDO, LengthAxis)); // uniform tile width from the shell

	const FVector Delta = End - Start;
	const double SegLen = Delta.Size();
	if (SegLen <= UE_KINDA_SMALL_NUMBER)
	{
		return Out;
	}
	const FVector Dir = Delta / SegLen;

	FString FillerStr = FillerLetter.ToString().ToUpper();

	// A single-letter pattern (e.g. "B") means "this letter across the whole segment": treat that letter as
	// the filler so it expands to fill, instead of placing a single fixed tile.
	{
		FString Trimmed;
		for (int32 i = 0; i < Pattern.Len(); ++i)
		{
			const FString Ch = Pattern.Mid(i, 1);
			if (!Ch.IsEmpty() && Ch != TEXT(" ")) { Trimmed += Ch; }
		}
		if (Trimmed.Len() == 1) { FillerStr = Trimmed.ToUpper(); }
	}

	// Each pattern character is a tile tagged with its letter (Role). Filler letters expand to fill the
	// space left by the fixed (non-filler) letters.
	struct FTok { FName Role; bool bFiller = false; };
	TArray<FTok> Tokens;
	int32 FixedCount = 0;
	int32 FillerSlots = 0;
	for (int32 i = 0; i < Pattern.Len(); ++i)
	{
		const FString Ch = Pattern.Mid(i, 1).ToUpper();
		if (Ch.IsEmpty() || Ch == TEXT(" ")) { continue; }
		const bool bFill = (Ch == FillerStr);
		Tokens.Add(FTok{ FName(*Ch), bFill });
		if (bFill) { ++FillerSlots; } else { ++FixedCount; }
	}
	if (Tokens.Num() == 0)
	{
		return Out;
	}

	// Drop fixed tiles (from the end inward) if they don't fit; the filler then fills the rest.
	while (FixedCount > 0 && FixedCount * W > SegLen)
	{
		for (int32 i = Tokens.Num() - 1; i >= 0; --i)
		{
			if (!Tokens[i].bFiller) { Tokens.RemoveAt(i); --FixedCount; break; }
		}
	}
	if (Tokens.Num() == 0)
	{
		return Out;
	}

	const double Remaining = FMath::Max(0.0, SegLen - FixedCount * W);
	const double SharePerSlot = FillerSlots > 0 ? Remaining / FillerSlots : 0.0;

	// Expand into tiles: a filler letter becomes a run stretched to fill its share; a fixed letter is one
	// natural-width tile. Every tile uses the same shell class; only the Role differs.
	struct FTile { FName Role; double Width = 0.0; double Scale = 1.0; };
	TArray<FTile> Seq;
	for (const FTok& T : Tokens)
	{
		if (T.bFiller)
		{
			if (SharePerSlot <= UE_KINDA_SMALL_NUMBER) { continue; }
			const int32 Count = FMath::Max(1, FMath::RoundToInt(SharePerSlot / W));
			const double Slot = SharePerSlot / Count;
			for (int32 k = 0; k < Count; ++k) { Seq.Add(FTile{ T.Role, Slot, Slot / W }); }
		}
		else
		{
			Seq.Add(FTile{ T.Role, W, 1.0 });
		}
	}
	if (Seq.Num() == 0)
	{
		return Out;
	}

	// Orient modules: chosen axis along the segment, Z world-up. ScaleIdx is the component to stretch.
	const FVector Up = FVector::UpVector;
	FRotator Rot;
	int32 ScaleIdx = 0;
	switch (LengthAxis)
	{
	case EBuildMeshAxis::Y: Rot = FRotationMatrix::MakeFromYZ(Dir, Up).Rotator(); ScaleIdx = 1; break;
	case EBuildMeshAxis::Z: Rot = FRotationMatrix::MakeFromZX(Dir, Up).Rotator(); ScaleIdx = 2; break;
	default:                Rot = FRotationMatrix::MakeFromXZ(Dir, Up).Rotator(); ScaleIdx = 0; break;
	}

	// Flip which perpendicular side the modules face (inward vs outward) by yawing 180° about world up.
	// Drive this from the footprint winding so CW/CCW draws both end up facing outward.
	if (bFlipFacing)
	{
		Rot = (FQuat(FVector::UpVector, PI) * Rot.Quaternion()).Rotator();
	}

	// Pack edge-to-edge, centered on the segment.
	double PackedTotal = 0.0;
	for (const FTile& T : Seq) { PackedTotal += T.Width; }
	double Cursor = (SegLen - PackedTotal) * 0.5;

	for (const FTile& T : Seq)
	{
		const FVector Loc = Start + Dir * (Cursor + T.Width * 0.5); // tile centered in its slot
		FVector S(1.0, 1.0, 1.0);
		S[ScaleIdx] = T.Scale; // stretch fillers along the run axis (fixed tiles stay 1)
		FBuildingModulePlacement P;
		P.ModuleClass = ModuleClass;
		P.RelativeTransform = FTransform(Rot, Loc, S);
		P.Role = T.Role;
		Out.Add(P);
		Cursor += T.Width;
	}
	return Out;
}

TArray<UStaticMesh*> UBuildingGeneratorLibrary::FindSectionMeshes(const UDataTable* DataTable, FName Role, FName Section, FName Thematic, int32 Size)
{
	TArray<UStaticMesh*> Out;
	if (!DataTable)
	{
		return Out;
	}
	const UScriptStruct* RowStruct = DataTable->GetRowStruct();
	if (!RowStruct)
	{
		return Out;
	}

	const FProperty* RoleProp     = FindPropByAuthoredName(RowStruct, TEXT("Role"));
	const FProperty* SectionProp  = FindPropByAuthoredName(RowStruct, TEXT("Section"));
	const FProperty* ThematicProp = FindPropByAuthoredName(RowStruct, TEXT("Thematic"));
	const FProperty* SizeProp     = FindPropByAuthoredName(RowStruct, TEXT("Size"));

	for (const TPair<FName, uint8*>& RowIt : DataTable->GetRowMap())
	{
		const uint8* RowData = RowIt.Value;

		if (RoleProp && !RowPropAsString(RoleProp, RowData).Equals(Role.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (SectionProp && !RowPropAsString(SectionProp, RowData).Equals(Section.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (ThematicProp && !RowPropAsString(ThematicProp, RowData).Equals(Thematic.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (SizeProp && FCString::Atoi(*RowPropAsString(SizeProp, RowData)) != Size) { continue; }

		if (UStaticMesh* Mesh = ReadRowStaticMesh(RowStruct, RowData))
		{
			Out.Add(Mesh);
		}
	}
	return Out;
}

bool UBuildingGeneratorLibrary::FindSection(const UDataTable* DataTable, FName Role, FName Section, FName Thematic,
	UStaticMesh*& OutMesh, int32& OutSize, bool& OutCornerDeform)
{
	OutMesh = nullptr;
	OutSize = 1;
	OutCornerDeform = false;
	if (!DataTable)
	{
		return false;
	}
	const UScriptStruct* RowStruct = DataTable->GetRowStruct();
	if (!RowStruct)
	{
		return false;
	}

	const FProperty* RoleProp     = FindPropByAuthoredName(RowStruct, TEXT("Role"));
	const FProperty* SectionProp  = FindPropByAuthoredName(RowStruct, TEXT("Section"));
	const FProperty* ThematicProp = FindPropByAuthoredName(RowStruct, TEXT("Thematic"));
	const FProperty* SizeProp     = FindPropByAuthoredName(RowStruct, TEXT("Size"));
	const FBoolProperty* DeformProp = CastField<FBoolProperty>(FindPropByAuthoredName(RowStruct, TEXT("CornerDeformation")));

	for (const TPair<FName, uint8*>& RowIt : DataTable->GetRowMap())
	{
		const uint8* RowData = RowIt.Value;

		if (RoleProp && !RowPropAsString(RoleProp, RowData).Equals(Role.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (SectionProp && !RowPropAsString(SectionProp, RowData).Equals(Section.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (ThematicProp && !RowPropAsString(ThematicProp, RowData).Equals(Thematic.ToString(), ESearchCase::IgnoreCase)) { continue; }

		OutMesh = ReadRowStaticMesh(RowStruct, RowData);
		OutSize = SizeProp ? FMath::Max(1, FCString::Atoi(*RowPropAsString(SizeProp, RowData))) : 1;
		OutCornerDeform = DeformProp ? DeformProp->GetPropertyValue_InContainer(RowData) : false;
		return true;
	}
	return false;
}

UStaticMesh* UBuildingGeneratorLibrary::GetSectionMeshAtIndex(const UDataTable* DataTable, int32 Index)
{
	if (!DataTable)
	{
		return nullptr;
	}
	const UScriptStruct* RowStruct = DataTable->GetRowStruct();
	if (!RowStruct)
	{
		return nullptr;
	}
	int32 i = 0;
	for (const TPair<FName, uint8*>& RowIt : DataTable->GetRowMap())
	{
		if (i == Index)
		{
			return ReadRowStaticMesh(RowStruct, RowIt.Value);
		}
		++i;
	}
	return nullptr;
}

UMaterialInterface* UBuildingGeneratorLibrary::FindMaterial(const UDataTable* DataTable, FName Thematic, FName MaterialName, FName Variant)
{
	if (!DataTable)
	{
		return nullptr;
	}
	const UScriptStruct* RowStruct = DataTable->GetRowStruct();
	if (!RowStruct)
	{
		return nullptr;
	}

	const FProperty* ThematicProp = FindPropByAuthoredName(RowStruct, TEXT("Thematic"));
	const FProperty* NameProp     = FindPropByAuthoredName(RowStruct, TEXT("Material's Name"));
	const FProperty* VariantProp  = FindPropByAuthoredName(RowStruct, TEXT("Material Variante"));

	for (const TPair<FName, uint8*>& RowIt : DataTable->GetRowMap())
	{
		const uint8* RowData = RowIt.Value;

		if (ThematicProp && !RowPropAsString(ThematicProp, RowData).Equals(Thematic.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (NameProp && !RowPropAsString(NameProp, RowData).Equals(MaterialName.ToString(), ESearchCase::IgnoreCase)) { continue; }
		if (VariantProp && !RowPropAsString(VariantProp, RowData).Equals(Variant.ToString(), ESearchCase::IgnoreCase)) { continue; }

		if (UMaterialInterface* Mat = ReadRowMaterial(RowStruct, RowData))
		{
			return Mat;
		}
	}
	return nullptr;
}
