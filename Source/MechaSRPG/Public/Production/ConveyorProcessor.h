#pragma once

#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "ConveyorProcessor.generated.h"

class UProductionRecipe;
class UResourceInventoryComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class MECHASRPG_API AConveyorProcessor : public AActor
{
	GENERATED_BODY()

public:
	AConveyorProcessor();

	UResourceInventoryComponent* GetInputInventory() const { return Input.Get(); }
	UResourceInventoryComponent* GetOutputInventory() const { return Output.Get(); }
	const UProductionRecipe* GetCurrentRecipe() const { return CurrentRecipe.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Production")
	bool TrySelectRecipe(UProductionRecipe* Recipe);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class AConveyorCheckpoint;

	void RunCycle();
	void StartCycleTimer(float FirstDelay = -1.0f);
	void CycleRecipeFromInput();
	UResourceInventoryComponent* FindReturnInventory() const;
	void ShowStatus(const TCHAR* Status, FColor Color = FColor::White);

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UResourceInventoryComponent> Input;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UResourceInventoryComponent> Output;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	TArray<TObjectPtr<UProductionRecipe>> Recipes;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	TObjectPtr<UProductionRecipe> InitialRecipe;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	TObjectPtr<AActor> ReturnWarehouse;

	UPROPERTY(Transient)
	TObjectPtr<UProductionRecipe> CurrentRecipe;

	UPROPERTY(Transient)
	TObjectPtr<UProductionRecipe> RecommendedRecipe;

	FTimerHandle CycleTimer;
	FString SelectionFeedback;
	bool bChangingStock = false;
};
