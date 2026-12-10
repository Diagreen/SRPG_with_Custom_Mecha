#include "Outpost/BaseConstructionCoordinator.h"

#include "Outpost/BaseConstructionSave.h"
#include "Outpost/BaseFacilityDefinition.h"

void ABaseConstructionCoordinator::BeginPlay()
{
	Super::BeginPlay();
	StartClock();
}

void ABaseConstructionCoordinator::StartClock()
{
	GetWorldTimerManager().SetTimer(ClockTimer, this, &ABaseConstructionCoordinator::AdvanceTick,
		TickSeconds, true, NextTickDelay);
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

bool ABaseConstructionCoordinator::CaptureConstruction(UBaseConstructionSave& Save) const
{
	TArray<FBaseConstructionEntry> Entries;
	Entries.Reserve(Facilities.Num());
	for (const FBaseConstructionJob& Job : Facilities)
	{
		if (!IsValid(Job.Definition) || !Job.Definition->IsAsset())
		{
			return false;
		}
		FBaseConstructionEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.FacilityId = Job.FacilityId;
		Entry.Definition = FSoftObjectPath(Job.Definition.Get());
		Entry.WorkerTicks = Job.Progress.WorkerTicks;
	}
	const float Remaining = GetWorldTimerManager().GetTimerRemaining(ClockTimer);
	Save.Version = UBaseConstructionSave::CurrentVersion;
	Save.ElapsedTicks = ElapsedTicks;
	Save.ConstructionWorkers = ConstructionWorkers;
	Save.SecondsUntilNextTick = bAdvancingTick ? TickSeconds
		: Remaining >= 0.0f ? FMath::Min(Remaining, TickSeconds) : NextTickDelay;
	Save.Facilities = MoveTemp(Entries);
	return true;
}

bool ABaseConstructionCoordinator::RestoreConstruction(const UBaseConstructionSave& Save)
{
	if (bAdvancingTick || Save.Version != UBaseConstructionSave::CurrentVersion
		|| Save.ElapsedTicks < 0 || Save.ConstructionWorkers < 0
		|| !FMath::IsFinite(Save.SecondsUntilNextTick) || Save.SecondsUntilNextTick < 0.0f
		|| Save.SecondsUntilNextTick > TickSeconds)
	{
		return false;
	}

	TArray<FBaseConstructionJob> Restored;
	Restored.Reserve(Save.Facilities.Num());
	TSet<FGuid> SeenIds;
	for (const FBaseConstructionEntry& Entry : Save.Facilities)
	{
		const UBaseFacilityDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Entry.FacilityId.IsValid() || SeenIds.Contains(Entry.FacilityId) || !IsValid(Definition)
			|| Definition->RequiredWorkerTicks <= 0 || Entry.WorkerTicks < 0
			|| Entry.WorkerTicks > Definition->RequiredWorkerTicks)
		{
			return false;
		}
		SeenIds.Add(Entry.FacilityId);
		FBaseConstructionJob& Job = Restored.AddDefaulted_GetRef();
		Job.FacilityId = Entry.FacilityId;
		Job.Definition = Definition;
		Job.Progress.WorkerTicks = Entry.WorkerTicks;
	}

	Facilities = MoveTemp(Restored);
	ElapsedTicks = Save.ElapsedTicks;
	ConstructionWorkers = Save.ConstructionWorkers;
	NextTickDelay = Save.SecondsUntilNextTick;
	if (HasActorBegunPlay())
	{
		StartClock();
	}
	RefreshPower();
	OnConstructionChanged.Broadcast();
	return true;
}

void ABaseConstructionCoordinator::AdvanceTick()
{
	TGuardValue<bool> Advancing(bAdvancingTick, true);
	if (ElapsedTicks < MAX_int64)
	{
		++ElapsedTicks;
	}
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
