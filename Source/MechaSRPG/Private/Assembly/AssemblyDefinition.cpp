#include "Assembly/AssemblyDefinition.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Assembly/WeaponPartDefinition.h"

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

bool UAssemblyDefinition::TryBuildPreviewStats(FAssemblyPreviewStats& OutStats) const
{
	TMap<FName, int32> StartingHealth;
	if (!TryBuildStartingHealth(StartingHealth))
	{
		return false;
	}

	static const FName SensorMount(TEXT("Head"));
	static const FName WeaponMount(TEXT("Weapon"));
	FAssemblyPreviewStats Stats;
	const auto AddMass = [&Stats](float MassKg)
	{
		if (FMath::IsFinite(MassKg) && MassKg > 0.0f)
		{
			Stats.MassKg += MassKg;
		}
		else
		{
			++Stats.MissingMassCount;
		}
	};
	if (Frame)
	{
		AddMass(Frame->MassKg);
	}
	for (const FAssemblyMount& Mount : Mounts)
	{
		Stats.TotalPartHealth += StartingHealth.FindChecked(Mount.MountId);
		AddMass(Mount.Part->MassKg);
		if (Mount.MountId == SensorMount)
		{
			Stats.Sensor = Mount.Part.Get();
		}
		else if (Mount.MountId == WeaponMount)
		{
			Stats.Weapon = Cast<UWeaponPartDefinition>(Mount.Part.Get());
		}
	}
	OutStats = Stats;
	return true;
}
