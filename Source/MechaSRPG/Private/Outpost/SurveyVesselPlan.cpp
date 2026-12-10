#include "Outpost/SurveyVesselPlan.h"
#include "Assembly/AssemblyDefinition.h"

bool USurveyVesselPlan::HasValidAssembly() const
{
	TMap<FName, int32> Health;
	if (!IsValid(Assembly) || !Assembly->TryBuildStartingHealth(Health))
	{
		return false;
	}

	const bool bHasHull = Assembly->Mounts.ContainsByPredicate([](const FAssemblyMount& Mount)
	{
		return Mount.Slot == EPartSlot::Body;
	});
	const bool bHasThruster = Assembly->Mounts.ContainsByPredicate([](const FAssemblyMount& Mount)
	{
		return Mount.Slot == EPartSlot::Thruster;
	});
	return bHasHull && bHasThruster;
}
