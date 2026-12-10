#include "Combat/CombatTurnManager.h"
#include "Combat/DestructibleCover.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "Units/CombatUnit.h"

namespace
{
	constexpr float MovementRadius = 45.0f;
	constexpr float MovementHalfHeight = 65.0f;
	const FVector MovementCenterOffset(0, 0, MovementHalfHeight + 5.0f);
	const FVector GroundProbeOffset(0, 0, 10.0f);

	bool CanTakeCombatTurn(const ACombatUnit* Unit)
	{
		return IsValid(Unit) && !Unit->IsActorBeingDestroyed() && !Unit->IsCombatDisabled();
	}

	bool HasOperationalMount(const ACombatUnit* Unit, FName Mount)
	{
		int32 Health = 0;
		return Mount.IsNone() || (Unit && Unit->GetPartHealth(Mount, Health) && Health > 0);
	}
}

ACombatTurnManager::ACombatTurnManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ACombatTurnManager::BeginPlay()
{
	Super::BeginPlay();
	if (ShouldStartCombatOnBeginPlay())
	{
		StartConfiguredCombat();
	}
}

bool ACombatTurnManager::StartConfiguredCombat()
{
	return StartCombat(StartingRoster);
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
		if (!CanTakeCombatTurn(Unit) || Unit->GetWorld() != GetWorld() || AddedUnits.Contains(Unit))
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
	return CanTakeCombatTurn(Unit) ? Unit : nullptr;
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

const TCHAR* ACombatTurnManager::DescribeAttackResult(EDirectAttackResult Result, const TCHAR* HitFeedback)
{
	switch (Result)
	{
	case EDirectAttackResult::Hit:
		return HitFeedback;
	case EDirectAttackResult::Miss:
		return TEXT("Attack missed");
	case EDirectAttackResult::InvalidMount:
		return TEXT("Part unavailable");
	case EDirectAttackResult::OutOfRange:
		return TEXT("Target out of range");
	case EDirectAttackResult::Blocked:
		return TEXT("Line of sight blocked");
	case EDirectAttackResult::InsufficientActionPoints:
		return TEXT("Not enough AP");
	default:
		return TEXT("Cannot attack");
	}
}

EDirectAttackResult ACombatTurnManager::TryDirectAttack(ACombatUnit* Attacker, ACombatUnit* Defender, FName Mount, int32 Cost, int32 Damage,
	float MaxRange, float BaseHitChance, const UCurveFloat* ElevationPenalty)
{
	if (!Attacker || Attacker != GetActiveUnit() || Cost < 0 || Damage <= 0 || !FMath::IsFinite(BaseHitChance))
	{
		return EDirectAttackResult::InvalidAttack;
	}
	const EDirectAttackResult Eligibility = CheckDirectAttack(Attacker, Defender, Mount, MaxRange);
	if (Eligibility != EDirectAttackResult::Hit)
	{
		return Eligibility;
	}
	if (!TrySpendActiveUnitActionPoints(Attacker, Cost))
	{
		return EDirectAttackResult::InsufficientActionPoints;
	}
	return ResolveDirectAttack(Attacker, Defender, Mount, Damage, BaseHitChance, ElevationPenalty);
}

EDirectAttackResult ACombatTurnManager::CheckDirectAttack(ACombatUnit* Attacker, ACombatUnit* Defender, FName Mount, float MaxRange) const
{
	if (!CanTakeCombatTurn(Attacker) || Attacker->GetWorld() != GetWorld()
		|| !CanTakeCombatTurn(Defender) || Defender->GetWorld() != GetWorld()
		|| Attacker == Defender || !FMath::IsFinite(MaxRange) || MaxRange <= 0.0f)
	{
		return EDirectAttackResult::InvalidAttack;
	}
	int32 Health = 0;
	if (!Defender->GetPartHealth(Mount, Health) || Health <= 0)
	{
		return EDirectAttackResult::InvalidMount;
	}
	return CheckDirectAttackSpace(Attacker, Defender, MaxRange);
}

EDirectAttackResult ACombatTurnManager::CheckDirectAttackSpace(const AActor* Attacker, const AActor* Target, float MaxRange) const
{
	if (!FMath::IsFinite(MaxRange) || MaxRange <= 0.0f)
	{
		return EDirectAttackResult::InvalidAttack;
	}
	if (FVector::DistSquared(Attacker->GetActorLocation(), Target->GetActorLocation()) > FMath::Square(static_cast<double>(MaxRange)))
	{
		return EDirectAttackResult::OutOfRange;
	}

	FVector TraceStart, TraceEnd, BoundsExtent;
	Attacker->GetActorBounds(false, TraceStart, BoundsExtent);
	Target->GetActorBounds(false, TraceEnd, BoundsExtent);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatDirectAttack), false, Attacker);
	Query.AddIgnoredActor(Target);
	if (GetWorld()->LineTraceTestByChannel(TraceStart, TraceEnd, ECC_Visibility, Query))
	{
		return EDirectAttackResult::Blocked;
	}
	return EDirectAttackResult::Hit;
}

