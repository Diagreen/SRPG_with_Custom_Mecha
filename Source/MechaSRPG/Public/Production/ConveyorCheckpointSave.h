#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Outpost/ExpeditionSettlement.h"
#include "ConveyorCheckpointSave.generated.h"

class UProductionRecipe;

USTRUCT()
struct FConveyorSavedSlot
{
	GENERATED_BODY()

	UPROPERTY()
	FName Resource;

	UPROPERTY()
	FIntPoint Incoming = FIntPoint::ZeroValue;
};

USTRUCT()
struct FConveyorSavedCell
{
	GENERATED_BODY()

	UPROPERTY()
	FIntPoint Location = FIntPoint::ZeroValue;

	UPROPERTY()
	TArray<FIntPoint> Incoming;

	UPROPERTY()
	TArray<FIntPoint> Outgoing;

	UPROPERTY()
	TArray<FConveyorSavedSlot> Slots;

	UPROPERTY()
	uint8 NextInput = 0;

	UPROPERTY()
	uint8 NextOutput = 0;
};

USTRUCT()
struct FConveyorSavedLine
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FConveyorSavedCell> Cells;

	UPROPERTY()
	FName Supply;

	UPROPERTY()
	FName Delivery;

	UPROPERTY()
	FName Resource;

	UPROPERTY()
	FIntPoint Entry = FIntPoint::ZeroValue;

	UPROPERTY()
	FIntPoint Exit = FIntPoint::ZeroValue;

	UPROPERTY()
	float SecondsRemaining = 0;
};

USTRUCT()
struct FConveyorSavedProcessor
{
	GENERATED_BODY()

	UPROPERTY()
	TSoftObjectPtr<UProductionRecipe> Recipe;

	UPROPERTY()
	FName ReturnOwner;

	UPROPERTY()
	FName ReturnComponent;

	UPROPERTY()
	TMap<FName, int32> Input;

	UPROPERTY()
	TMap<FName, int32> Output;

	UPROPERTY()
	float SecondsRemaining = 0;
};

USTRUCT()
struct FConveyorSavedWarehouse
{
	GENERATED_BODY()

	UPROPERTY()
	FName InventoryOwner;

	UPROPERTY()
	TMap<FName, int32> Stock;
};

UCLASS()
class MECHASRPG_API UConveyorCheckpointSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Version = 1;

	UPROPERTY()
	FName Map;

	UPROPERTY()
	TMap<FName, FConveyorSavedLine> Lines;

	UPROPERTY()
	TMap<FName, FConveyorSavedProcessor> Processors;

	UPROPERTY()
	TMap<FName, FConveyorSavedWarehouse> Warehouses;

	UPROPERTY()
	TArray<uint8> BaseCheckpoint;

	UPROPERTY()
	FConveyorSavedWarehouse CoreSupply;

	UPROPERTY()
	int64 ExpeditionCompletionTick = INDEX_NONE;

	UPROPERTY()
	TMap<FName, int32> ExpeditionSupplies;

	UPROPERTY()
	TMap<FName, int32> ExpeditionSettlementCargo;

	UPROPERTY()
	TArray<uint8> ExpeditionRoster;

	UPROPERTY()
	bool bExpeditionDeparted = false;

	UPROPERTY()
	TMap<FName, FExpeditionSettlement> ExpeditionSettlements;

	UPROPERTY()
	TSet<FName> ClearedExpeditionEncounterSites;
};
