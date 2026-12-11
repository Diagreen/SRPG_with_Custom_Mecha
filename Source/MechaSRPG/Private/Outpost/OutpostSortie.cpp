#include "Outpost/OutpostSortie.h"
#include "Assembly/AssemblyDefinition.h"
#include "Combat/Chunks/CombatCommandSet.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Outpost/OutpostCheckpoint.h"
#include "Outpost/RunCheckpointSave.h"
#include "Production/ResourceInventoryComponent.h"
#include "Units/PilotDefinition.h"

bool UOutpostSortie::BeginSortie(const FString& Slot, const FGuid& RunId, const TSoftObjectPtr<UWorld>& Home,
	const UAssemblyDefinition& Assembly, UPilotDefinition* Pilot, UCombatCommandSet* Commands)
{
	if (!SaveSlot.IsEmpty() || Slot.IsEmpty() || Home.IsNull())
	{
		return false;
	}
	Loadout = DuplicateObject<UAssemblyDefinition>(&Assembly, this);
	AssignedPilot = Pilot;
	OpponentCommands = Commands;
	ReturnLevel = Home;
	SaveSlot = Slot;
	ActiveRunId = RunId;
	return true;
}

bool UOutpostSortie::TryReturn(UWorld& World, bool bVictory, const TMap<FName, int32>& VictoryRewards)
{
	if (!IsActive())
	{
		return false;
	}
	if (bVictory)
	{
		UOutpostCheckpointSave* Save = Cast<UOutpostCheckpointSave>(URunCheckpointSave::LoadSection(SaveSlot, ActiveRunId));
		UResourceInventoryComponent* Inventory = NewObject<UResourceInventoryComponent>();
		if (!Save || !Inventory->RestoreStock(Save->Stock))
		{
			return false;
		}
		for (const TPair<FName, int32>& Reward : VictoryRewards)
		{
			const int64 Pending = Save->PendingSortieRewards.FindRef(Reward.Key);
			if (Reward.Key.IsNone() || Reward.Value <= 0 || Pending < 0 || Pending > MAX_int64 - Reward.Value)
			{
				return false;
			}
			const int32 Delivered = FMath::Min(Reward.Value, MAX_int32 - Inventory->GetStock(Reward.Key));
			if (Delivered > 0 && !Inventory->TryExchange({}, {{Reward.Key, Delivered}}))
			{
				return false;
			}
			if (Delivered < Reward.Value)
			{
				Save->PendingSortieRewards.Add(Reward.Key, Pending + Reward.Value - Delivered);
			}
		}
		Save->Stock = Inventory->GetStockSnapshot();
		if (Save->SquadVictories < MAX_int64)
		{
			++Save->SquadVictories;
		}
		if (!URunCheckpointSave::SaveSection(Save, SaveSlot, ActiveRunId))
		{
			return false;
		}
	}
	bReturning = true;
	UGameplayStatics::OpenLevelBySoftObjectPtr(&World, ReturnLevel);
	return true;
}

void UOutpostSortie::CompleteReturn(const FString& Slot)
{
	if (bReturning && SaveSlot == Slot)
	{
		SaveSlot.Reset();
		ActiveRunId.Invalidate();
		ReturnLevel.Reset();
		Loadout = nullptr;
		AssignedPilot = nullptr;
		OpponentCommands = nullptr;
		bReturning = false;
	}
}
