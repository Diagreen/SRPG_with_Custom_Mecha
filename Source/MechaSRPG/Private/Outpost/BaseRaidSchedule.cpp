#include "Outpost/BaseRaidSchedule.h"

#include "Outpost/BaseConstructionCoordinator.h"

FBaseRaidSchedule FBaseRaidSchedule::FromClockTicks(int64 ElapsedTicks, int32 WarningDays)
{
	FBaseRaidSchedule Schedule;
	Schedule.CurrentDay = FMath::Max<int64>(0, ElapsedTicks) / ABaseConstructionCoordinator::TicksPerDay;
	const int64 DaysIntoPeriod = Schedule.CurrentDay % PeriodDays;
	if (Schedule.CurrentDay > 0 && DaysIntoPeriod == 0)
	{
		Schedule.RaidDay = Schedule.CurrentDay;
		Schedule.DaysUntilRaid = 0;
		Schedule.Phase = EBaseRaidSchedulePhase::Arrival;
		return Schedule;
	}

	Schedule.DaysUntilRaid = PeriodDays - DaysIntoPeriod;
	Schedule.RaidDay = Schedule.CurrentDay + Schedule.DaysUntilRaid;
	if (Schedule.DaysUntilRaid <= FMath::Clamp(WarningDays, BaseWarningDays, MaxWarningDays))
	{
		Schedule.Phase = EBaseRaidSchedulePhase::Warning;
	}
	return Schedule;
}
