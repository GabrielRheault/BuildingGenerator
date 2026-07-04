#include "BuildingModuleLibrary.h"
#include "Building_Module.h"
#include "BuildingThematics.h"

TArray<FName> UBuildingModuleLibrary::GetThematicNames() const
{
	TArray<FName> Out;
	Out.Add(NAME_None); // lets you clear a thematic back to "None" (any/untagged)
	if (Thematics)
	{
		for (const FName& N : Thematics->Thematics)
		{
			if (!N.IsNone()) { Out.AddUnique(N); }
		}
	}
	return Out;
}

TArray<TSubclassOf<ABuilding_Module>> UBuildingModuleLibrary::GetAllModules() const
{
	TArray<TSubclassOf<ABuilding_Module>> Out;
	for (const FBuildingModuleCategory& Cat : Categories)
	{
		for (const TSubclassOf<ABuilding_Module>& Cls : Cat.Modules)
		{
			if (Cls) { Out.Add(Cls); }
		}
	}
	return Out;
}

TSubclassOf<ABuilding_Module> UBuildingModuleLibrary::GetModule(const FString& Letter) const
{
	const FString Key = Letter.ToUpper();
	for (const FBuildingModuleCategory& Cat : Categories)
	{
		for (const TSubclassOf<ABuilding_Module>& Cls : Cat.Modules)
		{
			if (!Cls)
			{
				continue;
			}
			const ABuilding_Module* CDO = Cls.GetDefaultObject();
			if (CDO && CDO->Letter.ToUpper() == Key)
			{
				return Cls; // first match (category then list order)
			}
		}
	}
	return nullptr;
}
