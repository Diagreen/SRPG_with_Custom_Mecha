#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Outpost/BaseSurvival.h"
#include "Outpost/PlanetResearchSubsystem.h"
#include "BaseConstructionSave.generated.h"

class UBaseFacilityDefinition;

USTRUCT()
struct FBaseConstructionEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid FacilityId;

	UPROPERTY()
	TSoftObjectPtr<UBaseFacilityDefinition> Definition;

	UPROPERTY()
	int32 WorkerTicks = 0;

	UPROPERTY()
	bool bPlaced = false;

	UPROPERTY()
	FTransform Placement = FTransform::Identity;
};

UCLASS()
class MECHASRPG_API UBaseConstructionSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	int64 ElapsedTicks = 0;

	UPROPERTY()
	int32 BaseLevel = 1;

	UPROPERTY()
	int32 SavedManagerCount = INDEX_NONE;

	UPROPERTY()
	int32 SavedResearchPercent = INDEX_NONE;

	UPROPERTY()
	FBaseSurvivalState Survival;

	UPROPERTY()
	bool bHasPlanetResearch = false;

	UPROPERTY()
	FPlanetResearchState PlanetResearch;

	UPROPERTY()
	double ConstructionWorkRemainder = 0.0f;

	UPROPERTY()
	double ResearchWorkRemainder = 0.0f;

	UPROPERTY()
	int32 ConstructionWorkers = 0;

	UPROPERTY()
	float SecondsUntilNextTick = 10.0f;

	UPROPERTY()
	TArray<FBaseConstructionEntry> Facilities;
};
