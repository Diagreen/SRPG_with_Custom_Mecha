#pragma once

#include "GameFramework/Actor.h"
#include "Styling/SlateBrush.h"
#include "Outpost/ExpeditionSettlement.h"
#include "ExpeditionShipyard.generated.h"

class ABaseConstructionCoordinator;
class AConveyorCheckpoint;
class UTextRenderComponent;
class UHangarRosterSave;
class UTexture2D;
class SWidget;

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

	UFUNCTION(BlueprintCallable, Category = "Expedition")
	bool TryDepart();

	// The caller must establish arrival at the candidate before committing settlement.
	bool TryEstablishSettlement(FName SiteId);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class AConveyorCheckpoint;
	void RefreshConstruction();
	void RestoreConstruction(int64 SavedCompletionTick, const TMap<FName, int32>& SavedSupplies,
		const TMap<FName, int32>& SavedSettlementCargo, UHangarRosterSave* SavedRoster, bool bSavedDeparted);
	void StartFromInput();
	void LoadCargoFromInput();
	void EmbarkFromInput();
	void DepartFromInput();
	void ToggleTerrainPreview();
	void CloseTerrainPreview();
	void OpenBasinTest();
	void OpenRidgeTest();
	void EstablishSettlementTest();
	void OpenSettlementTest();
	static bool IsSettlementSite(FName SiteId);
	void OpenEncounterTest(FName SiteId, FName Map);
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
	TObjectPtr<AConveyorCheckpoint> RunCheckpoint;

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

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> TerrainPreviewTexture;

	FSlateBrush TerrainPreviewBrush;
	TSharedPtr<SWidget> TerrainPreview;
	bool bTerrainPreviewOwnsCursor = false;
	TMap<FName, FExpeditionSettlement> Settlements;
	TSet<FName> ClearedEncounterSites;
	TMap<FName, int32> LoadedSupplies;
	TMap<FName, int32> LoadedSettlementCargo;
	int64 CompletionTick = INDEX_NONE;
	int64 DisplayedRemaining = INDEX_NONE;
	bool bStarting = false;
	bool bLoading = false;
	bool bDeparted = false;
};
