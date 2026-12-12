#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "AssemblyLoadoutSave.generated.h"

class UAssemblyDefinition;
class UPartDefinition;

UCLASS()
class MECHASRPG_API UAssemblyLoadoutSave : public USaveGame
{
	GENERATED_BODY()

public:
	bool Capture(const UAssemblyDefinition& Preset, const UAssemblyDefinition& Assembly);
	UAssemblyDefinition* RestoreFromAssetManager(UObject* Outer) const;
	bool MatchesPreset(const UAssemblyDefinition& Preset) const;
	UAssemblyDefinition* BuildAssembly(const UAssemblyDefinition& Preset,
		const TArray<TObjectPtr<UPartDefinition>>& AvailableParts, UObject* Outer) const;

	// Optional opponent loadout in the same training checkpoint as the player.
	UPROPERTY()
	TArray<uint8> OpponentLoadout;

private:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	FSoftObjectPath PresetPath;

	UPROPERTY()
	TMap<FName, FName> PartIdsByMount;
};
