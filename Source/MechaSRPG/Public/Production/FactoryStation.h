#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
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

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool QueueCycle();
	void CompleteCycle();
	void ToggleProduction();
	void UpdateReadout(const TCHAR* Status);

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UResourceInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UStaticMeshComponent> StationMesh;

	UPROPERTY(VisibleAnywhere, Category = "Production")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	TObjectPtr<UProductionRecipe> Recipe;

	UPROPERTY(EditInstanceOnly, Category = "Production")
	bool bRepeatProduction = true;

	FTimerHandle CycleTimer;
};
