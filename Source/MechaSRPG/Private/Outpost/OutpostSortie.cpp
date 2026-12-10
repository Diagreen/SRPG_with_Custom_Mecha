#include "Outpost/OutpostSortie.h"
#include "Assembly/AssemblyDefinition.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Outpost/OutpostCheckpoint.h"
#include "Production/ResourceInventoryComponent.h"
#include "Units/PilotDefinition.h"

bool UOutpostSortie::BeginSortie(const FString& Slot, const TSoftObjectPtr<UWorld>& Home,
	const UAssemblyDefinition& Assembly, UPilotDefinition* Pilot)
{
	if (!SaveSlot.IsEmpty() || Slot.IsEmpty() || Home.IsNull())
	{
		return false;
	}
	Loadout = DuplicateObject<UAssemblyDefinition>(&Assembly, this);
	AssignedPilot = Pilot;
	ReturnLevel = Home;
	SaveSlot = Slot;
	return true;
}

bool UOutpostSortie::TryReturn(UWorld& World, const TMap<FName, int32>& Rewards)
{
	if (!IsActive())
	{
		return false;
	}
	if (!Rewards.IsEmpty())
	{
		UOutpostCheckpointSave* Save = Cast<UOutpostCheckpointSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
		UResourceInventoryComponent* Inventory = NewObject<UResourceInventoryComponent>();
		if (!Save || !Inventory->RestoreStock(Save->Stock) || !Inventory->TryExchange({}, Rewards))
		{
			return false;
		}
		Save->Stock = Inventory->GetStockSnapshot();
		if (!UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0))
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
		ReturnLevel.Reset();
		Loadout = nullptr;
		AssignedPilot = nullptr;
		bReturning = false;
	}
}
