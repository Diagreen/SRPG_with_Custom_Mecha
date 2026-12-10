#include "Assembly/AssemblyDefinition.h"
#include "Assembly/UnitFrameDefinition.h"

bool UAssemblyDefinition::TryBuildStartingHealth(TMap<FName, int32>& OutHealth) const
{
	if (Mounts.IsEmpty())
	{
		return false;
	}

	TMap<FName, int32> StartingHealth;
	TMap<FName, const FUnitFrameMount*> FrameMounts;
	if (Frame)
	{
		if (Frame->FrameId.IsNone() || Frame->Mounts.IsEmpty())
		{
			return false;
		}
		for (const FUnitFrameMount& Mount : Frame->Mounts)
		{
			if (Mount.MountId.IsNone() || Mount.InterfaceId.IsNone() || FrameMounts.Contains(Mount.MountId))
			{
				return false;
			}
			FrameMounts.Add(Mount.MountId, &Mount);
		}
	}
	for (const FAssemblyMount& Mount : Mounts)
	{
		const UPartDefinition* Part = Mount.Part.Get();
		if (Mount.MountId.IsNone() || StartingHealth.Contains(Mount.MountId) || !IsValid(Part)
			|| Part->PartId.IsNone() || Part->Slot != Mount.Slot || Part->MaxHealth <= 0)
		{
			return false;
		}
		if (Frame)
		{
			const FUnitFrameMount* MountSpec = FrameMounts.FindRef(Mount.MountId);
			if (!MountSpec || MountSpec->Slot != Mount.Slot || !Part->CompatibleInterfaces.Contains(MountSpec->InterfaceId))
			{
				return false;
			}
		}
		StartingHealth.Add(Mount.MountId, Part->MaxHealth);
	}

	if (Frame && Frame->Mounts.ContainsByPredicate([&StartingHealth](const FUnitFrameMount& Mount)
	{
		return Mount.bRequired && !StartingHealth.Contains(Mount.MountId);
	}))
	{
		return false;
	}

	OutHealth = MoveTemp(StartingHealth);
	return true;
}
