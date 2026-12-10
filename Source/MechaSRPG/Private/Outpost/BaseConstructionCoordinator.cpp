#include "Outpost/BaseConstructionCoordinator.h"
#include "Production/ResourceInventoryComponent.h"
#include "MechaSRPG.h"

#include "Outpost/BaseConstructionSave.h"
#include "Outpost/BaseFacilityDefinition.h"
#include "Outpost/BasePlacedFacility.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ABaseConstructionCoordinator::BeginPlay()
{
	Super::BeginPlay();
	StartClock();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController();
		(bEnableClockControls || IsValid(UpgradeStockOwner)) && IsValid(Player) && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			if (IsValid(UpgradeStockOwner))
			{
				InputComponent->BindKey(EKeys::U, IE_Pressed, this, &ABaseConstructionCoordinator::RequestUpgrade);
				if (!ResearchProject.ResearchId.IsNone())
				{
					InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ABaseConstructionCoordinator::RequestResearch);
				}
			}
			if (bEnableClockControls)
			{
				InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ABaseConstructionCoordinator::ToggleClockPaused);
				InputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &ABaseConstructionCoordinator::CycleClockRate);
			}
		}
	}
}

void ABaseConstructionCoordinator::StartClock()
{
	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(ClockTimer);
	if (!bClockPaused)
	{
		Timers.SetTimer(ClockTimer, this, &ABaseConstructionCoordinator::AdvanceTick,
			TickSeconds / ClockRate, true, NextTickDelay / ClockRate);
	}
}

float ABaseConstructionCoordinator::GetRemainingClockSeconds() const
{
	const float Remaining = GetWorldTimerManager().GetTimerRemaining(ClockTimer);
	return bAdvancingTick ? TickSeconds : Remaining >= 0.0f ? FMath::Min(Remaining * ClockRate, TickSeconds) : NextTickDelay;
}

bool ABaseConstructionCoordinator::SetClockRate(int32 Rate)
{
	if (bAdvancingTick || Rate <= 0 || !ClockRates.Contains(Rate))
	{
		return false;
	}
	if (ClockRate != Rate)
	{
		NextTickDelay = GetRemainingClockSeconds();
		ClockRate = Rate;
		if (HasActorBegunPlay())
		{
			StartClock();
		}
		OnConstructionChanged.Broadcast();
	}
	return true;
}

void ABaseConstructionCoordinator::SetClockPaused(bool bPaused)
{
	if (bAdvancingTick || bClockPaused == bPaused)
	{
		return;
	}
	NextTickDelay = GetRemainingClockSeconds();
	bClockPaused = bPaused;
	if (HasActorBegunPlay())
	{
		StartClock();
	}
	OnConstructionChanged.Broadcast();
}

void ABaseConstructionCoordinator::ToggleClockPaused()
{
	SetClockPaused(!bClockPaused);
}

void ABaseConstructionCoordinator::CycleClockRate()
{
	if (!ClockRates.IsEmpty())
	{
		const int32 Index = ClockRates.IndexOfByKey(ClockRate);
		SetClockRate(ClockRates[(Index + 1) % ClockRates.Num()]);
	}
}

