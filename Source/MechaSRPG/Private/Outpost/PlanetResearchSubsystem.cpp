#include "Outpost/PlanetResearchSubsystem.h"

#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Production/ResourceInventoryComponent.h"

bool UPlanetResearchSubsystem::TryStart(const FPlanetResearchProject& Project,
	const ABaseConstructionCoordinator& Base, UResourceInventoryComponent* Inventory)
{
	if (bStartingProject || !ActiveResearch.IsNone() || Project.ResearchId.IsNone()
		|| CompletedResearch.Contains(Project.ResearchId) || Project.RequiredWorkerTicks <= 0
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
	ActiveResearch = Project.ResearchId;
	RemainingWorkerTicks = Project.RequiredWorkerTicks;
	UE_LOG(LogMechaSRPG, Display, TEXT("Planet research started: %s | Worker ticks %d"),
		*ActiveResearch.ToString(), RemainingWorkerTicks);
	return true;
}

void UPlanetResearchSubsystem::ApplyWorkerTicks(int32 WorkerTicks)
{
	if (ActiveResearch.IsNone() || WorkerTicks <= 0)
	{
		return;
	}
	RemainingWorkerTicks -= FMath::Min(WorkerTicks, RemainingWorkerTicks);
	if (RemainingWorkerTicks == 0)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Planet research completed: %s"), *ActiveResearch.ToString());
		CompletedResearch.Add(ActiveResearch);
		ActiveResearch = NAME_None;
	}
}

bool UPlanetResearchSubsystem::IsCompleted(FName ResearchId) const
{
	return CompletedResearch.Contains(ResearchId);
}