bool ACombatTurnManager::DoesDirectAttackHit(const AActor* Attacker, const AActor* Target, float BaseHitChance,
	const UCurveFloat* ElevationPenalty) const
{
	const float TargetHeightDelta = static_cast<float>(Target->GetActorLocation().Z - Attacker->GetActorLocation().Z);
	const float Chance = CalculateDirectHitChance(BaseHitChance, TargetHeightDelta, ElevationPenalty);
	return Chance >= 1.0f || (Chance > 0.0f && FMath::FRand() < Chance);
}

EDirectAttackResult ACombatTurnManager::ResolveDirectAttack(ACombatUnit* Attacker, ACombatUnit* Defender, FName Mount, int32 Damage,
	float BaseHitChance, const UCurveFloat* ElevationPenalty)
{
	if (!DoesDirectAttackHit(Attacker, Defender, BaseHitChance, ElevationPenalty))
	{
		return EDirectAttackResult::Miss;
	}

	Defender->ApplyPartDamage(Mount, Damage);
	return EDirectAttackResult::Hit;
}

EDirectAttackResult ACombatTurnManager::TryDirectAttackCover(ACombatUnit* Attacker, ADestructibleCover* Cover, int32 Cost, int32 Damage,
	float MaxRange, float BaseHitChance, const UCurveFloat* ElevationPenalty)
{
	if (!Attacker || Attacker != GetActiveUnit() || !IsValid(Cover) || Cover->IsActorBeingDestroyed() || Cover->GetWorld() != GetWorld()
		|| Cover->GetCoverHealth() == 0 || Cost < 0 || Damage <= 0 || !FMath::IsFinite(BaseHitChance))
	{
		return EDirectAttackResult::InvalidAttack;
	}
	const EDirectAttackResult Eligibility = CheckDirectAttackSpace(Attacker, Cover, MaxRange);
	if (Eligibility != EDirectAttackResult::Hit)
	{
		return Eligibility;
	}
	if (!TrySpendActiveUnitActionPoints(Attacker, Cost))
	{
		return EDirectAttackResult::InsufficientActionPoints;
	}
	if (!DoesDirectAttackHit(Attacker, Cover, BaseHitChance, ElevationPenalty))
	{
		return EDirectAttackResult::Miss;
	}
	Cover->ApplyCoverDamage(Damage);
	return EDirectAttackResult::Hit;
}

bool ACombatTurnManager::ReserveDirectReaction(ACombatUnit* Shooter, ACombatUnit* Target, FName Mount, int32 Cost, int32 Damage,
	float MaxRange, float BaseHitChance, UCurveFloat* ElevationPenalty, FName RequiredShooterMount)
{
	if (!Shooter || Shooter != GetActiveUnit() || Cost <= 0 || Damage <= 0 || !FMath::IsFinite(BaseHitChance)
		|| !HasOperationalMount(Shooter, RequiredShooterMount) || HasDirectReaction(Shooter)
		|| !TurnOrder.ContainsByPredicate([Target](const FCombatTurnEntry& Entry) { return Entry.Unit == Target; }))
	{
		return false;
	}

	const EDirectAttackResult Eligibility = CheckDirectAttack(Shooter, Target, Mount, MaxRange);
	if (Eligibility == EDirectAttackResult::InvalidAttack || Eligibility == EDirectAttackResult::InvalidMount
		|| !TrySpendActiveUnitActionPoints(Shooter, Cost))
	{
		return false;
	}

	FCombatDirectReaction& Reaction = DirectReactions.AddDefaulted_GetRef();
	Reaction.Shooter = Shooter;
	Reaction.Target = Target;
	Reaction.Mount = Mount;
	Reaction.RequiredShooterMount = RequiredShooterMount;
	Reaction.Damage = Damage;
	Reaction.MaxRange = MaxRange;
	Reaction.BaseHitChance = BaseHitChance;
	Reaction.ElevationPenalty = ElevationPenalty;
	return true;
}

