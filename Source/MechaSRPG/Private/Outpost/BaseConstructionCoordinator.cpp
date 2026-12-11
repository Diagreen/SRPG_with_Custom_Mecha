#include "Outpost/BaseConstructionCoordinator.h"
#include "Production/ResourceInventoryComponent.h"
#include "MechaSRPG.h"

#include "Outpost/BaseConstructionSave.h"
#include "Outpost/BaseFacilityDefinition.h"
#include "Outpost/BasePlacedFacility.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ABaseConstructionCoordinator::BeginPlay()
{
	Super::BeginPlay();
	if (bEnableWorkforce)
	{
		ManagerCount = FMath::Max(0, WorkforceRules.StartingManagers);
		ResearchPercent = FMath::Clamp(WorkforceRules.ResearchPercent, 0, 100);
	}
	StartClock();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController();
		(bEnableClockControls || bEnableWorkforce || IsValid(UpgradeStockOwner)) && IsValid(Player) && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			if (IsValid(UpgradeStockOwner))
			{
				InputComponent->BindKey(EKeys::U, IE_Pressed, this, &ABaseConstructionCoordinator::RequestUpgrade);
				if (!ResearchProject.ResearchId.IsNone() || !AdditionalResearchProjects.IsEmpty())
				{
					InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ABaseConstructionCoordinator::RequestResearch);
				}
			}
			if (bEnableWorkforce)
			{
				InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ABaseConstructionCoordinator::ToggleWorkforcePanel);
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
	if (bRunClockStopped || bAdvancingTick || bClockPaused == bPaused)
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

void ABaseConstructionCoordinator::StopClockForRunEnd()
{
	NextTickDelay = GetRemainingClockSeconds();
	bRunClockStopped = true;
	bClockPaused = true;
	GetWorldTimerManager().ClearTimer(ClockTimer);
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
	if (WorkforcePanel.IsValid())
	{
		ToggleWorkforcePanel();
	}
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

int32 ABaseConstructionCoordinator::GetAssignedResearchWorkers() const
{
	return bEnableWorkforce ? int64(ManagerCount) * ResearchPercent / 100 : ResearchWorkers;
}

int32 ABaseConstructionCoordinator::GetAssignedConstructionWorkers() const
{
	return bEnableWorkforce ? ManagerCount - GetAssignedResearchWorkers() : ConstructionWorkers;
}

void ABaseConstructionCoordinator::SetResearchAllocation(int32 Percent)
{
	ResearchPercent = FMath::Clamp(Percent, 0, 100);
	OnConstructionChanged.Broadcast();
}

void ABaseConstructionCoordinator::AdvanceWorkforce()
{
	const int32 Interval = WorkforceRules.ArrivalIntervalTicks;
	if (bEnableWorkforce && Interval > 0 && ElapsedTicks % Interval == 0
		&& int64(ManagerCount) + FMath::Max(0, WorkforceRules.PilotResidents) < WorkforceRules.HousingCapacity)
	{
		++ManagerCount;
		UE_LOG(LogMechaSRPG, Display, TEXT("Base workforce arrival | Managers %d | Construction %d | Research %d"),
			ManagerCount, GetAssignedConstructionWorkers(), GetAssignedResearchWorkers());
	}
}

void ABaseConstructionCoordinator::AdvanceSurvival()
{
	if (!bEnableWorkforce || !IsValid(MealStockOwner) || ManagerCount == 0
		|| ElapsedTicks % TicksPerDay != SurvivalRules.MealTickOfDay)
	{
		return;
	}
	const bool bFed = Survival.EatMeal(SurvivalRules, ManagerCount,
		MealStockOwner->FindComponentByClass<UResourceInventoryComponent>());
	UE_LOG(LogMechaSRPG, Display, TEXT("Base meal: %s | Managers %d | Hunger %d | Morale %d"),
		bFed ? TEXT("served") : TEXT("missed"), ManagerCount, Survival.Hunger, Survival.Morale);
	if (Survival.Hunger == 100)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Base workforce returned to fleet due to hunger | Managers %d"), ManagerCount);
		ManagerCount = 0;
		Survival = {};
		ConstructionWorkRemainder = 0.0f;
		ResearchWorkRemainder = 0.0f;
	}
}

