#pragma once

#include "CoreMinimal.h"

enum class EBaseFacilityOperation : uint8
{
	UnderConstruction,
	OfflineInsufficientPower,
	Operating
};

struct FBaseFacilityState
{
	int32 WorkerTicks = 0;

	void Advance(int32 AssignedWorkers, int32 RequiredWorkerTicks)
	{
		const int32 Remaining = FMath::Max(0, RequiredWorkerTicks - WorkerTicks);
		WorkerTicks += FMath::Clamp(AssignedWorkers, 0, Remaining);
	}

	EBaseFacilityOperation Evaluate(int32 RequiredWorkerTicks, int32 PowerDemand, bool bHasSufficientPower) const
	{
		if (WorkerTicks < RequiredWorkerTicks)
		{
			return EBaseFacilityOperation::UnderConstruction;
		}
		return PowerDemand > 0 && !bHasSufficientPower
			? EBaseFacilityOperation::OfflineInsufficientPower : EBaseFacilityOperation::Operating;
	}
};

struct FBasePowerBalance
{
	int64 Generation = 0;
	int64 Demand = 0;

	void IncludeCompletedFacility(const FBaseFacilityState& Facility, int32 RequiredWorkerTicks,
		int32 PowerGeneration, int32 PowerDemand)
	{
		if (Facility.WorkerTicks >= RequiredWorkerTicks)
		{
			Generation += FMath::Max(0, PowerGeneration);
			Demand += FMath::Max(0, PowerDemand);
		}
	}

	bool HasSufficientPower() const { return Generation >= Demand; }
};
