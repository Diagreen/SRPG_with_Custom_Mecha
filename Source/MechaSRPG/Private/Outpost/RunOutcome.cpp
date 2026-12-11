#include "Outpost/RunOutcome.h"
#include "Outpost/BaseConstructionCoordinator.h"

bool FRunOutcome::TryResolve(int64 ElapsedTicks, bool bCoreLost, const TMap<FName, int32>& CoreStock,
	const TMap<FName, int32>& ScorePerUnit, FRunOutcome& Result)
{
	const int64 Days = ElapsedTicks / ABaseConstructionCoordinator::TicksPerDay;
	if (ElapsedTicks < 0 || (!bCoreLost && Days < DeadlineDays))
	{
		return false;
	}

	FRunOutcome Outcome;
	Outcome.End = bCoreLost ? ERunEnd::CoreLost : ERunEnd::ScheduledReturn;
	Outcome.CompletedDays = FMath::Min(Days, DeadlineDays);
	// A 100-day run makes each completed day one percentage point.
	const int64 RecoveryPercent = bCoreLost ? FMath::Min(Outcome.CompletedDays, MaxDefeatRecoveryPercent) : 100;
	for (const auto& Resource : CoreStock)
	{
		if (Resource.Key.IsNone() || Resource.Value < 0)
		{
			return false;
		}
		const int32 RecoveredCount = static_cast<int32>(static_cast<int64>(Resource.Value) * RecoveryPercent / 100);
		if (RecoveredCount == 0)
		{
			continue;
		}
		const int32* Points = ScorePerUnit.Find(Resource.Key);
		if (!Points || *Points < 0)
		{
			return false;
		}
		const int64 Contribution = static_cast<int64>(RecoveredCount) * *Points;
		if (Contribution > TNumericLimits<int64>::Max() - Outcome.Score)
		{
			return false;
		}
		Outcome.Recovered.Add(Resource.Key, RecoveredCount);
		Outcome.Score += Contribution;
	}
	Result = MoveTemp(Outcome);
	return true;
}
