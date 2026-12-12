#pragma once

#include "GameFramework/Actor.h"
#include "ConveyorCheckpoint.generated.h"

class AConveyorLine;
class AConveyorProcessor;
class AExpeditionShipyard;
class AFactoryStation;
class ABaseConstructionCoordinator;
class UConveyorCheckpointSave;

UCLASS()
class MECHASRPG_API AConveyorCheckpoint : public AActor
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Logistics")
	bool SaveLogistics();

	UFUNCTION(BlueprintCallable, Category = "Logistics")
	bool RestoreLogistics();

	void ConfigureRunCheckpoint(const FString& RunProfile, const FGuid& RunId);
	bool HasCheckpoint() const;
	static bool RecordExpeditionRetreat(const FString& Slot, const FGuid& RunId);
	static bool RecordExpeditionVictory(const FString& Slot, const FGuid& RunId, FName SiteId);

protected:
	virtual void BeginPlay() override;

private:
	bool ValidateBindings() const;
	bool Capture(UConveyorCheckpointSave& Snapshot) const;
	bool Apply(const UConveyorCheckpointSave& Snapshot);
	void SaveFromInput();
	void RestoreFromInput();
	FString GetCheckpointSlot() const;

	UPROPERTY(EditInstanceOnly, Category = "Logistics")
	FString SaveSlot = TEXT("ConveyorCheckpoint");

	UPROPERTY(EditInstanceOnly, Category = "Logistics")
	TArray<TObjectPtr<AConveyorLine>> Lines;

	UPROPERTY(EditInstanceOnly, Category = "Logistics")
	TArray<TObjectPtr<AConveyorProcessor>> Processors;

	UPROPERTY(EditInstanceOnly, Category = "Logistics")
	TArray<TObjectPtr<AFactoryStation>> Warehouses;

	UPROPERTY(EditInstanceOnly, Category = "Base")
	TObjectPtr<ABaseConstructionCoordinator> BaseConstruction;

	UPROPERTY(EditInstanceOnly, Category = "Base")
	TObjectPtr<AFactoryStation> CoreSupply;

	UPROPERTY(EditInstanceOnly, Category = "Base")
	TObjectPtr<AExpeditionShipyard> Shipyard;

	bool bTransferring = false;
	FGuid ActiveRunId;
	FGuid CheckpointRunId;
};
