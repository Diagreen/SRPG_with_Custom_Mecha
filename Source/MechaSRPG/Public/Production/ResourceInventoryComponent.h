#pragma once

#include "Components/ActorComponent.h"
#include "ResourceInventoryComponent.generated.h"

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

	// Applies all inputs and outputs together, or leaves stock unchanged.
	UFUNCTION(BlueprintCallable, Category = "Production|Inventory")
	bool TryExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs);

	FResourceStockChangedSignature OnStockChanged;

protected:
	virtual void BeginPlay() override;

private:
	bool BuildExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs, TMap<FName, int32>& Result) const;

	UPROPERTY(EditAnywhere, Category = "Production|Inventory")
	TMap<FName, int32> StartingStock;

	UPROPERTY(Transient)
	TMap<FName, int32> Stock;
};
