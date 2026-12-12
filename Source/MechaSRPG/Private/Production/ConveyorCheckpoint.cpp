#include "Production/ConveyorCheckpoint.h"
#include "Outpost/ExpeditionTerrain.h"

#include "Assembly/HangarSortie.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Misc/PackageName.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "Outpost/ExpeditionShipyard.h"
#include "Outpost/RunSessionSave.h"
#include "Outpost/RunCheckpointSave.h"
#include "Production/ConveyorCheckpointSave.h"
#include "Production/ConveyorLine.h"
#include "Production/ConveyorProcessor.h"
#include "Production/FactoryStation.h"
#include "Production/ProductionRecipe.h"
#include "Production/ResourceInventoryComponent.h"

namespace
{
	FName ActorId(const AActor* Actor)
	{
		return IsValid(Actor) ? Actor->GetFName() : NAME_None;
	}

	bool IsTimerDelayValid(float Delay, float Period)
	{
		return FMath::IsFinite(Delay) && Delay >= 0 && Delay <= Period;
	}

	FName MapId(const AActor& Actor)
	{
		const FString Folder = FPackageName::GetLongPackagePath(Actor.GetWorld()->GetOutermost()->GetName());
		return FName(*(Folder / UGameplayStatics::GetCurrentLevelName(&Actor)));
	}

	int64 CountBeltItems(const UConveyorCheckpointSave& Snapshot)
	{
		int64 Count = 0;
		for (const auto& Line : Snapshot.Lines)
		{
			for (const FConveyorSavedCell& Cell : Line.Value.Cells)
			{
				for (const FConveyorSavedSlot& Slot : Cell.Slots)
				{
					Count += Slot.Resource.IsNone() ? 0 : 1;
				}
			}
		}
		return Count;
	}

	int64 CountStoredUnits(const UConveyorCheckpointSave& Snapshot)
	{
		int64 Count = 0;
		TSet<FName> CountedOwners;
		for (const auto& Warehouse : Snapshot.Warehouses)
		{
			if (CountedOwners.Contains(Warehouse.Value.InventoryOwner))
			{
				continue;
			}
			CountedOwners.Add(Warehouse.Value.InventoryOwner);
			for (const auto& Resource : Warehouse.Value.Stock)
			{
				Count += Resource.Value;
			}
		}
		return Count;
	}
}

void AConveyorCheckpoint::BeginPlay()
{
	Super::BeginPlay();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::K, IE_Pressed, this, &AConveyorCheckpoint::SaveFromInput);
			InputComponent->BindKey(EKeys::L, IE_Pressed, this, &AConveyorCheckpoint::RestoreFromInput);
		}
	}
}

bool AConveyorCheckpoint::ValidateBindings() const
{
	TSet<FName> BoundIds;
	TSet<const UResourceInventoryComponent*> BoundStocks;
	auto AddActor = [&](const AActor* Actor)
	{
		const FName Id = ActorId(Actor);
		if (Id.IsNone() || BoundIds.Contains(Id) || Actor->GetWorld() != GetWorld())
		{
			return false;
		}
		BoundIds.Add(Id);
		return true;
	};
	for (const AConveyorProcessor* Processor : Processors)
	{
		if (!AddActor(Processor) || Processor->bChangingStock)
		{
			return false;
		}
		BoundStocks.Add(Processor->Input.Get());
		BoundStocks.Add(Processor->Output.Get());
	}
	for (const AFactoryStation* Warehouse : Warehouses)
	{
		if (!AddActor(Warehouse) || !Warehouse->GetProductionInventory()
			|| Warehouse->IsProductionEnabled() || Warehouse->IsProducing())
		{
			return false;
		}
		BoundStocks.Add(Warehouse->GetProductionInventory());
	}
	for (const AConveyorProcessor* Processor : Processors)
	{
		if (Processor->ReturnWarehouse && !BoundStocks.Contains(Processor->FindReturnInventory()))
		{
			return false;
		}
	}
	const TSet<FName> PortIds = BoundIds;
	for (const AConveyorLine* Line : Lines)
	{
		if (!AddActor(Line) || Line->bAdvancingLine || !GetWorldTimerManager().IsTimerActive(Line->ConveyorTimer)
			|| (Line->SupplyPort && !PortIds.Contains(ActorId(Line->SupplyPort)))
			|| (Line->DeliveryPort && !PortIds.Contains(ActorId(Line->DeliveryPort))))
		{
			return false;
		}
	}
	if (BaseConstruction || CoreSupply)
	{
		if (!AddActor(BaseConstruction) || !AddActor(CoreSupply)
			|| !IsValid(CoreSupply->GetProductionInventory())
			|| BoundStocks.Contains(CoreSupply->GetProductionInventory())
			|| CoreSupply->IsProductionEnabled() || CoreSupply->IsProducing())
		{
			return false;
		}
	}
	if (Shipyard && (!AddActor(Shipyard) || !IsValid(BaseConstruction) || Shipyard->Clock != BaseConstruction
		|| !IsValid(Shipyard->StockOwner) || !BoundStocks.Contains(
			Shipyard->StockOwner->FindComponentByClass<UResourceInventoryComponent>())))
	{
		return false;
	}
	return !Lines.IsEmpty();
}

