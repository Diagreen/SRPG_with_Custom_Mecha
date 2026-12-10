#include "Combat/CombatTurnManager.h"
#include "Engine/World.h"
#include "Units/CombatUnit.h"

ACombatTurnManager::ACombatTurnManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ACombatTurnManager::BeginPlay()
{
	Super::BeginPlay();
	StartCombat(StartingRoster);
}

void ACombatTurnManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndCombat();
	Super::EndPlay(EndPlayReason);
}

bool ACombatTurnManager::StartCombat(const TArray<FCombatTurnEntry>& Roster)
{
	if (!TurnOrder.IsEmpty())
	{
		return false;
	}

	TSet<ACombatUnit*> AddedUnits;
	for (const FCombatTurnEntry& Entry : Roster)
	{
		ACombatUnit* Unit = Entry.Unit.Get();
		if (!IsValid(Unit) || Unit->IsActorBeingDestroyed() || Unit->GetWorld() != GetWorld() || AddedUnits.Contains(Unit))
		{
			continue;
		}

		AddedUnits.Add(Unit);
		Unit->BeginTurn(0);
		TurnOrder.Add(Entry);
	}

	return AdvanceTurn();
}

ACombatUnit* ACombatTurnManager::GetActiveUnit() const
{
	if (!TurnOrder.IsValidIndex(ActiveIndex))
	{
		return nullptr;
	}

	ACombatUnit* Unit = TurnOrder[ActiveIndex].Unit.Get();
	return IsValid(Unit) && !Unit->IsActorBeingDestroyed() ? Unit : nullptr;
}

bool ACombatTurnManager::TrySpendActiveUnitActionPoints(ACombatUnit* Unit, int32 Cost)
{
	return Unit && Unit == GetActiveUnit() && Unit->TrySpendActionPoints(Cost);
}

EDirectAttackResult ACombatTurnManager::TryDirectAttack(ACombatUnit* Attacker, ACombatUnit* Defender, FName Mount, int32 Cost, int32 Damage, float MaxRange)
{
	if (!Attacker || Attacker != GetActiveUnit() || !IsValid(Defender) || Defender->IsActorBeingDestroyed()
		|| Attacker == Defender || Defender->GetWorld() != GetWorld() || Cost < 0 || Damage <= 0
		|| !FMath::IsFinite(MaxRange) || MaxRange <= 0.0f)
	{
		return EDirectAttackResult::InvalidAttack;
	}

	int32 Health = 0;
	if (!Defender->GetPartHealth(Mount, Health) || Health <= 0)
	{
		return EDirectAttackResult::InvalidMount;
	}
	if (FVector::DistSquared(Attacker->GetActorLocation(), Defender->GetActorLocation()) > FMath::Square(static_cast<double>(MaxRange)))
	{
		return EDirectAttackResult::OutOfRange;
	}

	FVector TraceStart, TraceEnd, BoundsExtent;
	Attacker->GetActorBounds(false, TraceStart, BoundsExtent);
	Defender->GetActorBounds(false, TraceEnd, BoundsExtent);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatDirectAttack), false, Attacker);
	Query.AddIgnoredActor(Defender);
	if (GetWorld()->LineTraceTestByChannel(TraceStart, TraceEnd, ECC_Visibility, Query))
	{
		return EDirectAttackResult::Blocked;
	}
	if (!TrySpendActiveUnitActionPoints(Attacker, Cost))
	{
		return EDirectAttackResult::InsufficientActionPoints;
	}

	Defender->ApplyPartDamage(Mount, Damage);
	return EDirectAttackResult::Hit;
}

bool ACombatTurnManager::AdvanceTurn()
{
	if (ACombatUnit* PreviousUnit = GetActiveUnit())
	{
		PreviousUnit->BeginTurn(0);
	}

	for (int32 Checked = 0; Checked < TurnOrder.Num(); ++Checked)
	{
		ActiveIndex = (ActiveIndex + 1) % TurnOrder.Num();
		if (ACombatUnit* Unit = GetActiveUnit())
		{
			Unit->BeginTurn(TurnOrder[ActiveIndex].ActionPointBudget);
			return true;
		}
	}

	EndCombat();
	return false;
}

void ACombatTurnManager::EndCombat()
{
	if (ACombatUnit* Unit = GetActiveUnit())
	{
		Unit->BeginTurn(0);
	}
	TurnOrder.Reset();
	ActiveIndex = INDEX_NONE;
}
