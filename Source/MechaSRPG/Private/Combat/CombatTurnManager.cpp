#include "Combat/CombatTurnManager.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "Units/CombatUnit.h"

namespace
{
	constexpr float MovementRadius = 45.0f;
	constexpr float MovementHalfHeight = 65.0f;
	const FVector MovementCenterOffset(0, 0, MovementHalfHeight + 5.0f);
	const FVector GroundProbeOffset(0, 0, 10.0f);
}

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

float ACombatTurnManager::CalculateDirectHitChance(float BaseHitChance, float TargetHeightDelta, const UCurveFloat* ElevationPenalty)
{
	if (!FMath::IsFinite(BaseHitChance) || !FMath::IsFinite(TargetHeightDelta))
	{
		return 0.0f;
	}

	const float BaseChance = FMath::Clamp(BaseHitChance, 0.0f, 1.0f);
	if (!ElevationPenalty || TargetHeightDelta <= 0.0f)
	{
		return BaseChance;
	}

	const float Penalty = ElevationPenalty->GetFloatValue(TargetHeightDelta);
	return FMath::IsFinite(Penalty) ? FMath::Max(0.0f, BaseChance - FMath::Clamp(Penalty, 0.0f, 1.0f)) : 0.0f;
}

EDirectAttackResult ACombatTurnManager::TryDirectAttack(ACombatUnit* Attacker, ACombatUnit* Defender, FName Mount, int32 Cost, int32 Damage,
	float MaxRange, float BaseHitChance, const UCurveFloat* ElevationPenalty)
{
	if (!Attacker || Attacker != GetActiveUnit() || !IsValid(Defender) || Defender->IsActorBeingDestroyed()
		|| Attacker == Defender || Defender->GetWorld() != GetWorld() || Cost < 0 || Damage <= 0
		|| !FMath::IsFinite(MaxRange) || MaxRange <= 0.0f || !FMath::IsFinite(BaseHitChance))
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

	const float TargetHeightDelta = static_cast<float>(Defender->GetActorLocation().Z - Attacker->GetActorLocation().Z);
	const float Chance = CalculateDirectHitChance(BaseHitChance, TargetHeightDelta, ElevationPenalty);
	if (Chance <= 0.0f || (Chance < 1.0f && FMath::FRand() >= Chance))
	{
		return EDirectAttackResult::Miss;
	}

	Defender->ApplyPartDamage(Mount, Damage);
	return EDirectAttackResult::Hit;
}

ECombatMoveResult ACombatTurnManager::TryMoveUnit(ACombatUnit* Unit, FVector Destination, int32 Cost, float MaxDistance)
{
	if (!Unit || Unit != GetActiveUnit() || Destination.ContainsNaN() || Cost < 0
		|| !FMath::IsFinite(MaxDistance) || MaxDistance <= 0.0f)
	{
		return ECombatMoveResult::InvalidMove;
	}

	const FVector Start = Unit->GetActorLocation();
	if (!FMath::IsNearlyEqual(Start.Z, Destination.Z) || Start.Equals(Destination))
	{
		return ECombatMoveResult::InvalidMove;
	}
	if (FVector::DistSquared(Start, Destination) > FMath::Square(static_cast<double>(MaxDistance) + UE_KINDA_SMALL_NUMBER))
	{
		return ECombatMoveResult::OutOfRange;
	}
	if (Cost > Unit->GetActionPoints())
	{
		return ECombatMoveResult::InsufficientActionPoints;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatMovement), false, Unit);
	if (GetWorld()->SweepTestByChannel(Start + MovementCenterOffset, Destination + MovementCenterOffset,
		FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(MovementRadius, MovementHalfHeight), Query))
	{
		return ECombatMoveResult::Blocked;
	}
	for (const FCombatTurnEntry& Entry : TurnOrder)
	{
		const ACombatUnit* Other = Entry.Unit.Get();
		if (Other != Unit && IsValid(Other) && !Other->IsActorBeingDestroyed()
			&& FMath::PointDistToSegmentSquared(Other->GetActorLocation(), Start, Destination) < FMath::Square(2.0f * MovementRadius))
		{
			return ECombatMoveResult::Blocked;
		}
	}
	if (!GetWorld()->LineTraceTestByChannel(Destination + GroundProbeOffset, Destination - GroundProbeOffset, ECC_Visibility, Query))
	{
		return ECombatMoveResult::Unsupported;
	}

	const int32 PreviousBudget = Unit->GetActionPoints();
	Unit->TrySpendActionPoints(Cost);
	if (!Unit->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics))
	{
		Unit->BeginTurn(PreviousBudget);
		return ECombatMoveResult::InvalidMove;
	}
	return ECombatMoveResult::Moved;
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