bool AConveyorCheckpoint::Capture(UConveyorCheckpointSave& Snapshot) const
{
	Snapshot.Map = MapId(*this);
	for (const AConveyorLine* Line : Lines)
	{
		FConveyorSavedLine& State = Snapshot.Lines.Add(Line->GetFName());
		Line->Network.CaptureCells(State.Cells);
		State.Supply = ActorId(Line->SupplyPort);
		State.Delivery = ActorId(Line->DeliveryPort);
		State.Entry = Line->EntryCell;
		State.Exit = Line->ExitCell;
		State.Resource = Line->Resource;
		State.SecondsRemaining = FMath::Max(0.0f, GetWorldTimerManager().GetTimerRemaining(Line->ConveyorTimer));
	}
	for (const AConveyorProcessor* Processor : Processors)
	{
		FConveyorSavedProcessor& State = Snapshot.Processors.Add(Processor->GetFName());
		if (Processor->CurrentRecipe)
		{
			if (!Processor->CurrentRecipe->IsAsset())
			{
				return false;
			}
			State.Recipe = Processor->CurrentRecipe.Get();
		}
		State.Input = Processor->Input->GetStockSnapshot();
		State.Output = Processor->Output->GetStockSnapshot();
		if (const UResourceInventoryComponent* Return = Processor->FindReturnInventory())
		{
			State.ReturnOwner = ActorId(Return->GetOwner());
			State.ReturnComponent = Return->GetFName();
		}
		State.SecondsRemaining = FMath::Max(0.0f, GetWorldTimerManager().GetTimerRemaining(Processor->CycleTimer));
	}
	for (const AFactoryStation* Warehouse : Warehouses)
	{
		const UResourceInventoryComponent* Inventory = Warehouse->GetProductionInventory();
		FConveyorSavedWarehouse& State = Snapshot.Warehouses.Add(Warehouse->GetFName());
		State.InventoryOwner = ActorId(Inventory->GetOwner());
		State.Stock = Inventory->GetStockSnapshot();
	}
	if (BaseConstruction)
	{
		UBaseConstructionSave* BaseSave = NewObject<UBaseConstructionSave>();
		if (!BaseConstruction->CaptureConstruction(*BaseSave)
			|| !UGameplayStatics::SaveGameToMemory(BaseSave, Snapshot.BaseCheckpoint))
		{
			return false;
		}
		const UResourceInventoryComponent* Inventory = CoreSupply->GetProductionInventory();
		Snapshot.CoreSupply.InventoryOwner = ActorId(Inventory->GetOwner());
		Snapshot.CoreSupply.Stock = Inventory->GetStockSnapshot();
	}
	if (Shipyard)
	{
		Snapshot.ExpeditionCompletionTick = Shipyard->CompletionTick;
		Snapshot.ExpeditionSupplies = Shipyard->LoadedSupplies;
		Snapshot.ExpeditionSettlementCargo = Shipyard->LoadedSettlementCargo;
		Snapshot.bExpeditionDeparted = Shipyard->bDeparted;
		Snapshot.ExpeditionSettlements = Shipyard->Settlements;
		Snapshot.ClearedExpeditionEncounterSites = Shipyard->ClearedEncounterSites;
		if (Shipyard->EmbarkedRoster
			&& !UGameplayStatics::SaveGameToMemory(Shipyard->EmbarkedRoster, Snapshot.ExpeditionRoster))
		{
			return false;
		}
	}
	return true;
}

