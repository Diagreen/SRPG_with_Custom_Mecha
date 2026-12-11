#pragma once

#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "UObject/SoftObjectPath.h"
#include "OutpostCheckpoint.generated.h"

class AFactoryConstructionSite;
class AFactoryStation;
class AOutpostSurveyDock;
class ACombatTurnTraining;
class USurveyRegion;
class UWorld;

UCLASS()
class MECHASRPG_API UOutpostCheckpointSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TMap<FName, int32> Stock;

	UPROPERTY()
	TMap<FName, int64> PendingSortieRewards;

	UPROPERTY()
	bool bExtractorBuilt = false;

	UPROPERTY()
	bool bAlternateSmeltingRecipe = false;

	UPROPERTY()
	bool bAlternateOpponentTactics = false;

	UPROPERTY()
	int64 SquadVictories = 0;

	UPROPERTY()
	bool bVesselBuilt = false;

	UPROPERTY()
	bool bRegionSurveyed = false;

	UPROPERTY()
	bool bRegionDeveloped = false;

	UPROPERTY()
	TMap<FName, int32> PendingSurveyCargo;

	UPROPERTY()
	float SurveySecondsRemaining = 0.0f;

	UPROPERTY()
	FSoftObjectPath SelectedSurveyRegion;

	UPROPERTY()
	TSet<FSoftObjectPath> SurveyedRegions;

	UPROPERTY()
	TSet<FSoftObjectPath> DevelopedRegions;

	UPROPERTY()
	TArray<uint8> LoadoutData;
};

UCLASS()
class MECHASRPG_API AOutpostCheckpoint : public AActor
{
	GENERATED_BODY()

public:
	AOutpostCheckpoint();

	UFUNCTION(BlueprintCallable, Category = "Outpost")
	bool TrySaveCheckpoint();

	UFUNCTION(BlueprintCallable, Category = "Outpost")
	bool TryLaunchSquadSortie();

	UFUNCTION(BlueprintCallable, Category = "Outpost")
	bool TryCollectSortieRewards();

protected:
	virtual void BeginPlay() override;

private:
	bool RestoreCheckpoint();
	bool IsRegionalSortieSelected() const;
	void RefreshSortieDestination();
	bool SaveCheckpointStock(const TMap<FName, int32>& Stock, const TMap<FName, int64>& PendingRewards);
	void CollectSortieRewardsFromInput();

	bool bCheckpointReady = false;
	TMap<FName, int64> PendingSortieRewards;
	void SaveFromInput();
	void LaunchSquadFromInput();

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	FString SaveSlot;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	FString RunSessionProfile;
	FGuid ActiveRunId;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TObjectPtr<AFactoryStation> StockSource;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TObjectPtr<AFactoryConstructionSite> ExtractorSite;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TObjectPtr<AOutpostSurveyDock> SurveyDock;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TObjectPtr<ACombatTurnTraining> Training;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TSoftObjectPtr<UWorld> SquadLevel;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TSoftObjectPtr<USurveyRegion> RegionalSortieRegion;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TSoftObjectPtr<UWorld> RegionalSquadLevel;

	UPROPERTY(EditInstanceOnly, Category = "Outpost")
	TSoftObjectPtr<UWorld> ReturnLevel;
};
