#pragma once

#include "Components/ActorComponent.h"
#include "ResourceInventoryComponent.generated.h"

class UResourceInventoryComponent;

struct FResourceInventoryExchange
{
	UResourceInventoryComponent* Inventory;
	const TMap<FName, int32>& Inputs;
	const TMap<FName, int32>& Outputs;
};

struct FResourceInventoryRestore
{
	UResourceInventoryComponent* Inventory;
	const TMap<FName, int32>& Stock;
};

DECLARE_MULTICAST_DELEGATE(FResourceStockChangedSignature);

UCLASS(ClassGroup = (Production), meta = (BlueprintSpawnableComponent))
class MECHASRPG_API UResourceInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Production|Inventory")
	int32 GetStock(FName Resource) const;

	bool CanExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs) const;

	const TMap<FName, int32>& GetStockSnapshot() const { return Stock; }
	bool RestoreStock(const TMap<FName, int32>& Snapshot);
	bool CanRestoreStock(const TMap<FName, int32>& Snapshot) const;
	static bool CanRestoreAll(TConstArrayView<FResourceInventoryRestore> Restores);
	static bool TryRestoreAll(TConstArrayView<FResourceInventoryRestore> Restores);
	static bool TryApplyExchanges(TConstArrayView<FResourceInventoryExchange> Exchanges);

	// Applies all inputs and outputs together, or leaves stock unchanged.
	UFUNCTION(BlueprintCallable, Category = "Production|Inventory")
	bool TryExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs);

	FResourceStockChangedSignature OnStockChanged;

protected:
	virtual void BeginPlay() override;

private:
	bool BuildExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs, TMap<FName, int32>& Result) const;
	bool HasCapacityFor(const TMap<FName, int32>& Candidate) const;

	UPROPERTY(EditAnywhere, Category = "Production|Inventory")
	TMap<FName, int32> StartingStock;

	UPROPERTY(EditAnywhere, Category = "Production|Inventory", meta = (ClampMin = "0"))
	int32 MaximumUnits = 0;

	UPROPERTY(Transient)
	TMap<FName, int32> Stock;
};
