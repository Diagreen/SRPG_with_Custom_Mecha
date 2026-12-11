#include "Assembly/AssemblyDefinition.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Assembly/WeaponPartDefinition.h"

bool UAssemblyDefinition::TryBuildStartingHealth(TMap<FName, int32>& OutHealth) const
{
	return ValidateAndBuildStartingHealth(OutHealth, nullptr);
}

FString UAssemblyDefinition::DescribeMountIssue() const
{
	TMap<FName, int32> Health;
	FString Issue;
	ValidateAndBuildStartingHealth(Health, &Issue);
	return Issue;
}

bool UAssemblyDefinition::ValidateAndBuildStartingHealth(TMap<FName, int32>& OutHealth, FString* OutIssue) const
{
	const auto Reject = [OutIssue](const TCHAR* Message, FName MountId = NAME_None)
	{
		if (OutIssue)
		{
			*OutIssue = MountId.IsNone() ? FString(Message)
				: FString::Printf(TEXT("%s: %s"), Message, *MountId.ToString());
		}
		return false;
	};

	TMap<FName, int32> StartingHealth;
	TMap<FName, const FUnitFrameMount*> FrameMounts;
	if (Frame)
	{
		if (Frame->FrameId.IsNone() || Frame->Mounts.IsEmpty())
		{
			return Reject(TEXT("Frame has no valid mount layout"));
		}
		for (const FUnitFrameMount& Mount : Frame->Mounts)
		{
			if (Mount.MountId.IsNone() || Mount.InterfaceId.IsNone())
			{
				return Reject(TEXT("Frame mount requires a name and interface"), Mount.MountId);
			}
			if (FrameMounts.Contains(Mount.MountId))
			{
				return Reject(TEXT("Duplicate frame mount"), Mount.MountId);
			}
			FrameMounts.Add(Mount.MountId, &Mount);
		}
	}
	for (const FAssemblyMount& Mount : Mounts)
	{
		const UPartDefinition* Part = Mount.Part.Get();
		if (Mount.MountId.IsNone())
		{
			return Reject(TEXT("An assembly mount has no name"));
		}
		if (StartingHealth.Contains(Mount.MountId))
		{
			return Reject(TEXT("Duplicate part mount"), Mount.MountId);
		}
		if (!IsValid(Part) || Part->PartId.IsNone() || Part->MaxHealth <= 0)
		{
			return Reject(TEXT("Missing or invalid part"), Mount.MountId);
		}
		if (Part->Slot != Mount.Slot)
		{
			return Reject(TEXT("Part has the wrong slot type"), Mount.MountId);
		}
		if (Frame)
		{
			const FUnitFrameMount* MountSpec = FrameMounts.FindRef(Mount.MountId);
			if (!MountSpec || MountSpec->Slot != Mount.Slot)
			{
				return Reject(TEXT("Frame does not support this mount"), Mount.MountId);
			}
			if (!Part->CompatibleInterfaces.Contains(MountSpec->InterfaceId))
			{
				return Reject(TEXT("Part is incompatible with the frame interface"), Mount.MountId);
			}
		}
		StartingHealth.Add(Mount.MountId, Part->MaxHealth);
	}

	if (Frame)
	{
		for (const FUnitFrameMount& Mount : Frame->Mounts)
		{
			if (Mount.bRequired && !StartingHealth.Contains(Mount.MountId))
			{
				return Reject(TEXT("Missing required mount"), Mount.MountId);
			}
		}
	}
	if (StartingHealth.IsEmpty())
	{
		return Reject(TEXT("No parts are mounted"));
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
