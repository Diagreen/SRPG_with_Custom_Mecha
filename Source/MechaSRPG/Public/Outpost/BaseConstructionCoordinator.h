#pragma once

#include "GameFramework/Actor.h"
#include "Outpost/BaseFacilityState.h"
#include "Outpost/BaseSurvival.h"
#include "Outpost/PlanetResearchSubsystem.h"
#include "TimerManager.h"
#include "BaseConstructionCoordinator.generated.h"

class UBaseFacilityDefinition;
class UBaseConstructionSave;
class ABasePlacedFacility;
class UResourceInventoryComponent;
class SWidget;

USTRUCT(BlueprintType)
struct FBaseWorkforceRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Workforce", meta = (ClampMin = "0"))
	int32 StartingManagers = 0;

	UPROPERTY(EditAnywhere, Category = "Workforce", meta = (ClampMin = "0"))
	int32 HousingCapacity = 0;

	UPROPERTY(EditAnywhere, Category = "Workforce", meta = (ClampMin = "0"))
	int32 PilotResidents = 0;

	UPROPERTY(EditAnywhere, Category = "Workforce", meta = (ClampMin = "0"))
	int32 ArrivalIntervalTicks = 0;

	UPROPERTY(EditAnywhere, Category = "Workforce", meta = (ClampMin = "0", ClampMax = "100"))
	int32 ResearchPercent = 0;
};

USTRUCT(BlueprintType)
struct FBaseUpgradeLevel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "1"))
	int32 InfrastructureGradeCap = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TMap<FName, int32> MaterialCost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TSet<FName> UnlockedResearch;
};

USTRUCT()
struct FBaseConstructionJob
{
	GENERATED_BODY()

	FGuid FacilityId;
	FBaseFacilityState Progress;

	UPROPERTY()
	TObjectPtr<const UBaseFacilityDefinition> Definition;

	UPROPERTY()
	TObjectPtr<ABasePlacedFacility> PlacedActor;
};

DECLARE_MULTICAST_DELEGATE(FBaseConstructionChanged);

