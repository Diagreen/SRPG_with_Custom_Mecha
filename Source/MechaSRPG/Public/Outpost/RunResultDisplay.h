#pragma once

#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Outpost/RunOutcome.h"
#include "RunResultDisplay.generated.h"

class ABaseConstructionCoordinator;
class UResourceInventoryComponent;
class UTextRenderComponent;

UCLASS()
class MECHASRPG_API URunResultSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	bool bCoreLost = false;

	UPROPERTY()
	int64 CompletedDays = 0;

	UPROPERTY()
	int64 Score = 0;

	UPROPERTY()
	TMap<FName, int32> Recovered;
};

UCLASS()
class MECHASRPG_API ARunResultDisplay : public AActor
{
	GENERATED_BODY()

public:
	ARunResultDisplay();

	UFUNCTION(BlueprintCallable, Category = "Run")
	bool ReportCoreLoss();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void RefreshAtDeadline();
	bool ResolveAndSave(bool bCoreLost);
	void ShowResult(const URunResultSave& Result, bool bPlayDeparture);
	void CompleteDeparture();

	UPROPERTY(VisibleAnywhere, Category = "Run")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Run")
	TObjectPtr<ABaseConstructionCoordinator> Clock;

	UPROPERTY(EditInstanceOnly, Category = "Run")
	TObjectPtr<AActor> Core;

	UPROPERTY(EditInstanceOnly, Category = "Run")
	TMap<FName, int32> ScorePerUnit;

	UPROPERTY(EditInstanceOnly, Category = "Run")
	FString ResultSaveSlot;

	FVector DepartureOrigin = FVector::ZeroVector;
	float DepartureElapsed = 0.0f;
	bool bRunFinished = false;
	bool bResolving = false;
	bool bCoreLossReported = false;
};
