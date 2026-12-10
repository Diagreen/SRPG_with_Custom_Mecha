#include "Outpost/BaseSurvival.h"

#include "Production/ResourceInventoryComponent.h"

bool FBaseSurvivalState::EatMeal(const FBaseSurvivalRules& Rules, int32 Residents, UResourceInventoryComponent* CoreStock)
{
	if (Residents <= 0)
	{
		return false;
	}
	const bool bFed = IsValid(CoreStock) && CoreStock->TryExchange(
		{{FName(TEXT("Food")), Residents}, {FName(TEXT("Water")), Residents}}, {});
	Hunger = bFed
		? FMath::Max(0, Hunger - FMath::Clamp(Rules.HungerRecovery, 0, 100))
		: FMath::Min(100, Hunger + FMath::Clamp(Rules.MissedMealHunger, 1, 100));
	Morale = bFed
		? FMath::Min(100, Morale + FMath::Clamp(Rules.MealMoraleRecovery, 0, 100))
		: FMath::Max(0, Morale - FMath::Clamp(Rules.MissedMealMoraleLoss, 0, 100));
	return bFed;
}

float FBaseSurvivalState::GetWorkMultiplier(const FBaseSurvivalRules& Rules) const
{
	const float HungerCost = Hunger / 100.0f * FMath::Clamp(Rules.HungerPenalty, 0.0f, 1.0f);
	const float MoraleCost = (100 - Morale) / 100.0f * FMath::Clamp(Rules.MoralePenalty, 0.0f, 1.0f);
	return FMath::Clamp(1.0f - HungerCost - MoraleCost,
		FMath::Clamp(Rules.MinimumWorkMultiplier, 0.0f, 1.0f), 1.0f);
}