void ABaseConstructionCoordinator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ClockTimer);
	for (const FBaseConstructionJob& Job : Facilities)
	{
		if (IsValid(Job.PlacedActor))
		{
			Job.PlacedActor->OnDestroyed.RemoveDynamic(this, &ABaseConstructionCoordinator::HandlePlacedFacilityDestroyed);
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool ABaseConstructionCoordinator::RegisterFacility(const FGuid& FacilityId, const UBaseFacilityDefinition* Definition)
{
	return RegisterJob(FacilityId, Definition, nullptr);
}

int32 ABaseConstructionCoordinator::GetInfrastructureGradeCap() const
{
	return UpgradeLevels.IsValidIndex(BaseLevel - 1) ? UpgradeLevels[BaseLevel - 1].InfrastructureGradeCap : 1;
}

bool ABaseConstructionCoordinator::IsResearchUnlocked(FName ResearchId) const
{
	if (ResearchId.IsNone())
	{
		return false;
	}
	for (int32 Index = 0; Index < BaseLevel && UpgradeLevels.IsValidIndex(Index); ++Index)
	{
		if (UpgradeLevels[Index].UnlockedResearch.Contains(ResearchId))
		{
			return true;
		}
	}
	return false;
}

void ABaseConstructionCoordinator::RequestUpgrade()
{
	const bool bUpgraded = IsValid(UpgradeStockOwner)
		&& TryUpgrade(UpgradeStockOwner->FindComponentByClass<UResourceInventoryComponent>());
	UE_LOG(LogMechaSRPG, Display, TEXT("Base upgrade: %s | Level %d | Infrastructure cap %d"),
		bUpgraded ? TEXT("applied") : TEXT("unavailable"), GetBaseLevel(), GetInfrastructureGradeCap());
}

void ABaseConstructionCoordinator::SetResearchWorkers(int32 Workers)
{
	ResearchWorkers = FMath::Max(0, Workers);
}

void ABaseConstructionCoordinator::RequestResearch()
{
	UPlanetResearchSubsystem* Research = GetWorld()->GetSubsystem<UPlanetResearchSubsystem>();
	if (!Research || !IsValid(UpgradeStockOwner)
		|| !Research->TryStart(ResearchProject, *this, UpgradeStockOwner->FindComponentByClass<UResourceInventoryComponent>()))
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Planet research unavailable: %s"), *ResearchProject.ResearchId.ToString());
	}
}

bool ABaseConstructionCoordinator::TryUpgrade(UResourceInventoryComponent* Inventory)
{
	if (bApplyingUpgrade || !IsValid(Inventory) || Inventory->GetWorld() != GetWorld()
		|| !UpgradeLevels.IsValidIndex(BaseLevel))
	{
		return false;
	}
	const FBaseUpgradeLevel& NextLevel = UpgradeLevels[BaseLevel];
	if (NextLevel.MaterialCost.IsEmpty() || NextLevel.InfrastructureGradeCap < GetInfrastructureGradeCap()
		|| !Inventory->CanExchange(NextLevel.MaterialCost, {}))
	{
		return false;
	}

	TGuardValue<bool> ApplyingUpgrade(bApplyingUpgrade, true);
	++BaseLevel;
	if (!Inventory->TryExchange(NextLevel.MaterialCost, {}))
	{
		--BaseLevel;
		return false;
	}
	OnConstructionChanged.Broadcast();
	return true;
}

bool ABaseConstructionCoordinator::RegisterPlacedFacility(const FGuid& FacilityId, ABasePlacedFacility* Facility)
{
	return IsValid(Facility) && Facility->GetWorld() == GetWorld()
		&& RegisterJob(FacilityId, Facility->GetDefinition(), Facility);
}

bool ABaseConstructionCoordinator::RegisterJob(const FGuid& FacilityId, const UBaseFacilityDefinition* Definition,
	ABasePlacedFacility* PlacedActor)
{
	const bool bDuplicate = Facilities.ContainsByPredicate([&](const FBaseConstructionJob& Job)
	{
		return Job.FacilityId == FacilityId || (PlacedActor && Job.PlacedActor == PlacedActor);
	});
	if (!FacilityId.IsValid() || !IsValid(Definition) || Definition->RequiredWorkerTicks <= 0
		|| Definition->InfrastructureGrade < 1 || Definition->InfrastructureGrade > GetInfrastructureGradeCap()
		|| bDuplicate)
	{
		return false;
	}
	FBaseConstructionJob& Job = Facilities.AddDefaulted_GetRef();
	Job.FacilityId = FacilityId;
	Job.Definition = Definition;
	Job.PlacedActor = PlacedActor;
	if (PlacedActor)
	{
		PlacedActor->bDefinitionLocked = true;
		PlacedActor->OnDestroyed.AddDynamic(this, &ABaseConstructionCoordinator::HandlePlacedFacilityDestroyed);
	}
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
	ABasePlacedFacility* RemovedActor = Facilities[Index].PlacedActor;
	Facilities.RemoveAt(Index);
	if (IsValid(RemovedActor))
	{
		RemovedActor->OnDestroyed.RemoveDynamic(this, &ABaseConstructionCoordinator::HandlePlacedFacilityDestroyed);
		if (!RemovedActor->IsActorBeingDestroyed())
		{
			RemovedActor->Destroy();
		}
	}
	RefreshPower();
	OnConstructionChanged.Broadcast();
	return true;
}

void ABaseConstructionCoordinator::HandlePlacedFacilityDestroyed(AActor* DestroyedActor)
{
	const FBaseConstructionJob* Job = Facilities.FindByPredicate([&](const FBaseConstructionJob& Candidate)
	{
		return Candidate.PlacedActor.Get() == DestroyedActor;
	});
	if (Job)
	{
		const FGuid FacilityId = Job->FacilityId;
		RemoveFacility(FacilityId);
	}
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
		if (IsValid(Job.PlacedActor))
		{
			Entry.bPlaced = true;
			Entry.Placement = Job.PlacedActor->GetActorTransform();
		}
	}
	Save.Version = UBaseConstructionSave::CurrentVersion;
	Save.ElapsedTicks = ElapsedTicks;
	Save.BaseLevel = BaseLevel;
	Save.ConstructionWorkers = ConstructionWorkers;
	Save.SecondsUntilNextTick = GetRemainingClockSeconds();
	Save.Facilities = MoveTemp(Entries);
	return true;
}