UCLASS()
class MECHASRPG_API ABaseConstructionCoordinator : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float TickSeconds = 10.0f;
	static constexpr int64 TicksPerDay = 60;

	// The placement owner supplies the ID after validating the footprint and materials.
	bool RegisterFacility(const FGuid& FacilityId, const UBaseFacilityDefinition* Definition);
	bool RegisterPlacedFacility(const FGuid& FacilityId, ABasePlacedFacility* Facility);
	bool RemoveFacility(const FGuid& FacilityId);
	bool TryGetFacility(const FGuid& FacilityId, int32& WorkerTicks, EBaseFacilityOperation& Operation) const;
	const FBasePowerBalance& GetPowerBalance() const { return Power; }
	int64 GetElapsedTicks() const { return ElapsedTicks; }
	int64 GetElapsedDays() const { return ElapsedTicks / TicksPerDay; }
	bool CaptureConstruction(UBaseConstructionSave& Save) const;
	bool RestoreConstruction(const UBaseConstructionSave& Save);

	UFUNCTION(BlueprintCallable, Category = "Construction")
	void SetConstructionWorkers(int32 Workers);

	UFUNCTION(BlueprintCallable, Category = "Base Clock")
	bool SetClockRate(int32 Rate);

	UFUNCTION(BlueprintCallable, Category = "Base Clock")
	void SetClockPaused(bool bPaused);

	void StopClockForRunEnd();

	int32 GetClockRate() const { return ClockRate; }
	bool IsClockPaused() const { return bClockPaused; }
	bool IsRunClockStopped() const { return bRunClockStopped; }
	bool HasClockControls() const { return bEnableClockControls; }

	UFUNCTION(BlueprintCallable, Category = "Base Upgrade")
	bool TryUpgrade(UResourceInventoryComponent* Inventory);

	UFUNCTION(BlueprintPure, Category = "Base Upgrade")
	int32 GetBaseLevel() const { return BaseLevel; }

	UFUNCTION(BlueprintPure, Category = "Base Upgrade")
	int32 GetInfrastructureGradeCap() const;

	UFUNCTION(BlueprintPure, Category = "Base Upgrade")
	bool IsResearchUnlocked(FName ResearchId) const;

	UFUNCTION(BlueprintCallable, Category = "Research")
	void SetResearchWorkers(int32 Workers);

	UFUNCTION(BlueprintCallable, Category = "Research")
	void RequestResearch();

	UFUNCTION(BlueprintCallable, Category = "Workforce")
	void SetResearchAllocation(int32 Percent);

	int32 GetManagerCount() const { return ManagerCount; }
	int32 GetAssignedResearchWorkers() const;
	int32 GetAssignedConstructionWorkers() const;

	FBaseConstructionChanged OnConstructionChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class AConveyorCheckpoint;
	bool RestoreConstructionState(const UBaseConstructionSave& Save, bool bNotify);
	bool RegisterJob(const FGuid& FacilityId, const UBaseFacilityDefinition* Definition, ABasePlacedFacility* PlacedActor);
	UFUNCTION()
	void HandlePlacedFacilityDestroyed(AActor* DestroyedActor);
	void AdvanceTick();
	void RefreshPower();
	void StartClock();
	float GetRemainingClockSeconds() const;
	void ToggleClockPaused();
	void CycleClockRate();
	void RequestUpgrade();
	void AdvanceWorkforce();
	void AdvanceSurvival();
	int32 GetEffectiveWork(int32 AssignedWorkers, double& Remainder) const;
	void ToggleWorkforcePanel();

	UPROPERTY(EditInstanceOnly, Category = "Workforce")
	bool bEnableWorkforce = false;

	UPROPERTY(EditInstanceOnly, Category = "Workforce")
	FBaseWorkforceRules WorkforceRules;

	UPROPERTY(EditInstanceOnly, Category = "Survival")
	TObjectPtr<AActor> MealStockOwner;

	UPROPERTY(EditInstanceOnly, Category = "Survival")
	FBaseSurvivalRules SurvivalRules;

	FBaseSurvivalState Survival;
	double ConstructionWorkRemainder = 0.0f;
	double ResearchWorkRemainder = 0.0f;
	int32 ManagerCount = 0;
	int32 ResearchPercent = 0;
	TSharedPtr<SWidget> WorkforcePanel;

	UPROPERTY(EditInstanceOnly, Category = "Research")
	FPlanetResearchProject ResearchProject;

	UPROPERTY(EditInstanceOnly, Category = "Research")
	TArray<FPlanetResearchProject> AdditionalResearchProjects;

	UPROPERTY(EditInstanceOnly, Category = "Research", meta = (ClampMin = "0"))
	int32 ResearchWorkers = 0;

	UPROPERTY(EditInstanceOnly, Category = "Construction", meta = (ClampMin = "0"))
	int32 ConstructionWorkers = 1;

	UPROPERTY(Transient)
	TArray<FBaseConstructionJob> Facilities;

	UPROPERTY(EditInstanceOnly, Category = "Base Clock")
	bool bEnableClockControls = false;

	UPROPERTY(EditInstanceOnly, Category = "Base Clock")
	TArray<int32> ClockRates = {1, 5, 20};

	UPROPERTY(EditInstanceOnly, Category = "Base Upgrade")
	TArray<FBaseUpgradeLevel> UpgradeLevels;

	UPROPERTY(EditInstanceOnly, Category = "Base Upgrade")
	TObjectPtr<AActor> UpgradeStockOwner;

	int32 BaseLevel = 1;
	bool bApplyingUpgrade = false;
	FTimerHandle ClockTimer;
	int32 ClockRate = 1;
	bool bClockPaused = false;
	bool bRunClockStopped = false;
	int64 ElapsedTicks = 0;
	float NextTickDelay = TickSeconds;
	bool bAdvancingTick = false;
	FBasePowerBalance Power;
};
