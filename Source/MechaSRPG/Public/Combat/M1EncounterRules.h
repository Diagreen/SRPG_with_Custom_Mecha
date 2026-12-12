#pragma once

#include "CoreMinimal.h"

enum class EM1EncounterResult : uint8
{
	Ongoing,
	Victory,
	Defeat,
	Retreat
};

namespace M1EncounterRules
{
	inline int32 TurnLimit(int32 StartingEnemies)
	{
		return FMath::Max(5, StartingEnemies / 2 + StartingEnemies % 2);
	}

	inline EM1EncounterResult Evaluate(bool bAlliesRemain, bool bEnemiesRemain, bool bReachedTurnLimit, bool bDefense = false)
	{
		if (!bAlliesRemain)
		{
			return EM1EncounterResult::Defeat;
		}
		if (!bEnemiesRemain)
		{
			return EM1EncounterResult::Victory;
		}
		if (!bReachedTurnLimit)
		{
			return EM1EncounterResult::Ongoing;
		}
		return bDefense ? EM1EncounterResult::Victory : EM1EncounterResult::Retreat;
	}
}