int32 ABaseConstructionCoordinator::GetEffectiveWork(int32 AssignedWorkers, double& Remainder) const
{
	if (!bEnableWorkforce || !IsValid(MealStockOwner) || AssignedWorkers <= 0)
	{
		return AssignedWorkers;
	}
	const double Work = double(AssignedWorkers) * Survival.GetWorkMultiplier(SurvivalRules) + Remainder;
	const int32 WholeWork = FMath::FloorToInt32(Work);
	Remainder = Work - WholeWork;
	return WholeWork;
}

void ABaseConstructionCoordinator::ToggleWorkforcePanel()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (WorkforcePanel.IsValid())
	{
		if (Viewport)
		{
			Viewport->RemoveViewportWidgetContent(WorkforcePanel.ToSharedRef());
		}
		WorkforcePanel.Reset();
		if (IsValid(Player))
		{
			Player->SetShowMouseCursor(false);
			Player->SetInputMode(FInputModeGameOnly());
		}
		return;
	}
	if (!Viewport || !IsValid(Player) || IsActorBeingDestroyed())
	{
		return;
	}

	const TWeakObjectPtr<ABaseConstructionCoordinator> Base(this);
	WorkforcePanel = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(16)
		[
			SNew(SBorder).Padding(12)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text_Lambda([Base]
					{
						if (!Base.IsValid())
						{
							return FText::GetEmpty();
						}
						return FText::FromString(FString::Printf(
							TEXT("Managers %d | Construction %d | Research %d\nResearch allocation %d%% [F2 to close]"),
							Base->ManagerCount, Base->GetAssignedConstructionWorkers(),
							Base->GetAssignedResearchWorkers(), Base->ResearchPercent)
							+ (IsValid(Base->MealStockOwner) ? FString::Printf(TEXT("\nHunger %d | Morale %d"),
								Base->Survival.Hunger, Base->Survival.Morale) : FString()));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(SSlider).StepSize(0.01f).MouseUsesStep(true)
					.Value_Lambda([Base] { return Base.IsValid() ? Base->ResearchPercent / 100.0f : 0.0f; })
					.OnValueChanged_Lambda([Base](float Value)
					{
						if (Base.IsValid())
						{
							Base->SetResearchAllocation(FMath::RoundToInt(Value * 100.0f));
						}
					})
				]
			]
		];
	Viewport->AddViewportWidgetContent(WorkforcePanel.ToSharedRef(), 10);
	Player->SetShowMouseCursor(true);
	FInputModeGameAndUI PanelInput;
	PanelInput.SetHideCursorDuringCapture(false);
	Player->SetInputMode(PanelInput);
}

void ABaseConstructionCoordinator::SetResearchWorkers(int32 Workers)
{
	ResearchWorkers = FMath::Max(0, Workers);
}

void ABaseConstructionCoordinator::RequestResearch()
{
	UPlanetResearchSubsystem* Research = GetWorld()->GetSubsystem<UPlanetResearchSubsystem>();
	if (!Research || !IsValid(UpgradeStockOwner))
	{
		return;
	}
	const auto CanSelect = [this, Research](const FPlanetResearchProject& Project)
	{
		return !Project.ResearchId.IsNone() && IsResearchUnlocked(Project.ResearchId)
			&& !Research->IsCompleted(Project.ResearchId);
	};
	const FPlanetResearchProject* Project = CanSelect(ResearchProject)
		? &ResearchProject : AdditionalResearchProjects.FindByPredicate(CanSelect);
	if (!Project || !Research->TryStart(*Project, *this, UpgradeStockOwner->FindComponentByClass<UResourceInventoryComponent>()))
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Planet research unavailable: %s"),
			Project ? *Project->ResearchId.ToString() : TEXT("No unlocked project"));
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
	Save.SavedManagerCount = bEnableWorkforce ? ManagerCount : INDEX_NONE;
	Save.SavedResearchPercent = bEnableWorkforce ? ResearchPercent : INDEX_NONE;
	Save.Survival = Survival;
	const UPlanetResearchSubsystem* Research = ResearchProject.ResearchId.IsNone() && AdditionalResearchProjects.IsEmpty()
		? nullptr : GetWorld()->GetSubsystem<UPlanetResearchSubsystem>();
	Save.bHasPlanetResearch = Research != nullptr;
	Save.PlanetResearch = Research ? Research->GetState() : FPlanetResearchState{};
	Save.ConstructionWorkRemainder = ConstructionWorkRemainder;
	Save.ResearchWorkRemainder = ResearchWorkRemainder;
	Save.ConstructionWorkers = ConstructionWorkers;
	Save.SecondsUntilNextTick = GetRemainingClockSeconds();
	Save.Facilities = MoveTemp(Entries);
	return true;
}

