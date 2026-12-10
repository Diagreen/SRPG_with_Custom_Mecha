#pragma once

#include "GameFramework/Actor.h"
#include "Outpost/BaseFacilityState.h"
#include "TimerManager.h"
#include "BaseConstructionCoordinator.generated.h"

class UBaseFacilityDefinition;
class UBaseConstructionSave;
class ABasePlacedFacility;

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

	int32 GetClockRate() const { return ClockRate; }
	bool IsClockPaused() const { return bClockPaused; }
	bool HasClockControls() const { return bEnableClockControls; }

	FBaseConstructionChanged OnConstructionChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool RegisterJob(const FGuid& FacilityId, const UBaseFacilityDefinition* Definition, ABasePlacedFacility* PlacedActor);
	UFUNCTION()
	void HandlePlacedFacilityDestroyed(AActor* DestroyedActor);
	void AdvanceTick();
	void RefreshPower();
	void StartClock();
	float GetRemainingClockSeconds() const;
	void ToggleClockPaused();
	void CycleClockRate();

	UPROPERTY(EditInstanceOnly, Category = "Construction", meta = (ClampMin = "0"))
	int32 ConstructionWorkers = 1;

	UPROPERTY(Transient)
	TArray<FBaseConstructionJob> Facilities;

	UPROPERTY(EditInstanceOnly, Category = "Base Clock")
	bool bEnableClockControls = false;

	UPROPERTY(EditInstanceOnly, Category = "Base Clock")
	TArray<int32> ClockRates = {1, 5, 20};

	FTimerHandle ClockTimer;
	int32 ClockRate = 1;
	bool bClockPaused = false;
	int64 ElapsedTicks = 0;
	float NextTickDelay = TickSeconds;
	bool bAdvancingTick = false;
	FBasePowerBalance Power;
};
