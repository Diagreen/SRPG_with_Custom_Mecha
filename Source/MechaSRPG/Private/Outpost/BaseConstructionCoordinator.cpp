#include "Outpost/BaseConstructionCoordinator.h"

#include "Outpost/BaseFacilityDefinition.h"

void ABaseConstructionCoordinator::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(ClockTimer, this, &ABaseConstructionCoordinator::AdvanceTick, TickSeconds, true);
}

void ABaseConstructionCoordinator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ClockTimer);
	Super::EndPlay(EndPlayReason);
}

bool ABaseConstructionCoordinator::RegisterFacility(const FGuid& FacilityId, const UBaseFacilityDefinition* Definition)
{
	if (!FacilityId.IsValid() || !IsValid(Definition) || Definition->RequiredWorkerTicks <= 0
		|| Facilities.ContainsByPredicate([&](const FBaseConstructionJob& Job) { return Job.FacilityId == FacilityId; }))
	{
		return false;
	}
	FBaseConstructionJob& Job = Facilities.AddDefaulted_GetRef();
	Job.FacilityId = FacilityId;
	Job.Definition = Definition;
	OnConstructionChanged.Broadcast();
	return true;
}

bool ABaseConstructionCoordinator::RemoveFacility(const FGuid& FacilityId)
{
	const int32 Index = Facilities.IndexOfByPredicate([&](const FBaseConstructionJob& Job)
	{
		return Job.FacilityId == FacilityId;
	});
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Facilities.RemoveAt(Index);
	RefreshPower();
	OnConstructionChanged.Broadcast();
	return true;
}

bool ABaseConstructionCoordinator::TryGetFacility(const FGuid& FacilityId, int32& WorkerTicks,
	EBaseFacilityOperation& Operation) const
{
	const FBaseConstructionJob* Job = Facilities.FindByPredicate([&](const FBaseConstructionJob& Candidate)
	{
		return Candidate.FacilityId == FacilityId;
	});
	if (!Job)
	{
		return false;
	}
	WorkerTicks = Job->Progress.WorkerTicks;
	Operation = Job->Progress.Evaluate(Job->Definition->RequiredWorkerTicks, Job->Definition->PowerDemand,
		Power.HasSufficientPower());
	return true;
}

void ABaseConstructionCoordinator::SetConstructionWorkers(int32 Workers)
{
	ConstructionWorkers = FMath::Max(0, Workers);
}

void ABaseConstructionCoordinator::AdvanceTick()
{
	++ElapsedTicks;
	int32 AvailableWorkers = ConstructionWorkers;
	for (FBaseConstructionJob& Job : Facilities)
	{
		if (AvailableWorkers == 0)
		{
			break;
		}
		const int32 Previous = Job.Progress.WorkerTicks;
		Job.Progress.Advance(AvailableWorkers, Job.Definition->RequiredWorkerTicks);
		AvailableWorkers -= Job.Progress.WorkerTicks - Previous;
	}
	RefreshPower();
	OnConstructionChanged.Broadcast();
}

void ABaseConstructionCoordinator::RefreshPower()
{
	Power = {};
	for (const FBaseConstructionJob& Job : Facilities)
	{
		const UBaseFacilityDefinition& Definition = *Job.Definition;
		Power.IncludeCompletedFacility(Job.Progress, Definition.RequiredWorkerTicks,
			Definition.PowerGeneration, Definition.PowerDemand);
	}
}
