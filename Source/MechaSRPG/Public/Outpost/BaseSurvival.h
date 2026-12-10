#pragma once

#include "CoreMinimal.h"
#include "BaseSurvival.generated.h"

class UResourceInventoryComponent;

USTRUCT(BlueprintType)
struct FBaseSurvivalRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "59"))
	int32 MealTickOfDay = 30;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MissedMealHunger = 25;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	int32 HungerRecovery = 25;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	int32 MissedMealMoraleLoss = 10;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	int32 MealMoraleRecovery = 5;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "1"))
	float HungerPenalty = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "1"))
	float MoralePenalty = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Survival", meta = (ClampMin = "0", ClampMax = "1"))
	float MinimumWorkMultiplier = 0.5f;
};

USTRUCT()
struct FBaseSurvivalState
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Hunger = 0;

	UPROPERTY()
	int32 Morale = 100;

	bool EatMeal(const FBaseSurvivalRules& Rules, int32 Residents, UResourceInventoryComponent* CoreStock);
	float GetWorkMultiplier(const FBaseSurvivalRules& Rules) const;
};
