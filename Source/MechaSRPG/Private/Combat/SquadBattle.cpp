#include "Combat/SquadBattle.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"
#include "Units/PartDamageTarget.h"

namespace
{
	constexpr int32 AttackCost = 1;
	constexpr int32 Damage = 10;
	constexpr float Range = 600.0f;
	constexpr float MoveDistance = 150.0f;

	bool IsAvailable(const FCombatTurnEntry& Entry)
	{
		return IsValid(Entry.Unit) && !Entry.Unit->IsActorBeingDestroyed() && !Entry.Unit->IsCombatDisabled();
	}
}

ASquadBattle::ASquadBattle()
{
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SquadReadout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18.0f);
}

void ASquadBattle::BeginPlay()
{
	Super::BeginPlay();
	if (!Allies.ContainsByPredicate(IsAvailable) || !Enemies.ContainsByPredicate(IsAvailable)
		|| Allies.ContainsByPredicate([this](const FCombatTurnEntry& Ally)
		{
			return Ally.Unit && Enemies.ContainsByPredicate([&Ally](const FCombatTurnEntry& Enemy) { return Enemy.Unit == Ally.Unit; });
		}))
	{
		Result = ESquadBattleResult::Draw;
		Readout->SetText(FText::FromString(TEXT("Squad roster unavailable")));
		return;
	}
	TArray<FCombatTurnEntry> Roster = Allies;
	Roster.Append(Enemies);
	for (const FCombatTurnEntry& Entry : Roster)
	{
		if (IsAvailable(Entry))
		{
			Entry.Unit->OnCombatDisabled.AddUniqueDynamic(this, &ASquadBattle::HandleUnitDisabled);
		}
	}
	if (StartCombat(Roster))
	{
		EnterActiveTurn();
	}
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASquadBattle::CycleTargetFromInput);
			InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ASquadBattle::CycleAllyFromInput);
			InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASquadBattle::EndTurnFromInput);
			InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ASquadBattle::AttackLeft);
			InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ASquadBattle::AttackRight);
			InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASquadBattle::AttackBody);
			const auto BindMove = [this](FKey Key, FVector2D Direction)
			{
				FInputKeyBinding Binding(FInputChord(Key), IE_Pressed);
				Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ASquadBattle::MoveFromInput, Direction);
				InputComponent->KeyBindings.Add(MoveTemp(Binding));
			};
			BindMove(EKeys::Up, FVector2D(-1, 0));
			BindMove(EKeys::Down, FVector2D(1, 0));
			BindMove(EKeys::Left, FVector2D(0, 1));
			BindMove(EKeys::Right, FVector2D(0, -1));
		}
	}
}

void ASquadBattle::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(EnemyTimer);
	Super::EndPlay(Reason);
}

bool ASquadBattle::IsPlayerTurn() const
{
	const ACombatUnit* Active = GetActiveUnit();
	return Result == ESquadBattleResult::InProgress && Active
		&& Allies.ContainsByPredicate([Active](const FCombatTurnEntry& Entry) { return Entry.Unit == Active; });
}

ACombatUnit* ASquadBattle::GetSelectedTarget() const
{
	return Enemies.IsValidIndex(SelectedEnemyIndex) && IsAvailable(Enemies[SelectedEnemyIndex])
		? Enemies[SelectedEnemyIndex].Unit.Get() : nullptr;
}

bool ASquadBattle::SelectNextTarget()
{
	if (!IsPlayerTurn())
	{
		return false;
	}
	for (int32 Offset = 1; Offset <= Enemies.Num(); ++Offset)
	{
		const int32 Index = (SelectedEnemyIndex + Offset) % Enemies.Num();
		if (IsAvailable(Enemies[Index]))
		{
			SelectedEnemyIndex = Index;
			UpdateReadout();
			return true;
		}
	}
	return false;
}

bool ASquadBattle::TryPlayerAttack(FName Mount)
{
	if (!IsPlayerTurn())
	{
		return false;
	}
	const EDirectAttackResult Attack = TryDirectAttack(GetActiveUnit(), GetSelectedTarget(), Mount, AttackCost, Damage, Range);
	if (Result == ESquadBattleResult::InProgress)
	{
		UpdateReadout(Attack == EDirectAttackResult::Hit ? TEXT("Hit") : TEXT("Attack unavailable"));
	}
	return Attack == EDirectAttackResult::Hit || Attack == EDirectAttackResult::Miss;
}

bool ASquadBattle::SelectNextAlly()
{
	if (!IsPlayerTurn())
	{
		return false;
	}
	const ACombatUnit* Active = GetActiveUnit();
	const int32 ActiveAllyIndex = Allies.IndexOfByPredicate([Active](const FCombatTurnEntry& Entry) { return Entry.Unit == Active; });
	for (int32 Offset = 1; Offset < Allies.Num(); ++Offset)
	{
		const FCombatTurnEntry& Candidate = Allies[(ActiveAllyIndex + Offset) % Allies.Num()];
		if (TryPromoteUpcomingUnit(Candidate.Unit))
		{
			EnterActiveTurn();
			return true;
		}
	}
	UpdateReadout(TEXT("Only allies waiting to act can switch before spending AP"));
	return false;
}

bool ASquadBattle::TryPlayerMove(FVector2D Direction)
{
	if (!IsPlayerTurn() || Direction.ContainsNaN() || Direction.IsNearlyZero())
	{
		return false;
	}
	ACombatUnit* Active = GetActiveUnit();
	const FVector2D Offset = Direction.GetSafeNormal() * MoveDistance;
	const bool bMoved = TryMoveUnit(Active, Active->GetActorLocation() + FVector(Offset, 0.0f), 1, MoveDistance)
		== ECombatMoveResult::Moved;
	UpdateReadout(bMoved ? TEXT("") : TEXT("Movement unavailable"));
	return bMoved;
}

