#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "FactoryStation.generated.h"

class UProductionRecipe;
class UResourceInventoryComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS(Blueprintable)
class MECHASRPG_API AFactoryStation : public AActor
{
	GENERATED_BODY()

public:
	AFactoryStation();

	UFUNCTION(BlueprintCallable, Category = "Production")
	bool TryStartProduction();

	UFUNCTION(BlueprintCallable, Category = "Production")
	void StopProduction();

	UFUNCTION(BlueprintPure, Category = "Production")
	bool IsProducing() const;

	UFUNCTION(BlueprintPure, Category = "Production")
	bool IsProductionEnabled() const { return bProductionEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Production")
	bool TrySelectAlternateRecipe(bool bUseAlternate);

	UFUNCTION(BlueprintPure, Category = "Production")
	bool IsUsingAlternateRecipe() const { return bUsingAlternateRecipe; }

	UFUNCTION(BlueprintPure, Category = "Production")
	UResourceInventoryComponent* GetProductionInventory() const;

	// Set configuration before finishing a deferred spawn so BeginPlay binds the right controls and stock.
	void ConfigureDuringSpawn(UProductionRecipe* InRecipe, AFactoryStation* InStockSource, FKey InToggleKey, bool bRepeat);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void QueueCycle();
	void CompleteCycle();
	void ToggleProduction();
	void ToggleRecipeFromInput();
	const UProductionRecipe* GetActiveRecipe() const;
	void UpdateReadout(const TCHAR* Status);
	void RefreshReadout();
	void HandleStockChanged();

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UResourceInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UStaticMeshComponent> StationMesh;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	TObjectPtr<UProductionRecipe> Recipe;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	TObjectPtr<UProductionRecipe> AlternateRecipe;

	// Other stations may use this station's owned stock instead of their own.
	UPROPERTY(EditInstanceOnly, Category = "Production")
	TObjectPtr<AFactoryStation> StockSource;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	FKey ToggleKey = EKeys::E;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	bool bRepeatProduction = true;

	UPROPERTY(EditInstanceOnly, Category = "Production", meta = (EditCondition = "bRepeatProduction"))
	bool bResumeWhenStockAvailable = false;

	bool bProductionEnabled = false;
	bool bCompletingCycle = false;
	bool bUsingAlternateRecipe = false;

	FTimerHandle CycleTimer;
	TWeakObjectPtr<UResourceInventoryComponent> ObservedInventory;
	FString ProductionStatus;
};
