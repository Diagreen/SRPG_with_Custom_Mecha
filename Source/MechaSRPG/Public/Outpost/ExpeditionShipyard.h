#pragma once

#include "GameFramework/Actor.h"
#include "ExpeditionShipyard.generated.h"

class ABaseConstructionCoordinator;
class UTextRenderComponent;

UCLASS()
class MECHASRPG_API AExpeditionShipyard : public AActor
{
	GENERATED_BODY()

public:
	AExpeditionShipyard();

	UFUNCTION(BlueprintCallable, Category = "Expedition")
	bool TryStartConstruction();

	UFUNCTION(BlueprintPure, Category = "Expedition")
	bool HasCompletedVessel() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class AConveyorCheckpoint;
	void RefreshConstruction();
	void RestoreConstruction(int64 SavedCompletionTick);
	void StartFromInput();
	int64 GetRemainingTicks() const;

	UPROPERTY(VisibleAnywhere, Category = "Expedition")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	TObjectPtr<ABaseConstructionCoordinator> Clock;

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	TObjectPtr<AActor> StockOwner;

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	TMap<FName, int32> ConstructionCost;

	UPROPERTY(EditInstanceOnly, Category = "Expedition", meta = (ClampMin = "1"))
	int32 ConstructionTicks = 1;

	int64 CompletionTick = INDEX_NONE;
	int64 DisplayedRemaining = INDEX_NONE;
	bool bStarting = false;
};