bool AConveyorCheckpoint::Apply(const UConveyorCheckpointSave& Snapshot)
{
	if (Snapshot.Version != 1 || Snapshot.Map != MapId(*this)
		|| Snapshot.Lines.Num() != Lines.Num() || Snapshot.Processors.Num() != Processors.Num()
		|| Snapshot.Warehouses.Num() != Warehouses.Num())
	{
		return false;
	}

	TArray<FConveyorNetwork> Networks;
	TArray<UProductionRecipe*> Recipes;
	TArray<FResourceInventoryRestore> Stocks;
	for (const AConveyorLine* Line : Lines)
	{
		const FConveyorSavedLine* State = Snapshot.Lines.Find(Line->GetFName());
		if (!State || State->Supply != ActorId(Line->SupplyPort) || State->Delivery != ActorId(Line->DeliveryPort)
			|| State->Entry != Line->EntryCell || State->Exit != Line->ExitCell || State->Resource != Line->Resource
			|| !IsTimerDelayValid(State->SecondsRemaining, FMath::Max(0.02f, Line->StepSeconds))
			|| !Networks.Add_GetRef(Line->Network).RestoreCells(State->Cells))
		{
			return false;
		}
	}
	for (const AConveyorProcessor* Processor : Processors)
	{
		const FConveyorSavedProcessor* State = Snapshot.Processors.Find(Processor->GetFName());
		if (!State)
		{
			return false;
		}
		UProductionRecipe* Recipe = State->Recipe.LoadSynchronous();
		const UResourceInventoryComponent* Return = Processor->FindReturnInventory();
		if ((!State->Recipe.IsNull() && (!IsValid(Recipe) || !Processor->Recipes.Contains(Recipe)
			|| !FMath::IsFinite(Recipe->CycleSeconds) || Recipe->CycleSeconds < 0.05f))
			|| State->ReturnOwner != (Return ? ActorId(Return->GetOwner()) : NAME_None)
			|| State->ReturnComponent != (Return ? Return->GetFName() : NAME_None)
			|| !IsTimerDelayValid(State->SecondsRemaining, Recipe ? Recipe->CycleSeconds : 0.0f))
		{
			return false;
		}
		Recipes.Add(Recipe);
		Stocks.Add({Processor->Input.Get(), State->Input});
		Stocks.Add({Processor->Output.Get(), State->Output});
	}
	for (const AFactoryStation* Warehouse : Warehouses)
	{
		const FConveyorSavedWarehouse* State = Snapshot.Warehouses.Find(Warehouse->GetFName());
		UResourceInventoryComponent* Inventory = Warehouse->GetProductionInventory();
		if (!State || State->InventoryOwner != ActorId(Inventory->GetOwner()))
		{
			return false;
		}
		const FResourceInventoryRestore* Existing = Stocks.FindByPredicate([Inventory](const FResourceInventoryRestore& Restore)
		{
			return Restore.Inventory == Inventory;
		});
		if (!Existing)
		{
			Stocks.Add({Inventory, State->Stock});
		}
		else if (!Existing->Stock.OrderIndependentCompareEqual(State->Stock))
		{
			return false;
		}
	}
	const UBaseConstructionSave* BaseSave = nullptr;
	if (!Snapshot.BaseCheckpoint.IsEmpty())
	{
		BaseSave = Cast<UBaseConstructionSave>(UGameplayStatics::LoadGameFromMemory(Snapshot.BaseCheckpoint));
		if (!BaseSave || !IsValid(BaseConstruction) || !IsValid(CoreSupply))
		{
			return false;
		}
		UResourceInventoryComponent* Inventory = CoreSupply->GetProductionInventory();
		if (Snapshot.CoreSupply.InventoryOwner != ActorId(Inventory->GetOwner()))
		{
			return false;
		}
		Stocks.Add({Inventory, Snapshot.CoreSupply.Stock});
	}
	const auto IsCargoValid = [](const TMap<FName, int32>& Manifest)
	{
		for (const auto& Entry : Manifest)
		{
			if (Entry.Key.IsNone() || Entry.Value <= 0)
			{
				return false;
			}
		}
		return true;
	};
	const bool bHasCargo = !Snapshot.ExpeditionSupplies.IsEmpty();
	UHangarRosterSave* Embarked = nullptr;
	if (!Snapshot.ExpeditionRoster.IsEmpty())
	{
		Embarked = Cast<UHangarRosterSave>(UGameplayStatics::LoadGameFromMemory(Snapshot.ExpeditionRoster));
		if (!bHasCargo || !Embarked || !AExpeditionShipyard::IsRosterValid(*Embarked))
		{
			return false;
		}
	}
	for (const auto& Entry : Snapshot.ExpeditionSettlements)
	{
		const FExpeditionSettlement& Settlement = Entry.Value;
		const UHangarRosterSave* Garrison = Cast<UHangarRosterSave>(UGameplayStatics::LoadGameFromMemory(Settlement.Garrison));
		if (!IsValid(Shipyard) || !BaseSave || !AExpeditionShipyard::IsSettlementSite(Entry.Key)
			|| Settlement.Supplies.IsEmpty() || !IsCargoValid(Settlement.Supplies)
			|| Settlement.ConstructionCargo.IsEmpty() || !IsCargoValid(Settlement.ConstructionCargo)
			|| !Garrison || !AExpeditionShipyard::IsRosterValid(*Garrison))
		{
			return false;
		}
	}
	for (FName SiteId : Snapshot.ClearedExpeditionEncounterSites)
	{
		if (!IsValid(Shipyard) || !BaseSave || !IsExpeditionEncounterSite(SiteId))
		{
			return false;
		}
	}
	if ((Snapshot.bExpeditionDeparted && !Embarked)
		|| Snapshot.ExpeditionCompletionTick < INDEX_NONE
		|| (Snapshot.ExpeditionCompletionTick != INDEX_NONE && (!IsValid(Shipyard) || !BaseSave))
		|| (bHasCargo == Snapshot.ExpeditionSettlementCargo.IsEmpty())
		|| (bHasCargo && (!BaseSave || Snapshot.ExpeditionCompletionTick == INDEX_NONE
			|| Snapshot.ExpeditionCompletionTick > BaseSave->ElapsedTicks
			|| !IsCargoValid(Snapshot.ExpeditionSupplies) || !IsCargoValid(Snapshot.ExpeditionSettlementCargo)))
		|| !UResourceInventoryComponent::CanRestoreAll(Stocks)
		|| (BaseSave && !BaseConstruction->RestoreConstructionState(*BaseSave, false)))
	{
		return false;
	}

	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		AConveyorLine* Line = Lines[Index];
		Line->Network = MoveTemp(Networks[Index]);
		Line->PreviouslyBlocked.Reset();
		Line->bInputEmptyLastStep = false;
		GetWorldTimerManager().SetTimer(Line->ConveyorTimer, Line, &AConveyorLine::AdvanceLine,
			FMath::Max(0.02f, Line->StepSeconds), true, Snapshot.Lines.FindChecked(Line->GetFName()).SecondsRemaining);
		Line->UpdateItems();
	}
	for (int32 Index = 0; Index < Processors.Num(); ++Index)
	{
		AConveyorProcessor* Processor = Processors[Index];
		GetWorldTimerManager().ClearTimer(Processor->CycleTimer);
		Processor->CurrentRecipe = Recipes[Index];
		Processor->SelectionFeedback.Reset();
		Processor->StartCycleTimer(Snapshot.Processors.FindChecked(Processor->GetFName()).SecondsRemaining);
		Processor->ShowStatus(TEXT("Restored"));
	}
	if (!UResourceInventoryComponent::TryRestoreAll(Stocks))
	{
		return false;
	}
	if (BaseSave)
	{
		if (IsValid(Shipyard))
		{
			Shipyard->Settlements = Snapshot.ExpeditionSettlements;
			Shipyard->ClearedEncounterSites = Snapshot.ClearedExpeditionEncounterSites;
			if (!Shipyard->Settlements.IsEmpty())
			{
				UE_LOG(LogMechaSRPG, Display, TEXT("Expedition settlements restored count=%d"), Shipyard->Settlements.Num());
			}
			Shipyard->RestoreConstruction(Snapshot.ExpeditionCompletionTick,
				Snapshot.ExpeditionSupplies, Snapshot.ExpeditionSettlementCargo, Embarked, Snapshot.bExpeditionDeparted);
		}
		BaseConstruction->OnConstructionChanged.Broadcast();
		UE_LOG(LogMechaSRPG, Display, TEXT("Base checkpoint restored level=%d ticks=%lld food=%d water=%d researchPending=%d researchCompleted=%d"),
			BaseSave->BaseLevel, BaseSave->ElapsedTicks, Snapshot.CoreSupply.Stock.FindRef(TEXT("Food")),
			Snapshot.CoreSupply.Stock.FindRef(TEXT("Water")), BaseSave->PlanetResearch.RemainingWorkerTicks,
			BaseSave->PlanetResearch.CompletedResearch.Num());
	}
	return true;
}

