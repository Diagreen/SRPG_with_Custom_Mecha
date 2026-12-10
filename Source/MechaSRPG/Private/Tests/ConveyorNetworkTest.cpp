#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
#include "Production/ConveyorCheckpointSave.h"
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
	TestTrue(TEXT("Facing the wrong neighbor reports an open connection"),
		Belt.GetOutputState(Entry) == EConveyorOutputState::Unconnected);
	TestTrue(TEXT("An unconnected straight end can be used as a facility port"), Belt.IsExternalPort(Entry, false));
	TestFalse(TEXT("Full destination refuses the output"), Belt.TryUnloadInto(Entry, *Warehouse));
	TestEqual(TEXT("Rejected output leaves the item in place"), Belt.GetItem(Entry, 3), Ore);
	TestFalse(TEXT("A full input refuses another item"), Belt.TryLoadFrom(Entry, Ore, *Mine));
	TestEqual(TEXT("Backpressure leaves unused material at the source"), Mine->GetStock(Ore), 1);
	Warehouse->TryExchange({{Ore, 1}}, {});
	TestTrue(TEXT("Output resumes after capacity becomes available"), Belt.TryUnloadInto(Entry, *Warehouse));
	Belt.Advance();
	TestEqual(TEXT("The next item advances into the free exit"), Belt.GetItem(Entry, 3), Ore);

	FConveyorNetwork Connected;
	Mine->TryExchange({}, {{Ore, 10}});
	Connected.AddCell(Entry, East, East);
	Connected.AddCell(East, East, East);
	TestFalse(TEXT("Internal exit is not an external port"), Connected.IsExternalPort(Entry, false));
	TestTrue(TEXT("Empty connected route is clear"), Connected.GetOutputState(Entry) == EConveyorOutputState::Clear);
	for (int32 Tick = 0; Tick < 30; ++Tick)
	{
		Connected.TryLoadFrom(Entry, Ore, *Mine);
		Connected.Advance();
	}
	TestTrue(TEXT("Downstream congestion is distinct from disconnection"),
		Connected.GetOutputState(Entry) == EConveyorOutputState::Blocked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConveyorJunctionTest, "MechaSRPG.Logistics.SplitAndMerge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FConveyorJunctionTest::RunTest(const FString& Parameters)
{
	const FIntPoint East(1, 0);
	const FIntPoint North(0, 1);
	const FIntPoint Junction(0, 0);
	const FName Ore(TEXT("Ore"));
	const FName Alloy(TEXT("Alloy"));
	UResourceInventoryComponent* Source = NewObject<UResourceInventoryComponent>();
	UResourceInventoryComponent* Output = NewObject<UResourceInventoryComponent>();
	Source->TryExchange({}, {{Ore, 4}});

	FConveyorNetwork Split;
	TestTrue(TEXT("Create a two-output splitter"), Split.AddCell(Junction, East, East, FIntPoint::ZeroValue, North));
	TestTrue(TEXT("Connect the east branch"), Split.AddCell(East, East, East));
	TestTrue(TEXT("Connect the north branch"), Split.AddCell(North, North, North));
	TArray<FIntPoint> Destinations;
	for (int32 Tick = 0; Tick < 25; ++Tick)
	{
		Split.TryLoadFrom(Junction, Ore, *Source);
		Split.Advance();
		for (const FIntPoint Branch : {East, North})
		{
			if (Split.TryUnloadInto(Branch, *Output))
			{
				Destinations.Add(Branch);
			}
		}
	}
	const TArray<FIntPoint> ExpectedDestinations{East, North, East, North};
	TestTrue(TEXT("Open branches alternate"), Destinations == ExpectedDestinations);
	TestEqual(TEXT("All four items arrive exactly once"), Output->GetStock(Ore), 4);

	FConveyorNetwork BlockedSplit;
	TestTrue(TEXT("Create an east output before its splitter"), BlockedSplit.AddCell(East, East, East));
	Source->TryExchange({}, {{Ore, 6}});
	for (int32 Item = 0; Item < 4; ++Item)
	{
		TestTrue(TEXT("Fill the east output"), BlockedSplit.TryLoadFrom(East, Ore, *Source));
		for (int32 Tick = 0; Tick < 4; ++Tick)
		{
			BlockedSplit.Advance();
		}
	}
	BlockedSplit.AddCell(Junction, East, East, FIntPoint::ZeroValue, North);
	TestTrue(TEXT("An open branch does not hide the other arm's disconnection"),
		BlockedSplit.GetOutputState(Junction) == EConveyorOutputState::PartiallyConnected);
	BlockedSplit.AddCell(North, North, North);
	for (int32 Tick = 0; Tick < 20; ++Tick)
	{
		BlockedSplit.TryLoadFrom(Junction, Ore, *Source);
		BlockedSplit.Advance();
		BlockedSplit.TryUnloadInto(North, *Output);
	}
	TestEqual(TEXT("Blocked preferred branch does not stop the open branch"), Output->GetStock(Ore), 6);
	TestEqual(TEXT("The full branch retains its original item"), BlockedSplit.GetItem(East, 0), Ore);

	FConveyorNetwork Merge;
	const FIntPoint West = East * -1;
	const FIntPoint South = North * -1;
	Merge.AddCell(South, North, North);
	Merge.AddCell(West, East, East);
	TestTrue(TEXT("Create a two-input merger"), Merge.AddCell(Junction, East, East, North));
	Source->TryExchange({}, {{Ore, 3}, {Alloy, 3}});
	TArray<FName> Merged;
	for (int32 Tick = 0; Tick < 40; ++Tick)
	{
		Merge.TryLoadFrom(West, Ore, *Source);
		Merge.TryLoadFrom(South, Alloy, *Source);
		Merge.Advance();
		const FName Item = Merge.GetItem(Junction, 3);
		if (Merge.TryUnloadInto(Junction, *Output))
		{
			Merged.Add(Item);
		}
	}
	const TArray<FName> ExpectedMerge{Ore, Alloy, Ore, Alloy, Ore, Alloy};
	TestTrue(TEXT("Competing inputs alternate without loss or duplication"), Merged == ExpectedMerge);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConveyorCheckpointCellsTest, "MechaSRPG.Logistics.BeltCheckpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FConveyorCheckpointCellsTest::RunTest(const FString& Parameters)
{
	const FIntPoint Junction = FIntPoint::ZeroValue;
	const FIntPoint East(1, 0);
	const FIntPoint North(0, 1);
	const FName Ore(TEXT("Ore"));
	const auto BuildLine = [&](FConveyorNetwork& Belt)
	{
		Belt.AddCell(Junction, East, East, FIntPoint::ZeroValue, North);
		Belt.AddCell(East, East, East);
		Belt.AddCell(North, North, North);
	};
	FConveyorNetwork Original;
	BuildLine(Original);
	UResourceInventoryComponent* Source = NewObject<UResourceInventoryComponent>();
	Source->TryExchange({}, {{Ore, 2}});
	for (int32 Tick = 0; Tick < 6; ++Tick)
	{
		Original.TryLoadFrom(Junction, Ore, *Source);
		Original.Advance();
	}
	UConveyorCheckpointSave* Saved = NewObject<UConveyorCheckpointSave>();
	const FName BeltId(TEXT("TestBelt"));
	Original.CaptureCells(Saved->Lines.Add(BeltId).Cells);
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Serialize a belt checkpoint"), UGameplayStatics::SaveGameToMemory(Saved, Bytes)))
	{
		return false;
	}
	UConveyorCheckpointSave* Loaded = Cast<UConveyorCheckpointSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (!TestNotNull(TEXT("Deserialize a belt checkpoint"), Loaded))
	{
		return false;
	}
	FConveyorNetwork Restored;
	BuildLine(Restored);
	TArray<FConveyorSavedCell>& SavedCells = Loaded->Lines.FindChecked(BeltId).Cells;
	TestTrue(TEXT("Restore occupied slots and junction state"), Restored.RestoreCells(SavedCells));

	const int32 OutputBefore = SavedCells[0].NextOutput;
	SavedCells[0].NextOutput = 255;
	TestFalse(TEXT("A corrupt junction rejects the entire snapshot"), Restored.RestoreCells(SavedCells));
	SavedCells[0].NextOutput = OutputBefore;

	for (int32 Tick = 0; Tick < 12; ++Tick)
	{
		for (const FIntPoint Cell : {Junction, East, North})
		{
			for (int32 Slot = 0; Slot < FConveyorNetwork::SlotsPerCell; ++Slot)
			{
				TestEqual(TEXT("Restored execution matches uninterrupted execution"),
					Restored.GetItem(Cell, Slot), Original.GetItem(Cell, Slot));
				TestEqual(TEXT("Restored route matches uninterrupted execution"),
					Restored.GetItemDirection(Cell, Slot), Original.GetItemDirection(Cell, Slot));
			}
		}
		Original.Advance();
		Restored.Advance();
	}
	TestEqual(TEXT("First item remains in east delivery slot"), Restored.GetItem(East, 3), Ore);
	TestEqual(TEXT("Second item resumes at the next branch"), Restored.GetItem(North, 3), Ore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConveyorFullLoopTest, "MechaSRPG.Logistics.FullLoop500Cells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FConveyorFullLoopTest::RunTest(const FString& Parameters)
{
	constexpr int32 Width = 25;
	constexpr int32 Height = 20;
	TArray<FIntPoint> Route;
	for (int32 X = 0; X < Width; ++X)
	{
		Route.Emplace(X, 0);
	}
	for (int32 Y = 1; Y < Height; ++Y)
	{
		for (int32 X = 1; X < Width; ++X)
		{
			Route.Emplace(Y % 2 ? Width - X : X, Y);
		}
	}
	for (int32 Y = Height - 1; Y > 0; --Y)
	{
		Route.Emplace(0, Y);
	}

	FConveyorNetwork Conveyor;
	const int32 CellCount = Route.Num();
	const int32 SlotCount = FConveyorNetwork::SlotsPerCell;
	const int32 ItemCount = CellCount * SlotCount;
	TestEqual(TEXT("Fixture has 500 belt cells"), CellCount, 500);
	TestEqual(TEXT("Fixture has 2,000 item slots"), ItemCount, 2000);
	TMap<FIntPoint, int32> RouteIndices;
	for (int32 Index = 0; Index < CellCount; ++Index)
	{
		const FIntPoint Location = Route[Index];
		const FIntPoint Previous = Route[(Index + CellCount - 1) % CellCount];
		const FIntPoint Next = Route[(Index + 1) % CellCount];
		if (!TestTrue(TEXT("Route contains a valid directed cell"), Conveyor.AddCell(Location, Location - Previous, Next - Location)))
		{
			return false;
		}
		RouteIndices.Add(Location, Index);
	}
	const auto ItemName = [](int32 Index) { return FName(*FString::Printf(TEXT("Cargo_%d"), Index)); };
	TArray<FConveyorSavedCell> State;
	Conveyor.CaptureCells(State);
	for (FConveyorSavedCell& Cell : State)
	{
		const int32 Offset = RouteIndices.FindChecked(Cell.Location) * SlotCount;
		for (int32 Slot = 0; Slot < SlotCount; ++Slot)
		{
			Cell.Slots[Slot] = {ItemName(Offset + Slot), Cell.Incoming[0]};
		}
	}
	if (!TestTrue(TEXT("Saturated route restores all cargo"), Conveyor.RestoreCells(State)))
	{
		return false;
	}
	for (int32 Tick = 1; Tick <= 2; ++Tick)
	{
		TestEqual(TEXT("All 2,000 items advance on the same tick"), Conveyor.Advance(), ItemCount);
		for (const FIntPoint Location : Route)
		{
			if (!TestTrue(TEXT("A moving saturated cell is clear"), Conveyor.GetOutputState(Location) == EConveyorOutputState::Clear))
			{
				return false;
			}
		}
		for (int32 Index = 0; Index < ItemCount; ++Index)
		{
			const int32 Expected = (Index + ItemCount - Tick) % ItemCount;
			if (!TestEqual(TEXT("Cargo moves exactly one slot without duplication"),
				Conveyor.GetItem(Route[Index / SlotCount], Index % SlotCount), ItemName(Expected)))
			{
				return false;
			}
		}
	}
	return true;
}

#endif
