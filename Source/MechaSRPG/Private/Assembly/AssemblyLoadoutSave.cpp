#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Engine/AssetManager.h"

bool UAssemblyLoadoutSave::Capture(const UAssemblyDefinition& Preset, const UAssemblyDefinition& Assembly)
{
	TMap<FName, int32> Health;
	if (Preset.Frame != Assembly.Frame || !Assembly.TryBuildStartingHealth(Health) || Preset.Mounts.Num() != Assembly.Mounts.Num())
	{
		return false;
	}

	TMap<FName, FName> Snapshot;
	for (const FAssemblyMount& Mount : Assembly.Mounts)
	{
		const FAssemblyMount* PresetMount = Preset.Mounts.FindByPredicate([&Mount](const FAssemblyMount& Entry)
		{
			return Entry.MountId == Mount.MountId && Entry.Slot == Mount.Slot;
		});
		if (!PresetMount)
		{
			return false;
		}
		Snapshot.Add(Mount.MountId, Mount.Part->PartId);
	}

	PresetPath = FSoftObjectPath(&Preset);
	PartIdsByMount = MoveTemp(Snapshot);
	Version = CurrentVersion;
	return true;
}

UAssemblyDefinition* UAssemblyLoadoutSave::RestoreFromAssetManager(UObject* Outer) const
{
	if (Version != CurrentVersion || !Outer)
	{
		return nullptr;
	}
	const UAssemblyDefinition* Preset = Cast<UAssemblyDefinition>(PresetPath.TryLoad());
	if (!IsValid(Preset))
	{
		return nullptr;
	}

	TArray<TObjectPtr<UPartDefinition>> Parts;
	for (const TPair<FName, FName>& Entry : PartIdsByMount)
	{
		const FPrimaryAssetId Id(FPrimaryAssetType(TEXT("Part")), Entry.Value);
		if (UPartDefinition* Part = Cast<UPartDefinition>(UAssetManager::Get().GetPrimaryAssetPath(Id).TryLoad()))
		{
			Parts.AddUnique(Part);
		}
	}
	return BuildAssembly(*Preset, Parts, Outer);
}

bool UAssemblyLoadoutSave::MatchesPreset(const UAssemblyDefinition& Preset) const
{
	return Version == CurrentVersion && PresetPath == FSoftObjectPath(&Preset);
}

UAssemblyDefinition* UAssemblyLoadoutSave::BuildAssembly(const UAssemblyDefinition& Preset,
	const TArray<TObjectPtr<UPartDefinition>>& AvailableParts, UObject* Outer) const
{
	if (!Outer || !MatchesPreset(Preset) || PartIdsByMount.Num() != Preset.Mounts.Num())
	{
		return nullptr;
	}

	TArray<FAssemblyMount> RestoredMounts = Preset.Mounts;
	for (FAssemblyMount& Mount : RestoredMounts)
	{
		const FName* PartId = PartIdsByMount.Find(Mount.MountId);
		if (!PartId || PartId->IsNone())
		{
			return nullptr;
		}

		if (IsValid(Mount.Part) && Mount.Part->PartId == *PartId)
		{
			continue;
		}
		// Earlier allied presets stored their body mesh on the frame and saved the shared core ID.
		if (Mount.MountId == FName(TEXT("Body")) && *PartId == FName(TEXT("Allied_Core"))
			&& IsValid(Mount.Part) && IsValid(Preset.Frame) && Mount.Part->Mesh
			&& Mount.Part->PartId.ToString() == TEXT("SM_") + Preset.Frame->FrameId.ToString())
		{
			continue;
		}

		UPartDefinition* Match = nullptr;
		for (UPartDefinition* Candidate : AvailableParts)
		{
			if (IsValid(Candidate) && Candidate->PartId == *PartId && Candidate->Slot == Mount.Slot)
			{
				if (Match && Match != Candidate)
				{
					return nullptr;
				}
				Match = Candidate;
			}
		}
		if (!Match)
		{
			return nullptr;
		}
		Mount.Part = Match;
	}

	UAssemblyDefinition* Assembly = NewObject<UAssemblyDefinition>(Outer, NAME_None, RF_Transient);
	Assembly->DisplayName = Preset.DisplayName;
	Assembly->Frame = Preset.Frame;
	Assembly->Mounts = MoveTemp(RestoredMounts);
	TMap<FName, int32> Health;
	return Assembly->TryBuildStartingHealth(Health) ? Assembly : nullptr;
}
