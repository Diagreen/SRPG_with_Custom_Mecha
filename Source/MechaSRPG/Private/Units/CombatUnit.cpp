#include "Units/CombatUnit.h"
#include "Components/SceneComponent.h"

ACombatUnit::ACombatUnit()
{
	PrimaryActorTick.bCanEverTick = false;
	UnitRoot = CreateDefaultSubobject<USceneComponent>(TEXT("UnitRoot"));
	SetRootComponent(UnitRoot);
}

void ACombatUnit::BeginTurn(int32 ActionPointBudget)
{
	ActionPoints = FMath::Max(0, ActionPointBudget);
}

bool ACombatUnit::TrySpendActionPoints(int32 Cost)
{
	if (Cost < 0 || Cost > ActionPoints)
	{
		return false;
	}

	ActionPoints -= Cost;
	return true;
}

void ACombatUnit::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	PartHealth.Reset();
	for (const TPair<FName, int32>& Part : StartingPartHealth)
	{
		if (!Part.Key.IsNone() && Part.Value > 0)
		{
			PartHealth.Add(Part.Key, Part.Value);
		}
	}
}

bool ACombatUnit::GetPartHealth(FName PartId, int32& CurrentHP) const
{
	const int32* Health = PartHealth.Find(PartId);
	CurrentHP = Health ? *Health : 0;
	return Health != nullptr;
}

int32 ACombatUnit::ApplyPartDamage(FName PartId, int32 Damage)
{
	int32* Health = PartHealth.Find(PartId);
	if (!Health || *Health == 0 || Damage <= 0)
	{
		return 0;
	}

	const int32 AppliedDamage = FMath::Min(Damage, *Health);
	*Health -= AppliedDamage;
	const int32 RemainingHealth = *Health;
	OnPartHealthChanged(PartId, RemainingHealth);
	if (RemainingHealth == 0)
	{
		K2_OnPartDestroyed(PartId);
	}
	return AppliedDamage;
}
