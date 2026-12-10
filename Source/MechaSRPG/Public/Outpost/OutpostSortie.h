#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostSortie.generated.h"

class UAssemblyDefinition;
class UPilotDefinition;
class UWorld;

UCLASS()
class MECHASRPG_API UOutpostSortie : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	bool BeginSortie(const FString& Slot, const TSoftObjectPtr<UWorld>& Home, const UAssemblyDefinition& Assembly, UPilotDefinition* Pilot);
	bool IsActive() const { return !SaveSlot.IsEmpty() && !bReturning; }
	const UAssemblyDefinition* GetAssembly() const { return Loadout.Get(); }
	UPilotDefinition* GetPilot() const { return AssignedPilot.Get(); }
	bool TryReturn(UWorld& World, const TMap<FName, int32>& Rewards);
	void CompleteReturn(const FString& Slot);

private:
	UPROPERTY(Transient)
	TObjectPtr<UAssemblyDefinition> Loadout;

	UPROPERTY(Transient)
	TObjectPtr<UPilotDefinition> AssignedPilot;

	TSoftObjectPtr<UWorld> ReturnLevel;
	FString SaveSlot;
	bool bReturning = false;
};