void AConveyorCheckpoint::ConfigureRunCheckpoint(const FString& RunProfile, const FGuid& RunId)
{
	ActiveRunId = RunId;
	CheckpointRunId = URunSessionSave::GetCheckpointRunId(RunProfile, RunId);
}

FString AConveyorCheckpoint::GetCheckpointSlot() const
{
	return URunSessionSave::ScopeSlot(SaveSlot, ActiveRunId);
}

bool AConveyorCheckpoint::HasCheckpoint() const
{
	const FString Slot = GetCheckpointSlot();
	return URunCheckpointSave::HasSection(Slot, CheckpointRunId);
}

bool AConveyorCheckpoint::RecordExpeditionRetreat(const FString& Slot, const FGuid& RunId)
{
	UConveyorCheckpointSave* Snapshot = Cast<UConveyorCheckpointSave>(URunCheckpointSave::LoadSection(Slot, RunId));
	if (!Snapshot || !Snapshot->bExpeditionDeparted)
	{
		return false;
	}
	for (TMap<FName, int32>* Manifest : {&Snapshot->ExpeditionSupplies, &Snapshot->ExpeditionSettlementCargo})
	{
		for (TPair<FName, int32>& Item : *Manifest)
		{
			Item.Value -= Item.Value / 2;
		}
	}
	return URunCheckpointSave::SaveSection(Snapshot, Slot, RunId);
}

