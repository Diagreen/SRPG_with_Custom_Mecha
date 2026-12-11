#pragma once

#include "GameFramework/Actor.h"
#include "Outpost/BaseRaidSchedule.h"
#include "BaseRaidReadout.generated.h"

class ABaseConstructionCoordinator;
class UTextRenderComponent;

UCLASS()
class MECHASRPG_API ABaseRaidReadout : public AActor
{
	GENERATED_BODY()

public:
	ABaseRaidReadout();

	bool UsesClock(const ABaseConstructionCoordinator* InClock) const;
	FString GetScheduleText() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void RefreshSchedule();
	int32 GetEffectiveWarningDays() const;

	UPROPERTY(VisibleAnywhere, Category = "Raid")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Raid")
	TObjectPtr<ABaseConstructionCoordinator> Clock;

	UPROPERTY(EditInstanceOnly, Category = "Raid", meta = (ClampMin = "5", ClampMax = "10"))
	int32 WarningDays = FBaseRaidSchedule::BaseWarningDays;

	UPROPERTY(EditInstanceOnly, Category = "Raid")
	FName EarlyWarningResearch;

	int64 DisplayedTick = INDEX_NONE;
	int64 DisplayedDay = INDEX_NONE;
	int32 DisplayedRate = 0;
	int32 DisplayedWarningDays = 0;
	bool bDisplayedPaused = false;
};