bool ABaseConstructionCoordinator::RestoreConstruction(const UBaseConstructionSave& Save)
{
	return RestoreConstructionState(Save, true);
}

bool ABaseConstructionCoordinator::RestoreConstructionState(const UBaseConstructionSave& Save, bool bNotify)
{
	if (bAdvancingTick || bApplyingUpgrade || Save.Version != UBaseConstructionSave::CurrentVersion
		|| Save.BaseLevel < 1 || Save.BaseLevel > FMath::Max(1, UpgradeLevels.Num())
		|| Save.SavedManagerCount < INDEX_NONE || Save.SavedResearchPercent < INDEX_NONE
		|| Save.SavedResearchPercent > 100
		|| ((Save.SavedManagerCount == INDEX_NONE) != (Save.SavedResearchPercent == INDEX_NONE))
		|| Save.Survival.Hunger < 0 || Save.Survival.Hunger > 100
		|| Save.Survival.Morale < 0 || Save.Survival.Morale > 100
		|| !(Save.ConstructionWorkRemainder >= 0.0f && Save.ConstructionWorkRemainder < 1.0f)
		|| !(Save.ResearchWorkRemainder >= 0.0f && Save.ResearchWorkRemainder < 1.0f)
		|| Save.ElapsedTicks < 0 || Save.ConstructionWorkers < 0
		|| !FMath::IsFinite(Save.SecondsUntilNextTick) || Save.SecondsUntilNextTick < 0.0f
		|| Save.SecondsUntilNextTick > TickSeconds)
	{
		return false;
	}

	UPlanetResearchSubsystem* Research = nullptr;
	if (Save.bHasPlanetResearch)
	{
		Research = GetWorld()->GetSubsystem<UPlanetResearchSubsystem>();
		if ((ResearchProject.ResearchId.IsNone() && AdditionalResearchProjects.IsEmpty())
			|| !Research || !Research->CanRestoreState(Save.PlanetResearch))
		{
			return false;
		}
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
	Survival = Save.Survival;
	if (Research)
	{
		Research->RestoreValidatedState(Save.PlanetResearch);
	}
	ConstructionWorkRemainder = Save.ConstructionWorkRemainder;
	ResearchWorkRemainder = Save.ResearchWorkRemainder;
	if (bEnableWorkforce)
	{
		ManagerCount = Save.SavedManagerCount == INDEX_NONE ? FMath::Max(0, WorkforceRules.StartingManagers) : Save.SavedManagerCount;
		ResearchPercent = Save.SavedResearchPercent == INDEX_NONE
			? FMath::Clamp(WorkforceRules.ResearchPercent, 0, 100) : Save.SavedResearchPercent;
	}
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
	if (bNotify)
	{
		OnConstructionChanged.Broadcast();
	}
	return true;
}

void ABaseConstructionCoordinator::AdvanceTick()
{
	TGuardValue<bool> Advancing(bAdvancingTick, true);
	if (ElapsedTicks < MAX_int64)
	{
		++ElapsedTicks;
	}
	AdvanceWorkforce();
	AdvanceSurvival();
	int32 AvailableWorkers = GetEffectiveWork(GetAssignedConstructionWorkers(), ConstructionWorkRemainder);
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
	const int32 AssignedResearchWorkers = GetEffectiveWork(GetAssignedResearchWorkers(), ResearchWorkRemainder);
	if (AssignedResearchWorkers > 0)
	{
		if (UPlanetResearchSubsystem* Research = GetWorld()->GetSubsystem<UPlanetResearchSubsystem>())
		{
			Research->ApplyWorkerTicks(AssignedResearchWorkers);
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