bool ABaseConstructionCoordinator::RestoreConstruction(const UBaseConstructionSave& Save)
{
	if (bAdvancingTick || bApplyingUpgrade || Save.Version != UBaseConstructionSave::CurrentVersion
		|| Save.BaseLevel < 1 || Save.BaseLevel > FMath::Max(1, UpgradeLevels.Num())
		|| Save.ElapsedTicks < 0 || Save.ConstructionWorkers < 0
		|| !FMath::IsFinite(Save.SecondsUntilNextTick) || Save.SecondsUntilNextTick < 0.0f
		|| Save.SecondsUntilNextTick > TickSeconds)
	{
		return false;
	}

	const int32 RestoredGradeCap = UpgradeLevels.IsValidIndex(Save.BaseLevel - 1)
		? UpgradeLevels[Save.BaseLevel - 1].InfrastructureGradeCap : 1;
	TArray<FBaseConstructionJob> Restored;
	Restored.Reserve(Save.Facilities.Num());
	TSet<FGuid> SeenIds;
	for (const FBaseConstructionEntry& Entry : Save.Facilities)
	{
		const UBaseFacilityDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Entry.FacilityId.IsValid() || SeenIds.Contains(Entry.FacilityId) || !IsValid(Definition)
			|| Definition->InfrastructureGrade < 1 || Definition->InfrastructureGrade > RestoredGradeCap
			|| Definition->RequiredWorkerTicks <= 0 || Entry.WorkerTicks < 0
			|| Entry.WorkerTicks > Definition->RequiredWorkerTicks
			|| (Entry.bPlaced && (Entry.Placement.ContainsNaN() || !Entry.Placement.IsRotationNormalized()
				|| Entry.Placement.GetScale3D().GetMin() <= UE_KINDA_SMALL_NUMBER)))
		{
			return false;
		}
		SeenIds.Add(Entry.FacilityId);
		FBaseConstructionJob& Job = Restored.AddDefaulted_GetRef();
		Job.FacilityId = Entry.FacilityId;
		Job.Definition = Definition;
		Job.Progress.WorkerTicks = Entry.WorkerTicks;
	}

	for (int32 Index = 0; Index < Restored.Num(); ++Index)
	{
		const FBaseConstructionEntry& Entry = Save.Facilities[Index];
		if (!Entry.bPlaced)
		{
			continue;
		}
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABasePlacedFacility* Actor = GetWorld()->SpawnActor<ABasePlacedFacility>(ABasePlacedFacility::StaticClass(),
			Entry.Placement, Spawn);
		Restored[Index].PlacedActor = Actor;
		if (!IsValid(Actor) || !Actor->SetDefinition(Entry.Definition.Get()))
		{
			for (const FBaseConstructionJob& Job : Restored)
			{
				if (IsValid(Job.PlacedActor))
				{
					Job.PlacedActor->Destroy();
				}
			}
			return false;
		}
	}

	TArray<FBaseConstructionJob> Previous = MoveTemp(Facilities);
	Facilities = MoveTemp(Restored);
	ElapsedTicks = Save.ElapsedTicks;
	BaseLevel = Save.BaseLevel;
	ConstructionWorkers = Save.ConstructionWorkers;
	NextTickDelay = Save.SecondsUntilNextTick;
	if (HasActorBegunPlay())
	{
		StartClock();
	}
	RefreshPower();
	for (const FBaseConstructionJob& Job : Facilities)
	{
		if (IsValid(Job.PlacedActor))
		{
			Job.PlacedActor->bDefinitionLocked = true;
			Job.PlacedActor->OnDestroyed.AddDynamic(this, &ABaseConstructionCoordinator::HandlePlacedFacilityDestroyed);
		}
	}
	for (const FBaseConstructionJob& Job : Previous)
	{
		if (IsValid(Job.PlacedActor))
		{
			Job.PlacedActor->OnDestroyed.RemoveDynamic(this, &ABaseConstructionCoordinator::HandlePlacedFacilityDestroyed);
			Job.PlacedActor->Destroy();
		}
	}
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
	if (ResearchWorkers > 0)
	{
		if (UPlanetResearchSubsystem* Research = GetWorld()->GetSubsystem<UPlanetResearchSubsystem>())
		{
			Research->ApplyWorkerTicks(ResearchWorkers);
		}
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