bool ASquadBattle::TryEndPlayerTurn()
{
	return IsPlayerTurn() && AdvanceSquadTurn();
}

bool ASquadBattle::AdvanceSquadTurn()
{
	if (CheckBattleResult() || !AdvanceTurn())
	{
		return false;
	}
	EnterActiveTurn();
	return true;
}

void ASquadBattle::EnterActiveTurn()
{
	if (IsPlayerTurn())
	{
		if (!GetSelectedTarget())
		{
			SelectNextTarget();
		}
	}
	else if (GetActiveUnit())
	{
		GetWorldTimerManager().SetTimer(EnemyTimer, this, &ASquadBattle::ExecuteEnemyTurn, 0.35f, false);
	}
	UpdateReadout();
}

void ASquadBattle::ExecuteEnemyTurn()
{
	ACombatUnit* Active = GetActiveUnit();
	if (!Active || IsPlayerTurn() || Result != ESquadBattleResult::InProgress)
	{
		return;
	}
	if (Active->GetActionPoints() > 0)
	{
		for (const FCombatTurnEntry& Ally : Allies)
		{
			if (!IsAvailable(Ally))
			{
				continue;
			}
			if (TryDirectAttack(Active, Ally.Unit, APartDamageTarget::BodyMount, AttackCost, Damage, Range) == EDirectAttackResult::Hit)
			{
				if (Result == ESquadBattleResult::InProgress)
				{
					EnterActiveTurn();
				}
				return;
			}
		}
		const FCombatTurnEntry* Target = Allies.FindByPredicate(IsAvailable);
		if (Target)
		{
			FVector Offset = Target->Unit->GetActorLocation() - Active->GetActorLocation();
			Offset.Z = 0.0f;
			const FVector Destination = Active->GetActorLocation() + Offset.GetClampedToMaxSize(MoveDistance);
			if (TryMoveUnit(Active, Destination, 1, MoveDistance) == ECombatMoveResult::Moved)
			{
				EnterActiveTurn();
				return;
			}
		}
	}
	AdvanceSquadTurn();
}

void ASquadBattle::HandleUnitDisabled(ACombatUnit* Unit)
{
	if (!CheckBattleResult())
	{
		if (!GetActiveUnit())
		{
			AdvanceSquadTurn();
		}
		else if (IsPlayerTurn() && !GetSelectedTarget())
		{
			SelectNextTarget();
		}
	}
}

bool ASquadBattle::CheckBattleResult()
{
	if (Result != ESquadBattleResult::InProgress)
	{
		return true;
	}
	const bool bAlliesAlive = Allies.ContainsByPredicate(IsAvailable);
	const bool bEnemiesAlive = Enemies.ContainsByPredicate(IsAvailable);
	if (bAlliesAlive && bEnemiesAlive)
	{
		return false;
	}
	Result = bAlliesAlive ? ESquadBattleResult::AlliesWin : bEnemiesAlive ? ESquadBattleResult::EnemiesWin : ESquadBattleResult::Draw;
	GetWorldTimerManager().ClearTimer(EnemyTimer);
	EndCombat();
	const TCHAR* Outcome = Result == ESquadBattleResult::AlliesWin ? TEXT("Allies win")
		: Result == ESquadBattleResult::EnemiesWin ? TEXT("Enemies win") : TEXT("Draw");
	FString Text(Outcome);
	if (Result == ESquadBattleResult::AlliesWin && IsValid(RewardStation) && !VictoryRewards.IsEmpty())
	{
		UResourceInventoryComponent* Inventory = RewardStation->GetProductionInventory();
		Text += Inventory && Inventory->TryExchange({}, VictoryRewards) ? TEXT("\nRewards delivered") : TEXT("\nReward deposit failed");
	}
	Readout->SetText(FText::FromString(Text));
	return true;
}

void ASquadBattle::UpdateReadout(const TCHAR* Status)
{
	const ACombatUnit* Active = GetActiveUnit();
	if (Active && Result == ESquadBattleResult::InProgress)
	{
		const ACombatUnit* Target = GetSelectedTarget();
		const FString Text = FString::Printf(TEXT("%s | AP %d\n%s\n%s"),
			*Active->GetActorNameOrLabel(), Active->GetActionPoints(),
			IsPlayerTurn() ? TEXT("[T] Ally  [Tab] Target  [1-3] Attack\n[Arrows] Move  [Enter] End") : TEXT("Enemy turn"),
			*FString::Printf(TEXT("%s%s%s"), Target ? *Target->GetActorNameOrLabel() : TEXT(""),
				*Status ? TEXT("  ") : TEXT(""), Status));
		Readout->SetText(FText::FromString(Text));
	}
}

void ASquadBattle::CycleTargetFromInput() { SelectNextTarget(); }
void ASquadBattle::CycleAllyFromInput() { SelectNextAlly(); }
void ASquadBattle::EndTurnFromInput() { TryEndPlayerTurn(); }
void ASquadBattle::AttackLeft() { TryPlayerAttack(APartDamageTarget::LeftMount); }
void ASquadBattle::AttackRight() { TryPlayerAttack(APartDamageTarget::RightMount); }
void ASquadBattle::AttackBody() { TryPlayerAttack(APartDamageTarget::BodyMount); }
void ASquadBattle::MoveFromInput(FVector2D Direction) { TryPlayerMove(Direction); }
