#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/HangarSortie.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/ExpeditionShipyard.h"
#include "Outpost/RunCheckpointSave.h"
#include "Production/ConveyorCheckpoint.h"
#include "Production/ConveyorCheckpointSave.h"
#include "Production/ConveyorLine.h"
#include "Production/FactoryStation.h"
#include "Units/PilotDefinition.h"
#include "Production/ResourceInventoryComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExpeditionShipyardTest, "MechaSRPG.Expedition.Shipyard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FExpeditionShipyardTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Shipyard test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ABaseConstructionCoordinator* Clock = World->SpawnActor<ABaseConstructionCoordinator>();
	AFactoryStation* Warehouse = World->SpawnActor<AFactoryStation>();
	AFactoryStation* CoreSupply = World->SpawnActor<AFactoryStation>();
	AConveyorCheckpoint* Checkpoint = World->SpawnActor<AConveyorCheckpoint>();
	AConveyorLine* Line = World->SpawnActor<AConveyorLine>();
	AExpeditionShipyard* Shipyard = World->SpawnActorDeferred<AExpeditionShipyard>(
		AExpeditionShipyard::StaticClass(), FTransform::Identity);
	if (!TestNotNull(TEXT("Clock"), Clock) || !TestNotNull(TEXT("Warehouse"), Warehouse)
		|| !TestNotNull(TEXT("Shipyard"), Shipyard) || !TestNotNull(TEXT("Core supply"), CoreSupply)
		|| !TestNotNull(TEXT("Checkpoint"), Checkpoint) || !TestNotNull(TEXT("Conveyor line"), Line))
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = Warehouse->GetProductionInventory();
	if (!TestNotNull(TEXT("Warehouse stock"), Inventory))
	{
		return false;
	}
	const UClass* CheckpointType = Checkpoint->GetClass();
	FindFProperty<FArrayProperty>(CheckpointType, TEXT("Lines"))
		->ContainerPtrToValuePtr<TArray<TObjectPtr<AConveyorLine>>>(Checkpoint)->Add(Line);
	const FStrProperty* CheckpointSlot = FindFProperty<FStrProperty>(CheckpointType, TEXT("SaveSlot"));
	const FString SaveSlot = TEXT("ExpeditionSettlementTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString RosterSlot = SaveSlot + TEXT("_Roster");
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
		UGameplayStatics::DeleteGameInSlot(RosterSlot, 0);
	};
	CheckpointSlot->SetPropertyValue_InContainer(Checkpoint, SaveSlot);
	FindFProperty<FObjectPropertyBase>(CheckpointType, TEXT("BaseConstruction"))->SetObjectPropertyValue_InContainer(Checkpoint, Clock);
	FindFProperty<FObjectPropertyBase>(CheckpointType, TEXT("CoreSupply"))->SetObjectPropertyValue_InContainer(Checkpoint, CoreSupply);
	FindFProperty<FObjectPropertyBase>(CheckpointType, TEXT("Shipyard"))->SetObjectPropertyValue_InContainer(Checkpoint, Shipyard);
	FindFProperty<FArrayProperty>(CheckpointType, TEXT("Warehouses"))
		->ContainerPtrToValuePtr<TArray<TObjectPtr<AFactoryStation>>>(Checkpoint)->Add(Warehouse);
	const UClass* Type = AExpeditionShipyard::StaticClass();
	FindFProperty<FObjectPropertyBase>(Type, TEXT("RunCheckpoint"))->SetObjectPropertyValue_InContainer(Shipyard, Checkpoint);
	FindFProperty<FStrProperty>(Type, TEXT("HangarRosterSlot"))->SetPropertyValue_InContainer(Shipyard, RosterSlot);
	FindFProperty<FObjectPropertyBase>(Type, TEXT("Clock"))->SetObjectPropertyValue_InContainer(Shipyard, Clock);
	FindFProperty<FObjectPropertyBase>(Type, TEXT("StockOwner"))->SetObjectPropertyValue_InContainer(Shipyard, Warehouse);
	FindFProperty<FIntProperty>(Type, TEXT("ConstructionTicks"))->SetPropertyValue_InContainer(Shipyard, 2);
	const FName Alloy(TEXT("Alloy"));
	FindFProperty<FMapProperty>(Type, TEXT("ConstructionCost"))
		->ContainerPtrToValuePtr<TMap<FName, int32>>(Shipyard)->Add(Alloy, 2);
	FindFProperty<FMapProperty>(Type, TEXT("SupplyManifest"))
		->ContainerPtrToValuePtr<TMap<FName, int32>>(Shipyard)->Add(Alloy, 4);
	FindFProperty<FMapProperty>(Type, TEXT("SettlementManifest"))
		->ContainerPtrToValuePtr<TMap<FName, int32>>(Shipyard)->Add(Alloy, 5);
	Shipyard->FinishSpawning(FTransform::Identity);
	World->GetTimerManager().Tick(0.0f);
	Line->DispatchBeginPlay();
	Clock->DispatchBeginPlay();
	Shipyard->DispatchBeginPlay();

	TestFalse(TEXT("The run starts without a vessel"), Shipyard->HasCompletedVessel());
	TestFalse(TEXT("Construction requires the quoted materials"), Shipyard->TryStartConstruction());
	TestTrue(TEXT("Supply the construction stock"), Inventory->RestoreStock({{Alloy, 3}}));
	TestTrue(TEXT("Start an expedition vessel"), Shipyard->TryStartConstruction());
	TestFalse(TEXT("A duplicate command cannot charge again"), Shipyard->TryStartConstruction());
	TestEqual(TEXT("The yard consumes the quoted amount once"), Inventory->GetStock(Alloy), 1);
	TestFalse(TEXT("The unfinished vessel cannot load cargo"), Shipyard->TryLoadCargo());
	const uint64 StartFrame = GFrameCounter + 1;
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, StartFrame);
		World->GetTimerManager().Tick(0.0f);
	}
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, StartFrame + 1);
		World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds + 0.01f);
	}
	TestFalse(TEXT("One tick is too early"), Shipyard->HasCompletedVessel());
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, StartFrame + 2);
		World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds + 0.01f);
	}
	TestTrue(TEXT("The second shared tick completes construction"), Shipyard->HasCompletedVessel());
	TestFalse(TEXT("Combined cargo cannot be loaded partially"), Shipyard->TryLoadCargo());
	TestEqual(TEXT("Failed loading leaves all stock"), Inventory->GetStock(Alloy), 1);
	TestTrue(TEXT("Provide enough stock for both cargo categories"), Inventory->RestoreStock({{Alloy, 10}}));
	TestTrue(TEXT("Load both manifests"), Shipyard->TryLoadCargo());
	TestFalse(TEXT("Cargo is not charged twice"), Shipyard->TryLoadCargo());
	TestEqual(TEXT("Both manifests debit the stock once"), Inventory->GetStock(Alloy), 1);
	TestFalse(TEXT("Cargo alone cannot depart without a saved crew"), Shipyard->TryDepart());
	const FName Site(TEXT("WestSettlement"));
	TestFalse(TEXT("A vessel in the yard cannot settle"), Shipyard->TryEstablishSettlement(Site));

	const UAssemblyDefinition* Preset = LoadObject<UAssemblyDefinition>(nullptr,
		TEXT("/Game/MechaSRPG/Mecha/Modular/Allied/Presets/DA_Unit_Allied_A_Body_Standard.DA_Unit_Allied_A_Body_Standard"));
	UAssemblyLoadoutSave* Loadout = NewObject<UAssemblyLoadoutSave>();
	TArray<uint8> LoadoutData;
	if (!TestNotNull(TEXT("Allied preset"), Preset) || !Loadout->Capture(*Preset, *Preset)
		|| !UGameplayStatics::SaveGameToMemory(Loadout, LoadoutData))
	{
		return false;
	}
	UHangarRosterSave* Roster = NewObject<UHangarRosterSave>();
	for (const TCHAR* Name : {TEXT("Vanguard"), TEXT("Atlas"), TEXT("Kestrel"), TEXT("Rook"), TEXT("Vale")})
	{
		const FString Path = FString::Printf(TEXT("/Game/MechaSRPG/Pilots/DA_Pilot_%s.DA_Pilot_%s"), Name, Name);
		FHangarSavedMember& Member = Roster->Members.AddDefaulted_GetRef();
		Member.Pilot = LoadObject<UPilotDefinition>(nullptr, *Path);
		Member.Loadout = LoadoutData;
	}
	if (!TestTrue(TEXT("Save a five-pilot roster"), URunCheckpointSave::SaveSection(Roster, RosterSlot, FGuid()))
		|| !TestTrue(TEXT("Embark saved roster"), Shipyard->TryEmbarkHangarRoster())
		|| !TestTrue(TEXT("Depart with crew and cargo"), Shipyard->TryDepart()))
	{
		return false;
	}
	TestTrue(TEXT("Save retreat losses for the departed vessel"),
		AConveyorCheckpoint::RecordExpeditionRetreat(SaveSlot, FGuid()));
	TestTrue(TEXT("Reload the retained cargo from the checkpoint"), Checkpoint->RestoreLogistics());
	TestEqual(TEXT("Retreat leaves base inventory alone"), Inventory->GetStock(Alloy), 1);

	const FName Encounter(TEXT("CentralEncounter"));
	TestFalse(TEXT("A settlement site cannot be recorded as a cleared encounter"),
		AConveyorCheckpoint::RecordExpeditionVictory(SaveSlot, FGuid(), Site));
	TestTrue(TEXT("Record a victory for the departed vessel"),
		AConveyorCheckpoint::RecordExpeditionVictory(SaveSlot, FGuid(), Encounter));
	TestTrue(TEXT("Recording the same victory is idempotent"),
		AConveyorCheckpoint::RecordExpeditionVictory(SaveSlot, FGuid(), Encounter));
	TestTrue(TEXT("Restore the victory before continuing at the shipyard"), Checkpoint->RestoreLogistics());
	TestFalse(TEXT("An unknown site cannot consume the vessel"), Shipyard->TryEstablishSettlement(TEXT("UnknownSite")));
	CheckpointSlot->SetPropertyValue_InContainer(Checkpoint, FString());
	TestFalse(TEXT("A failed checkpoint rolls back settlement"), Shipyard->TryEstablishSettlement(Site));
	TestTrue(TEXT("The vessel remains available after rollback"), Shipyard->HasCompletedVessel());
	CheckpointSlot->SetPropertyValue_InContainer(Checkpoint, SaveSlot);
	if (!TestTrue(TEXT("A departed vessel can establish a settlement"), Shipyard->TryEstablishSettlement(Site)))
	{
		return false;
	}
	TestFalse(TEXT("The settled vessel cannot depart again"), Shipyard->TryDepart());
	TestFalse(TEXT("Repeating the settlement command fails"), Shipyard->TryEstablishSettlement(Site));

	const UConveyorCheckpointSave* Saved = Cast<UConveyorCheckpointSave>(URunCheckpointSave::LoadSection(SaveSlot, FGuid()));
	const FExpeditionSettlement* Settlement = Saved ? Saved->ExpeditionSettlements.Find(Site) : nullptr;
	if (!TestNotNull(TEXT("Settlement is written to the checkpoint"), Settlement))
	{
		return false;
	}
	TestTrue(TEXT("The active vessel and cargo are cleared"), Saved->ExpeditionCompletionTick == INDEX_NONE
		&& Saved->ExpeditionSupplies.IsEmpty() && Saved->ExpeditionSettlementCargo.IsEmpty()
		&& Saved->ExpeditionRoster.IsEmpty() && !Saved->bExpeditionDeparted);
	TestTrue(TEXT("The encounter stays cleared after settlement"), Saved->ClearedExpeditionEncounterSites.Contains(Encounter));
	TestEqual(TEXT("One victory is recorded"), Saved->ClearedExpeditionEncounterSites.Num(), 1);
	TestEqual(TEXT("Supplies follow the vessel"), Settlement->Supplies.FindRef(Alloy), 2);
	TestEqual(TEXT("Construction cargo follows the vessel"), Settlement->ConstructionCargo.FindRef(Alloy), 3);
	const UHangarRosterSave* Garrison = Cast<UHangarRosterSave>(UGameplayStatics::LoadGameFromMemory(Settlement->Garrison));
	if (!TestNotNull(TEXT("Garrison is readable"), Garrison)
		|| !TestEqual(TEXT("Garrison has five members"), Garrison->Members.Num(), Roster->Members.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < Roster->Members.Num(); ++Index)
	{
		TestTrue(TEXT("Garrison preserves pilot and assembly"), Garrison->Members[Index].Pilot == Roster->Members[Index].Pilot
			&& Garrison->Members[Index].Loadout == Roster->Members[Index].Loadout);
	}
	TestTrue(TEXT("Restore settled state from disk"), Checkpoint->RestoreLogistics());
	TestTrue(TEXT("Restock the yard"), Inventory->RestoreStock({{Alloy, 2}}));
	TestTrue(TEXT("Start a second vessel after restoring the settlement"), Shipyard->TryStartConstruction());
	return true;
}
#endif
