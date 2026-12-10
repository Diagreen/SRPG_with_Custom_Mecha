#include "Assembly/AssemblyDefinition.h"

bool UAssemblyDefinition::TryBuildStartingHealth(TMap<FName, int32>& OutHealth) const
{
	if (Mounts.IsEmpty())
	{
		return false;
	}

	TMap<FName, int32> StartingHealth;
	for (const FAssemblyMount& Mount : Mounts)
	{
		const UPartDefinition* Part = Mount.Part.Get();
		if (Mount.MountId.IsNone() || StartingHealth.Contains(Mount.MountId) || !IsValid(Part)
			|| Part->PartId.IsNone() || Part->Slot != Mount.Slot || Part->MaxHealth <= 0)
		{
			return false;
		}
		StartingHealth.Add(Mount.MountId, Part->MaxHealth);
	}

	OutHealth = MoveTemp(StartingHealth);
	return true;
}
