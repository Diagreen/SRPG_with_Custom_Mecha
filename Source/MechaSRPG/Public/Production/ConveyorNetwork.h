#pragma once

#include "CoreMinimal.h"

class UResourceInventoryComponent;

// Each cell advances at most one slot per tick in its direction of travel.
class MECHASRPG_API FConveyorNetwork
{
public:
	static constexpr int32 SlotsPerCell = 4;

	bool AddCell(FIntPoint Location, FIntPoint Incoming, FIntPoint Outgoing);
	bool TryLoadFrom(FIntPoint Location, FName Resource, UResourceInventoryComponent& Source);
	bool TryUnloadInto(FIntPoint Location, UResourceInventoryComponent& Destination);
	void Advance();
	FName GetItem(FIntPoint Location, int32 Slot) const;

private:
	struct FCell
	{
		FIntPoint Incoming = FIntPoint::ZeroValue;
		FIntPoint Outgoing = FIntPoint::ZeroValue;
		FName Items[SlotsPerCell] = {};
	};

	using FCellMap = TMap<FIntPoint, FCell>;

	const FCell* FindDownstream(FIntPoint Location, const FCell& Source) const;
	bool HasUpstream(FIntPoint Location, const FCell& Destination) const;

	FCellMap Cells;
	bool bExchangingWithPort = false;
};
