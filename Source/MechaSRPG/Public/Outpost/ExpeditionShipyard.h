#pragma once

#include "GameFramework/Actor.h"
#include "ExpeditionShipyard.generated.h"

class ABaseConstructionCoordinator;
class UTextRenderComponent;
class UHangarRosterSave;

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

	UFUNCTION(BlueprintCallable, Category = "Expedition")
	bool TryLoadCargo();

	UFUNCTION(BlueprintCallable, Category = "Expedition")
	bool TryEmbarkHangarRoster();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class AConveyorCheckpoint;
	void RefreshConstruction();
	void RestoreConstruction(int64 SavedCompletionTick, const TMap<FName, int32>& SavedSupplies,
		const TMap<FName, int32>& SavedSettlementCargo, UHangarRosterSave* SavedRoster);
	void StartFromInput();
	void LoadCargoFromInput();
	void EmbarkFromInput();
	void UpdateCargoReadout();
	static bool IsRosterValid(const UHangarRosterSave& Roster);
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

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	TMap<FName, int32> SupplyManifest;

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	TMap<FName, int32> SettlementManifest;

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	FString RunSessionProfile;

	UPROPERTY(EditInstanceOnly, Category = "Expedition")
	FString HangarRosterSlot;

	UPROPERTY(Transient)
	TObjectPtr<UHangarRosterSave> EmbarkedRoster;

	TMap<FName, int32> LoadedSupplies;
	TMap<FName, int32> LoadedSettlementCargo;
	int64 CompletionTick = INDEX_NONE;
	int64 DisplayedRemaining = INDEX_NONE;
	bool bStarting = false;
	bool bLoading = false;
};
