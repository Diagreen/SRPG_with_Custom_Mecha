#pragma once

#include "CoreMinimal.h"

enum class ERunEnd : uint8
{
	ScheduledReturn,
	CoreLost
};

struct MECHASRPG_API FRunOutcome
{
	static constexpr int64 DeadlineDays = 100;
	static constexpr int64 MaxDefeatRecoveryPercent = 80;

	ERunEnd End = ERunEnd::ScheduledReturn;
	int64 CompletedDays = 0;
	TMap<FName, int32> Recovered;
	int64 Score = 0;

	// Resolves only a finished run with valid score data. Leaves Result untouched on failure.
	static bool TryResolve(int64 ElapsedTicks, bool bCoreLost, const TMap<FName, int32>& CoreStock,
		const TMap<FName, int32>& ScorePerUnit, FRunOutcome& Result);
};
