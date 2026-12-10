#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Production/ResourceInventoryComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FResourceInventoryTest, "MechaSRPG.Production.Inventory.AtomicExchange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FResourceInventoryTest::RunTest(const FString& Parameters)
{
	UResourceInventoryComponent* Inventory = NewObject<UResourceInventoryComponent>();
	const FName Ore(TEXT("Ore"));
	const FName Fuel(TEXT("Fuel"));
	const FName Alloy(TEXT("Alloy"));
	TestTrue(TEXT("Initial stock can be supplied"), Inventory->TryExchange({}, {{Ore, 6}, {Fuel, 2}}));
	TestFalse(TEXT("Every input is required"), Inventory->TryExchange({{Ore, 2}, {Fuel, 3}}, {{Alloy, 1}}));
	TestEqual(TEXT("Missing fuel does not spend ore"), Inventory->GetStock(Ore), 6);
	TestEqual(TEXT("A failed exchange does not produce alloy"), Inventory->GetStock(Alloy), 0);
	TestTrue(TEXT("A valid cycle can be queued"), Inventory->CanExchange({{Ore, 2}, {Fuel, 1}}, {{Alloy, 1}}));
	TestEqual(TEXT("Queuing leaves inventory unchanged"), Inventory->GetStock(Fuel), 2);
	TestTrue(TEXT("Completion applies all changes"), Inventory->TryExchange({{Ore, 2}, {Fuel, 1}}, {{Alloy, 1}}));
	TestEqual(TEXT("Ore is consumed"), Inventory->GetStock(Ore), 4);
	TestEqual(TEXT("Fuel is consumed"), Inventory->GetStock(Fuel), 1);
	TestEqual(TEXT("Alloy is granted"), Inventory->GetStock(Alloy), 1);
	TestFalse(TEXT("Overflow rejects the whole exchange"), Inventory->TryExchange({{Ore, 2}}, {{Alloy, MAX_int32}}));
	TestEqual(TEXT("Overflow does not spend ore"), Inventory->GetStock(Ore), 4);
	TestFalse(TEXT("Nonpositive resource amounts are invalid"), Inventory->TryExchange({{Ore, 0}}, {{Alloy, 1}}));
	return true;
}
#endif
