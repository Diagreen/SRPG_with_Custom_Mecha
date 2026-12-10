#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Production/ConveyorNetwork.h"
#include "Production/ResourceInventoryComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConveyorRoutingTest, "MechaSRPG.Logistics.StraightCornerAndPorts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FConveyorRoutingTest::RunTest(const FString& Parameters)
{
	FConveyorNetwork Belt;
	const FIntPoint East(1, 0);
	const FIntPoint North(0, 1);
	const FIntPoint Entry(0, 0);
	const FIntPoint Corner(1, 0);
	const FIntPoint Exit(1, 1);
	const FName Ore(TEXT("Ore"));
	UResourceInventoryComponent* Mine = NewObject<UResourceInventoryComponent>();
	UResourceInventoryComponent* Workshop = NewObject<UResourceInventoryComponent>();
	Mine->TryExchange({}, {{Ore, 2}});

	TestTrue(TEXT("Place the exit first"), Belt.AddCell(Exit, North, North));
	TestTrue(TEXT("Place the corner"), Belt.AddCell(Corner, East, North));
	TestTrue(TEXT("Place the straight input"), Belt.AddCell(Entry, East, East));
	TestFalse(TEXT("A position cannot be occupied twice"), Belt.AddCell(Entry, North, North));
	TestFalse(TEXT("A belt cannot return toward its input"), Belt.AddCell(FIntPoint(2, 2), East, East * -1));
	TestFalse(TEXT("A facility cannot load onto an already connected belt input"),
		Belt.TryLoadFrom(Corner, Ore, *Mine));
	bool bCallbackObservedTransfer = false;
	const FDelegateHandle StockChanged = Mine->OnStockChanged.AddLambda([&]
	{
		bCallbackObservedTransfer = true;
		TestEqual(TEXT("Inventory observer sees the loaded item"), Belt.GetItem(Entry, 0), Ore);
		TestEqual(TEXT("Inventory observer sees the debit"), Mine->GetStock(Ore), 1);
		Belt.Advance();
		TestEqual(TEXT("An inventory observer cannot advance an in-flight exchange"), Belt.GetItem(Entry, 0), Ore);
	});
	TestTrue(TEXT("Mine loads the free input"), Belt.TryLoadFrom(Entry, Ore, *Mine));
	Mine->OnStockChanged.Remove(StockChanged);
	TestTrue(TEXT("Inventory commit notified observers"), bCallbackObservedTransfer);
	TestEqual(TEXT("The mine loses exactly one unit"), Mine->GetStock(Ore), 1);

	Belt.Advance();
	TestEqual(TEXT("One tick moves one slot"), Belt.GetItem(Entry, 1), Ore);
	TestEqual(TEXT("An item cannot skip a slot"), Belt.GetItem(Entry, 2), NAME_None);
	for (int32 Tick = 1; Tick < 4; ++Tick)
	{
		Belt.Advance();
	}
	TestEqual(TEXT("The straight cell feeds the corner"), Belt.GetItem(Corner, 0), Ore);
	for (int32 Tick = 4; Tick < 11; ++Tick)
	{
		Belt.Advance();
	}
	TestEqual(TEXT("The corner feeds the exit in its new direction"), Belt.GetItem(Exit, 3), Ore);
	TestTrue(TEXT("The workshop takes the item from the free output"), Belt.TryUnloadInto(Exit, *Workshop));
	TestEqual(TEXT("The workshop gains one item, with no duplicate transfer"), Workshop->GetStock(Ore), 1);
	TestEqual(TEXT("The exit slot is freed"), Belt.GetItem(Exit, 3), NAME_None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConveyorBackpressureTest, "MechaSRPG.Logistics.Backpressure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FConveyorBackpressureTest::RunTest(const FString& Parameters)
{
	FConveyorNetwork Belt;
	const FIntPoint East(1, 0);
	const FIntPoint North(0, 1);
	const FIntPoint Entry(0, 0);
	const FName Ore(TEXT("Ore"));
	UResourceInventoryComponent* Mine = NewObject<UResourceInventoryComponent>();
	UResourceInventoryComponent* Warehouse = NewObject<UResourceInventoryComponent>();
	Mine->TryExchange({}, {{Ore, 5}});
	Warehouse->TryExchange({}, {{Ore, MAX_int32}});
	TestTrue(TEXT("Place belt entry"), Belt.AddCell(Entry, East, East));
	TestTrue(TEXT("An adjacent belt may face a different way"), Belt.AddCell(East, North, North));
	for (int32 Item = 0; Item < FConveyorNetwork::SlotsPerCell; ++Item)
	{
		TestTrue(TEXT("Load into a free entry slot"), Belt.TryLoadFrom(Entry, Ore, *Mine));
		for (int32 Tick = 0; Tick < FConveyorNetwork::SlotsPerCell; ++Tick)
		{
			Belt.Advance();
		}
	}
	TestEqual(TEXT("Misaligned neighbor receives nothing"), Belt.GetItem(East, 0), NAME_None);
	TestFalse(TEXT("Full destination refuses the output"), Belt.TryUnloadInto(Entry, *Warehouse));
	TestEqual(TEXT("Rejected output leaves the item in place"), Belt.GetItem(Entry, 3), Ore);
	TestFalse(TEXT("A full input refuses another item"), Belt.TryLoadFrom(Entry, Ore, *Mine));
	TestEqual(TEXT("Backpressure leaves unused material at the source"), Mine->GetStock(Ore), 1);
	Warehouse->TryExchange({{Ore, 1}}, {});
	TestTrue(TEXT("Output resumes after capacity becomes available"), Belt.TryUnloadInto(Entry, *Warehouse));
	Belt.Advance();
	TestEqual(TEXT("The next item advances into the free exit"), Belt.GetItem(Entry, 3), Ore);
	return true;
}

#endif
