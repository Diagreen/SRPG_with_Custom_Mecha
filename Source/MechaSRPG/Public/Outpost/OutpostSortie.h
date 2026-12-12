#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSortie.generated.h"

class UAssemblyDefinition;
class UCombatCommandSet;
class UPilotDefinition;
class UWorld;

UCLASS()
class MECHASRPG_API UOutpostSortie : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	bool BeginSortie(const FString& Slot, const FGuid& RunId, const TSoftObjectPtr<UWorld>& Home,
		const UAssemblyDefinition& Assembly, UPilotDefinition* Pilot,
		UCombatCommandSet* Commands);
	bool IsActive() const { return !SaveSlot.IsEmpty() && !bReturning; }
	const UAssemblyDefinition* GetAssembly() const { return Loadout.Get(); }
	UPilotDefinition* GetPilot() const { return AssignedPilot.Get(); }
	const UCombatCommandSet* GetOpponentCommands() const { return OpponentCommands.Get(); }
	bool TryReturn(UWorld& World, bool bVictory, const TMap<FName, int32>& VictoryRewards);
	void CompleteReturn(const FString& Slot);

private:
	UPROPERTY(Transient)
	TObjectPtr<UAssemblyDefinition> Loadout;

	UPROPERTY(Transient)
	TObjectPtr<UPilotDefinition> AssignedPilot;

	UPROPERTY(Transient)
	TObjectPtr<UCombatCommandSet> OpponentCommands;
	TSoftObjectPtr<UWorld> ReturnLevel;
	FString SaveSlot;
	FGuid ActiveRunId;
	bool bReturning = false;
};
