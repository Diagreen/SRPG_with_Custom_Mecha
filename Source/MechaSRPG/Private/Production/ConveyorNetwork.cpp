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

bool FConveyorNetwork::AddCell(FIntPoint Location, FIntPoint Incoming, FIntPoint Outgoing)
{
	if (bExchangingWithPort || !IsValidLocation(Location) || !IsCardinal(Incoming) || !IsCardinal(Outgoing)
		|| Incoming == Outgoing * -1 || Cells.Contains(Location))
	{
		return false;
	}
	FCell& Cell = Cells.Add(Location);
	Cell.Incoming = Incoming;
	Cell.Outgoing = Outgoing;
	return true;
}

const FConveyorNetwork::FCell* FConveyorNetwork::FindDownstream(FIntPoint Location, const FCell& Source) const
{
	const FCell* Destination = Cells.Find(Location + Source.Outgoing);
	return Destination && Destination->Incoming == Source.Outgoing ? Destination : nullptr;
}

bool FConveyorNetwork::HasUpstream(FIntPoint Location, const FCell& Destination) const
{
	const FCell* Source = Cells.Find(Location - Destination.Incoming);
	return Source && Source->Outgoing == Destination.Incoming;
}

bool FConveyorNetwork::TryLoadFrom(FIntPoint Location, FName Resource, UResourceInventoryComponent& Source)
{
	FCell* Cell = Cells.Find(Location);
	if (bExchangingWithPort || Resource.IsNone() || !Cell || !Cell->Items[0].IsNone() || HasUpstream(Location, *Cell))
	{
		return false;
	}
	TGuardValue<bool> Exchanging(bExchangingWithPort, true);
	Cell->Items[0] = Resource;
	if (!Source.TryExchange({{Resource, 1}}, {}))
	{
		Cell->Items[0] = NAME_None;
		return false;
	}
	return true;
}

bool FConveyorNetwork::TryUnloadInto(FIntPoint Location, UResourceInventoryComponent& Destination)
{
	FCell* Cell = Cells.Find(Location);
	if (bExchangingWithPort || !Cell || Cell->Items[SlotsPerCell - 1].IsNone() || FindDownstream(Location, *Cell))
	{
		return false;
	}
	TGuardValue<bool> Exchanging(bExchangingWithPort, true);
	FName& OutputItem = Cell->Items[SlotsPerCell - 1];
	const FName Resource = OutputItem;
	OutputItem = NAME_None;
	if (!Destination.TryExchange({}, {{Resource, 1}}))
	{
		OutputItem = Resource;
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
	for (const TPair<FIntPoint, FCell>& Entry : Cells)
	{
		const FCell& Cell = Entry.Value;
		FCell& NextCell = Next.FindChecked(Entry.Key);
		for (int32 Slot = 0; Slot < SlotsPerCell - 1; ++Slot)
		{
			if (!Cell.Items[Slot].IsNone() && Cell.Items[Slot + 1].IsNone())
			{
				NextCell.Items[Slot + 1] = Cell.Items[Slot];
				NextCell.Items[Slot] = NAME_None;
			}
		}
		const FCell* Downstream = FindDownstream(Entry.Key, Cell);
		if (!Cell.Items[SlotsPerCell - 1].IsNone() && Downstream && Downstream->Items[0].IsNone())
		{
			Next.FindChecked(Entry.Key + Cell.Outgoing).Items[0] = Cell.Items[SlotsPerCell - 1];
			NextCell.Items[SlotsPerCell - 1] = NAME_None;
		}
	}
	Cells = MoveTemp(Next);
}

FName FConveyorNetwork::GetItem(FIntPoint Location, int32 Slot) const
{
	const FCell* Cell = Cells.Find(Location);
	return Cell && Slot >= 0 && Slot < SlotsPerCell ? Cell->Items[Slot] : NAME_None;
}
