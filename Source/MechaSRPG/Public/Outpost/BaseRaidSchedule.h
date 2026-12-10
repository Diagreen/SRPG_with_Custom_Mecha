#pragma once

#include "CoreMinimal.h"

enum class EBaseRaidSchedulePhase : uint8
{
	Waiting,
	Warning,
	Arrival
};

struct MECHASRPG_API FBaseRaidSchedule
{
	static constexpr int64 PeriodDays = 25;
	static constexpr int32 BaseWarningDays = 5;
	static constexpr int32 MaxWarningDays = 10;

	int64 CurrentDay = 0;
	int64 RaidDay = PeriodDays;
	int64 DaysUntilRaid = PeriodDays;
	EBaseRaidSchedulePhase Phase = EBaseRaidSchedulePhase::Waiting;

	static FBaseRaidSchedule FromClockTicks(int64 ElapsedTicks, int32 WarningDays = BaseWarningDays);
};
