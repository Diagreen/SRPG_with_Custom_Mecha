#pragma once

#include "CoreMinimal.h"

class UResourceInventoryComponent;
struct FConveyorSavedCell;

enum class EConveyorOutputState : uint8
{
	Unconnected,
	PartiallyConnected,
	Clear,
	Blocked
};

// Each cell advances at most one slot per tick in its direction of travel.
class MECHASRPG_API FConveyorNetwork
{
public:
	static constexpr int32 SlotsPerCell = 4;

	bool AddCell(FIntPoint Location, FIntPoint Incoming, FIntPoint Outgoing,
		FIntPoint OtherIncoming = FIntPoint::ZeroValue, FIntPoint OtherOutgoing = FIntPoint::ZeroValue);
	bool TryLoadFrom(FIntPoint Location, FName Resource, UResourceInventoryComponent& Source);
	bool TryUnloadInto(FIntPoint Location, UResourceInventoryComponent& Destination);
	int32 Advance();
	FName GetItem(FIntPoint Location, int32 Slot) const;
	FIntPoint GetItemDirection(FIntPoint Location, int32 Slot) const;
	bool IsExternalPort(FIntPoint Location, bool bSupply) const;
	EConveyorOutputState GetOutputState(FIntPoint Location) const;
	void CaptureCells(TArray<FConveyorSavedCell>& SavedCells) const;
	bool RestoreCells(const TArray<FConveyorSavedCell>& SavedCells);

private:
	struct FSlot
	{
		FName Resource;
		FIntPoint Incoming = FIntPoint::ZeroValue;
	};

	struct FCell
	{
		FIntPoint Incoming[2] = {};
		FIntPoint Outgoing[2] = {};
		FSlot Items[SlotsPerCell] = {};
		uint8 InputCount = 1;
		uint8 OutputCount = 1;
		uint8 PreferredInput = 0;
		uint8 PreferredOutput = 0;
		bool bAdvancedInFullLoop = false;

		int32 InputIndex(FIntPoint Direction) const;
		int32 OutputIndex(FIntPoint Direction) const;
	};

	using FCellMap = TMap<FIntPoint, FCell>;

	int32 ChooseOutput(FIntPoint Location, const FCell& Source) const;
	int32 CountDownstream(FIntPoint Location, const FCell& Source) const;
	bool HasUpstream(FIntPoint Location, const FCell& Destination) const;

	int32 AdvanceFullLoops(FCellMap& Next) const;

	FCellMap Cells;
	bool bExchangingWithPort = false;
};
