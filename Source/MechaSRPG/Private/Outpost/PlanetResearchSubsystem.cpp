#include "Outpost/PlanetResearchSubsystem.h"

#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Production/ResourceInventoryComponent.h"

bool FPlanetResearchState::IsValid() const
{
	return !CompletedResearch.Contains(NAME_None)
		&& (ActiveResearch.IsNone() ? RemainingWorkerTicks == 0
			: RemainingWorkerTicks > 0 && !CompletedResearch.Contains(ActiveResearch));
}

bool UPlanetResearchSubsystem::CanRestoreState(const FPlanetResearchState& SavedState) const
{
	return !bStartingProject && SavedState.IsValid();
}

void UPlanetResearchSubsystem::RestoreValidatedState(const FPlanetResearchState& SavedState)
{
	check(CanRestoreState(SavedState));
	State = SavedState;
}

bool UPlanetResearchSubsystem::TryStart(const FPlanetResearchProject& Project,
	const ABaseConstructionCoordinator& Base, UResourceInventoryComponent* Inventory)
{
	if (bStartingProject || !State.ActiveResearch.IsNone() || Project.ResearchId.IsNone()
		|| State.CompletedResearch.Contains(Project.ResearchId) || Project.RequiredWorkerTicks <= 0
		|| Project.MaterialCost.IsEmpty() || Base.GetWorld() != GetWorld() || !Base.IsResearchUnlocked(Project.ResearchId)
		|| !IsValid(Inventory) || Inventory->GetWorld() != GetWorld())
	{
		return false;
	}

	TGuardValue<bool> StartingProject(bStartingProject, true);
	if (!Inventory->TryExchange(Project.MaterialCost, {}))
	{
		return false;
	}
	State.ActiveResearch = Project.ResearchId;
	State.RemainingWorkerTicks = Project.RequiredWorkerTicks;
	UE_LOG(LogMechaSRPG, Display, TEXT("Planet research started: %s | Worker ticks %d"),
		*State.ActiveResearch.ToString(), State.RemainingWorkerTicks);
	return true;
}

void UPlanetResearchSubsystem::ApplyWorkerTicks(int32 WorkerTicks)
{
	if (State.ActiveResearch.IsNone() || WorkerTicks <= 0)
	{
		return;
	}
	State.RemainingWorkerTicks -= FMath::Min(WorkerTicks, State.RemainingWorkerTicks);
	if (State.RemainingWorkerTicks == 0)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Planet research completed: %s"), *State.ActiveResearch.ToString());
		State.CompletedResearch.Add(State.ActiveResearch);
		State.ActiveResearch = NAME_None;
	}
}

bool UPlanetResearchSubsystem::IsCompleted(FName ResearchId) const
{
	return State.CompletedResearch.Contains(ResearchId);
}
