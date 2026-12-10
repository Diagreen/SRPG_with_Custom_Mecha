#include "Production/ConveyorNetwork.h"

#include "Production/ResourceInventoryComponent.h"

namespace
{
	bool IsCardinal(FIntPoint Direction)
	{
		return (Direction.X == 0 && (Direction.Y == 1 || Direction.Y == -1))
			|| (Direction.Y == 0 && (Direction.X == 1 || Direction.X == -1));
	}

	// Every stored coordinate has room for a one-cell neighbor in all directions.
	bool IsValidLocation(FIntPoint Location)
	{
		return Location.X > MIN_int32 && Location.X < MAX_int32
			&& Location.Y > MIN_int32 && Location.Y < MAX_int32;
	}
}

bool FConveyorNetwork::AddCell(FIntPoint Location, FIntPoint Incoming, FIntPoint Outgoing,
	FIntPoint OtherIncoming, FIntPoint OtherOutgoing)
{
	const bool bMerge = OtherIncoming != FIntPoint::ZeroValue;
	const bool bSplit = OtherOutgoing != FIntPoint::ZeroValue;
	if (bExchangingWithPort || !IsValidLocation(Location) || !IsCardinal(Incoming) || !IsCardinal(Outgoing)
		|| Incoming == Outgoing * -1 || Cells.Contains(Location)
		|| (bMerge && (!IsCardinal(OtherIncoming) || OtherIncoming == Incoming || OtherIncoming == Outgoing * -1))
		|| (bSplit && (!IsCardinal(OtherOutgoing) || OtherOutgoing == Outgoing
			|| OtherOutgoing == Incoming * -1 || OtherOutgoing == OtherIncoming * -1)))
	{
		return false;
	}
	FCell& Cell = Cells.Add(Location);
	Cell.Incoming[0] = Incoming;
	Cell.Incoming[1] = OtherIncoming;
	Cell.Outgoing[0] = Outgoing;
	Cell.Outgoing[1] = OtherOutgoing;
	Cell.InputCount = bMerge ? 2 : 1;
	Cell.OutputCount = bSplit ? 2 : 1;
	return true;
}

