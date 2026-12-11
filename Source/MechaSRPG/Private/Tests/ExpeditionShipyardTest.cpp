#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/ExpeditionShipyard.h"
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
	AActor* Warehouse = World->SpawnActor<AActor>();
	AExpeditionShipyard* Shipyard = World->SpawnActorDeferred<AExpeditionShipyard>(
		AExpeditionShipyard::StaticClass(), FTransform::Identity);
	if (!TestNotNull(TEXT("Clock"), Clock) || !TestNotNull(TEXT("Warehouse"), Warehouse)
		|| !TestNotNull(TEXT("Shipyard"), Shipyard))
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = NewObject<UResourceInventoryComponent>(Warehouse);
	Warehouse->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	const UClass* Type = AExpeditionShipyard::StaticClass();
	FindFProperty<FObjectPropertyBase>(Type, TEXT("Clock"))->SetObjectPropertyValue_InContainer(Shipyard, Clock);
	FindFProperty<FObjectPropertyBase>(Type, TEXT("StockOwner"))->SetObjectPropertyValue_InContainer(Shipyard, Warehouse);
	FindFProperty<FIntProperty>(Type, TEXT("ConstructionTicks"))->SetPropertyValue_InContainer(Shipyard, 2);
	const FName Alloy(TEXT("Alloy"));
	FindFProperty<FMapProperty>(Type, TEXT("ConstructionCost"))
		->ContainerPtrToValuePtr<TMap<FName, int32>>(Shipyard)->Add(Alloy, 2);
	FindFProperty<FMapProperty>(Type, TEXT("SupplyManifest"))
		->ContainerPtrToValuePtr<TMap<FName, int32>>(Shipyard)->Add(Alloy, 1);
	FindFProperty<FMapProperty>(Type, TEXT("SettlementManifest"))
		->ContainerPtrToValuePtr<TMap<FName, int32>>(Shipyard)->Add(Alloy, 1);
	Shipyard->FinishSpawning(FTransform::Identity);
	World->GetTimerManager().Tick(0.0f);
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
	TestTrue(TEXT("Provide enough stock for both cargo categories"), Inventory->RestoreStock({{Alloy, 3}}));
	TestTrue(TEXT("Load both manifests"), Shipyard->TryLoadCargo());
	TestFalse(TEXT("Cargo is not charged twice"), Shipyard->TryLoadCargo());
	TestEqual(TEXT("Both manifests debit the stock once"), Inventory->GetStock(Alloy), 1);
	TestFalse(TEXT("Cargo alone cannot depart without a saved crew"), Shipyard->TryDepart());
	return true;
}
#endif