bool AConveyorCheckpoint::RecordExpeditionVictory(const FString& Slot, const FGuid& RunId, FName SiteId)
{
	if (!IsExpeditionEncounterSite(SiteId))
	{
		return false;
	}
	UConveyorCheckpointSave* Snapshot = Cast<UConveyorCheckpointSave>(URunCheckpointSave::LoadSection(Slot, RunId));
	if (!Snapshot || !Snapshot->bExpeditionDeparted)
	{
		return false;
	}
	if (Snapshot->ClearedExpeditionEncounterSites.Contains(SiteId))
	{
		return true;
	}
	Snapshot->ClearedExpeditionEncounterSites.Add(SiteId);
	return URunCheckpointSave::SaveSection(Snapshot, Slot, RunId);
}

bool AConveyorCheckpoint::SaveLogistics()
{
	if (bTransferring || SaveSlot.IsEmpty() || (BaseConstruction && BaseConstruction->IsRunClockStopped())
		|| !ValidateBindings())
	{
		return false;
	}
	TGuardValue<bool> Transferring(bTransferring, true);
	UConveyorCheckpointSave* Snapshot = NewObject<UConveyorCheckpointSave>();
	if (!Capture(*Snapshot) || !URunCheckpointSave::SaveSection(Snapshot, GetCheckpointSlot(), CheckpointRunId))
	{
		return false;
	}
	if (!Snapshot->BaseCheckpoint.IsEmpty())
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Base checkpoint saved level=%d ticks=%lld food=%d water=%d"),
			BaseConstruction->GetBaseLevel(), BaseConstruction->GetElapsedTicks(),
			Snapshot->CoreSupply.Stock.FindRef(TEXT("Food")), Snapshot->CoreSupply.Stock.FindRef(TEXT("Water")));
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor checkpoint saved beltItems=%lld warehouseUnits=%lld"),
		CountBeltItems(*Snapshot), CountStoredUnits(*Snapshot));
	return true;
}

bool AConveyorCheckpoint::RestoreLogistics()
{
	if (bTransferring || SaveSlot.IsEmpty() || (BaseConstruction && BaseConstruction->IsRunClockStopped())
		|| !ValidateBindings())
	{
		return false;
	}
	TGuardValue<bool> Transferring(bTransferring, true);
	const UConveyorCheckpointSave* Snapshot = Cast<UConveyorCheckpointSave>(
		URunCheckpointSave::LoadSection(GetCheckpointSlot(), CheckpointRunId));
	if (!Snapshot || !Apply(*Snapshot))
	{
		return false;
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor checkpoint restored beltItems=%lld warehouseUnits=%lld"),
		CountBeltItems(*Snapshot), CountStoredUnits(*Snapshot));
	return true;
}

void AConveyorCheckpoint::SaveFromInput()
{
	if (!SaveLogistics())
	{
		UE_LOG(LogMechaSRPG, Warning, TEXT("Conveyor checkpoint save failed"));
	}
}

void AConveyorCheckpoint::RestoreFromInput()
{
	if (!RestoreLogistics())
	{
		UE_LOG(LogMechaSRPG, Warning, TEXT("Conveyor checkpoint restore failed"));
	}
}