int32 FConveyorNetwork::FCell::InputIndex(FIntPoint Direction) const
{
	for (int32 Index = 0; Index < InputCount; ++Index)
	{
		if (Incoming[Index] == Direction)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 FConveyorNetwork::FCell::OutputIndex(FIntPoint Direction) const
{
	for (int32 Index = 0; Index < OutputCount; ++Index)
	{
		if (Outgoing[Index] == Direction)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 FConveyorNetwork::ChooseOutput(FIntPoint Location, const FCell& Source) const
{
	for (int32 Offset = 0; Offset < Source.OutputCount; ++Offset)
	{
		const int32 Index = (Source.PreferredOutput + Offset) % Source.OutputCount;
		const FIntPoint Direction = Source.Outgoing[Index];
		const FCell* Destination = Cells.Find(Location + Direction);
		if (Destination && Destination->Items[0].Resource.IsNone() && Destination->InputIndex(Direction) != INDEX_NONE)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 FConveyorNetwork::CountDownstream(FIntPoint Location, const FCell& Source) const
{
	int32 Connected = 0;
	for (int32 Index = 0; Index < Source.OutputCount; ++Index)
	{
		const FIntPoint Direction = Source.Outgoing[Index];
		const FCell* Destination = Cells.Find(Location + Direction);
		if (Destination && Destination->InputIndex(Direction) != INDEX_NONE)
		{
			++Connected;
		}
	}
	return Connected;
}

bool FConveyorNetwork::HasUpstream(FIntPoint Location, const FCell& Destination) const
{
	for (int32 Index = 0; Index < Destination.InputCount; ++Index)
	{
		const FIntPoint Direction = Destination.Incoming[Index];
		const FCell* Source = Cells.Find(Location - Direction);
		if (Source && Source->OutputIndex(Direction) != INDEX_NONE)
		{
			return true;
		}
	}
	return false;
}

bool FConveyorNetwork::TryLoadFrom(FIntPoint Location, FName Resource, UResourceInventoryComponent& Source)
{
	FCell* Cell = Cells.Find(Location);
	if (bExchangingWithPort || Resource.IsNone() || !Cell || Cell->InputCount != 1
		|| !Cell->Items[0].Resource.IsNone() || HasUpstream(Location, *Cell))
	{
		return false;
	}
	TGuardValue<bool> Exchanging(bExchangingWithPort, true);
	Cell->Items[0] = {Resource, Cell->Incoming[0]};
	if (!Source.TryExchange({{Resource, 1}}, {}))
	{
		Cell->Items[0] = {};
		return false;
	}
	return true;
}

bool FConveyorNetwork::TryUnloadInto(FIntPoint Location, UResourceInventoryComponent& Destination)
{
	FCell* Cell = Cells.Find(Location);
	if (bExchangingWithPort || !Cell || Cell->OutputCount != 1
		|| Cell->Items[SlotsPerCell - 1].Resource.IsNone() || CountDownstream(Location, *Cell) != 0)
	{
		return false;
	}
	TGuardValue<bool> Exchanging(bExchangingWithPort, true);
	FSlot& OutputItem = Cell->Items[SlotsPerCell - 1];
	const FSlot Item = OutputItem;
	OutputItem = {};
	if (!Destination.TryExchange({}, {{Item.Resource, 1}}))
	{
		OutputItem = Item;
		return false;
	}
	return true;
}

void FConveyorNetwork::Advance()
{
	if (bExchangingWithPort)
	{
		return;
	}
	// Read the old slots throughout the tick so a transfer never depends on cell registration order.
	FCellMap Next = Cells;
	struct FTransfer
	{
		FIntPoint Source;
		int32 OutputIndex;
		int32 InputIndex;
	};
	TMap<FIntPoint, FTransfer> Transfers;
	for (const TPair<FIntPoint, FCell>& Entry : Cells)
	{
		const FCell& Cell = Entry.Value;
		FCell& NextCell = Next.FindChecked(Entry.Key);
		for (int32 Slot = 0; Slot < SlotsPerCell - 1; ++Slot)
		{
			if (!Cell.Items[Slot].Resource.IsNone() && Cell.Items[Slot + 1].Resource.IsNone())
			{
				NextCell.Items[Slot + 1] = Cell.Items[Slot];
				NextCell.Items[Slot] = {};
			}
		}
		if (Cell.Items[SlotsPerCell - 1].Resource.IsNone())
		{
			continue;
		}
		const int32 Output = ChooseOutput(Entry.Key, Cell);
		if (Output == INDEX_NONE)
		{
			continue;
		}
		const FIntPoint Direction = Cell.Outgoing[Output];
		const FIntPoint DestinationLocation = Entry.Key + Direction;
		const FCell& Destination = Cells.FindChecked(DestinationLocation);
		const int32 Input = Destination.InputIndex(Direction);
		if (!Transfers.Contains(DestinationLocation) || Input == Destination.PreferredInput)
		{
			Transfers.Add(DestinationLocation, FTransfer{Entry.Key, Output, Input});
		}
	}
	for (const TPair<FIntPoint, FTransfer>& Entry : Transfers)
	{
		const FTransfer& Transfer = Entry.Value;
		FCell& Source = Next.FindChecked(Transfer.Source);
		FCell& Destination = Next.FindChecked(Entry.Key);
		Destination.Items[0] = {Source.Items[SlotsPerCell - 1].Resource, Source.Outgoing[Transfer.OutputIndex]};
		Source.Items[SlotsPerCell - 1] = {};
		Source.PreferredOutput = (Transfer.OutputIndex + 1) % Source.OutputCount;
		Destination.PreferredInput = (Transfer.InputIndex + 1) % Destination.InputCount;
	}
	Cells = MoveTemp(Next);
}

FName FConveyorNetwork::GetItem(FIntPoint Location, int32 Slot) const
{
	const FCell* Cell = Cells.Find(Location);
	return Cell && Slot >= 0 && Slot < SlotsPerCell ? Cell->Items[Slot].Resource : NAME_None;
}

FIntPoint FConveyorNetwork::GetItemDirection(FIntPoint Location, int32 Slot) const
{
	const FCell* Cell = Cells.Find(Location);
	if (!Cell || Slot < 0 || Slot >= SlotsPerCell)
	{
		return FIntPoint::ZeroValue;
	}
	if (Slot < SlotsPerCell / 2)
	{
		return Cell->Items[Slot].Incoming;
	}
	const int32 Output = ChooseOutput(Location, *Cell);
	return Cell->Outgoing[Output == INDEX_NONE ? Cell->PreferredOutput : Output];
}

bool FConveyorNetwork::IsExternalPort(FIntPoint Location, bool bSupply) const
{
	const FCell* Cell = Cells.Find(Location);
	return Cell && (bSupply ? Cell->InputCount == 1 && !HasUpstream(Location, *Cell)
		: Cell->OutputCount == 1 && CountDownstream(Location, *Cell) == 0);
}

EConveyorOutputState FConveyorNetwork::GetOutputState(FIntPoint Location) const
{
	const FCell* Cell = Cells.Find(Location);
	const int32 Connected = Cell ? CountDownstream(Location, *Cell) : 0;
	if (Connected == 0)
	{
		return EConveyorOutputState::Unconnected;
	}
	if (Connected < Cell->OutputCount)
	{
		return EConveyorOutputState::PartiallyConnected;
	}
	return !Cell->Items[SlotsPerCell - 1].Resource.IsNone() && ChooseOutput(Location, *Cell) == INDEX_NONE
		? EConveyorOutputState::Blocked : EConveyorOutputState::Clear;
}