bool ACombatTurnManager::HasDirectReaction(const ACombatUnit* Shooter) const
{
	return CanTakeCombatTurn(Shooter) && DirectReactions.ContainsByPredicate([Shooter](const FCombatDirectReaction& Reaction)
	{
		return Reaction.Shooter.Get() == Shooter && CanTakeCombatTurn(Reaction.Target.Get())
			&& HasOperationalMount(Shooter, Reaction.RequiredShooterMount);
	});
}

void ACombatTurnManager::ResolveDirectReactions(ACombatUnit* Mover)
{
	for (int32 Index = 0; Index < DirectReactions.Num() && GetActiveUnit() == Mover;)
	{
		const FCombatDirectReaction Reaction = DirectReactions[Index];
		ACombatUnit* Shooter = Reaction.Shooter.Get();
		if (!Shooter || !Reaction.Target.IsValid() || !HasOperationalMount(Shooter, Reaction.RequiredShooterMount))
		{
			DirectReactions.RemoveAt(Index);
			continue;
		}
		if (Reaction.Target.Get() != Mover)
		{
			++Index;
			continue;
		}

		const EDirectAttackResult Eligibility = CheckDirectAttack(Shooter, Mover, Reaction.Mount, Reaction.MaxRange);
		if (Eligibility == EDirectAttackResult::Blocked || Eligibility == EDirectAttackResult::OutOfRange)
		{
			++Index;
			continue;
		}

		DirectReactions.RemoveAt(Index);
		if (Eligibility == EDirectAttackResult::Hit)
		{
			const EDirectAttackResult Result = ResolveDirectAttack(Shooter, Mover, Reaction.Mount, Reaction.Damage,
				Reaction.BaseHitChance, Reaction.ElevationPenalty);
			OnDirectReactionResolved(Shooter, Mover, Result);
			Index = 0;
		}
	}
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
	ResolveDirectReactions(Unit);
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
			ActivateCurrentEntry(*Unit);
			return true;
		}
	}

	EndCombat();
	return false;
}

bool ACombatTurnManager::TryPromoteUpcomingUnit(ACombatUnit* Candidate)
{
	ACombatUnit* Active = GetActiveUnit();
	if (!Active || !CanTakeCombatTurn(Candidate) || Active == Candidate
		|| Active->GetActionPoints() != Active->GetTurnActionPointBudget(TurnOrder[ActiveIndex].ActionPointBudget))
	{
		return false;
	}
	const int32 CandidateIndex = TurnOrder.IndexOfByPredicate([Candidate](const FCombatTurnEntry& Entry)
	{
		return Entry.Unit == Candidate;
	});
	if (CandidateIndex <= ActiveIndex)
	{
		return false;
	}
	Active->BeginTurn(0);
	TurnOrder.Swap(ActiveIndex, CandidateIndex);
	ActivateCurrentEntry(*Candidate);
	return true;
}

void ACombatTurnManager::ActivateCurrentEntry(ACombatUnit& Unit)
{
	DirectReactions.RemoveAll([&Unit](const FCombatDirectReaction& Reaction)
	{
		return !CanTakeCombatTurn(Reaction.Shooter.Get()) || !CanTakeCombatTurn(Reaction.Target.Get()) || Reaction.Shooter.Get() == &Unit;
	});
	Unit.BeginTurn(Unit.GetTurnActionPointBudget(TurnOrder[ActiveIndex].ActionPointBudget));
}

void ACombatTurnManager::EndCombat()
{
	if (ACombatUnit* Unit = GetActiveUnit())
	{
		Unit->BeginTurn(0);
	}
	TurnOrder.Reset();
	DirectReactions.Reset();
	ActiveIndex = INDEX_NONE;
}
