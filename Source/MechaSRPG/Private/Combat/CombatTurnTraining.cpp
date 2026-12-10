#include "Combat/CombatTurnTraining.h"
#include "Assembly/AssemblyDefinition.h"
#include "Combat/DestructibleCover.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "Units/PartDamageTarget.h"

ACombatTurnTraining::ACombatTurnTraining()
{
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TurnReadout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18);
}

void ACombatTurnTraining::BeginPlay()
{
	Super::BeginPlay();
	if (IsValid(UnitA))
	{
		UnitA->OnCombatDisabled.AddDynamic(this, &ACombatTurnTraining::HandleTrainingDefeat);
	}
	if (IsValid(UnitB) && UnitB != UnitA)
	{
		UnitB->OnCombatDisabled.AddDynamic(this, &ACombatTurnTraining::HandleTrainingDefeat);
	}
	bSelectingAssembly = !PlayerAssemblies.IsEmpty();
	if (bSelectingAssembly)
	{
		CycleTrainingAssembly(1);
	}
	UpdateReadout();
	ScheduleOpponentAction();

	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->IsLocalController())
	{
		return;
	}

	EnableInput(Player);
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACombatTurnTraining::AttackLeft);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACombatTurnTraining::AttackRight);
		InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ACombatTurnTraining::AttackBody);
		InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ACombatTurnTraining::AttackCover);
		InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACombatTurnTraining::FinishPlayerTurn);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACombatTurnTraining::ReserveReaction);
		const auto BindMove = [this](const FKey& Key, FVector2D Direction)
		{
			FInputKeyBinding Binding(FInputChord(Key), IE_Pressed);
			Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ACombatTurnTraining::MoveByDirection, Direction);
			InputComponent->KeyBindings.Add(MoveTemp(Binding));
		};
		BindMove(EKeys::Up, FVector2D(-1, 0));
		BindMove(EKeys::Down, FVector2D(1, 0));
		BindMove(EKeys::Left, FVector2D(0, 1));
		BindMove(EKeys::Right, FVector2D(0, -1));
	}
}

bool ACombatTurnTraining::ShouldStartCombatOnBeginPlay() const
{
	return PlayerAssemblies.IsEmpty();
}

bool ACombatTurnTraining::TrySelectTrainingAssembly(int32 Index)
{
	if (!bSelectingAssembly || !IsValid(UnitA) || !PlayerAssemblies.IsValidIndex(Index)
		|| !UnitA->TryEquipAssembly(PlayerAssemblies[Index]))
	{
		return false;
	}
	SelectedAssemblyIndex = Index;
	UpdateReadout();
	return true;
}

void ACombatTurnTraining::CycleTrainingAssembly(int32 Direction)
{
	const int32 Count = PlayerAssemblies.Num();
	int32 Index = SelectedAssemblyIndex;
	for (int32 Checked = 0; Checked < Count; ++Checked)
	{
		Index = Index == INDEX_NONE ? (Direction > 0 ? 0 : Count - 1)
			: (Index + Direction + Count) % Count;
		if (TrySelectTrainingAssembly(Index))
		{
			return;
		}
	}
}

bool ACombatTurnTraining::TryBeginTrainingCombat()
{
	if (!bSelectingAssembly || !PlayerAssemblies.IsValidIndex(SelectedAssemblyIndex) || !StartConfiguredCombat())
	{
		return false;
	}
	bSelectingAssembly = false;
	UpdateReadout();
	ScheduleOpponentAction();
	return true;
}

void ACombatTurnTraining::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(OpponentActionTimer);
	Super::EndPlay(EndPlayReason);
}

bool ACombatTurnTraining::IsAutomatedOpponentTurn() const
{
	return bAutomateUnitB && IsValid(UnitB) && GetActiveUnit() == UnitB && !Winner;
}

void ACombatTurnTraining::ScheduleOpponentAction()
{
	if (IsAutomatedOpponentTurn())
	{
		GetWorldTimerManager().SetTimer(OpponentActionTimer, this, &ACombatTurnTraining::ExecuteOpponentAction,
			FMath::Max(0.05f, OpponentActionDelay), false);
	}
}

void ACombatTurnTraining::ExecuteOpponentAction()
{
	if (!IsAutomatedOpponentTurn())
	{
		return;
	}

	if (UnitB->GetActionPoints() > 0 && IsValid(UnitA))
	{
		for (const ETrainingOpponentCommand Command : OpponentCommands)
		{
			bool bPerformed = false;
			switch (Command)
			{
			case ETrainingOpponentCommand::AttackBody:
				bPerformed = TryAttackMount(APartDamageTarget::BodyMount);
				break;
			case ETrainingOpponentCommand::ApproachOpponent:
				bPerformed = TryApproachOpponent();
				break;
			case ETrainingOpponentCommand::ReserveReaction:
				bPerformed = TryReserveTrainingReaction();
				break;
			}
			if (bPerformed)
			{
				ScheduleOpponentAction();
				return;
			}
		}
	}

	FinishTrainingTurn();
}

bool ACombatTurnTraining::TryApproachOpponent()
{
	const FVector Offset = UnitA->GetActorLocation() - UnitB->GetActorLocation();
	const bool bAlongX = FMath::Abs(Offset.X) >= FMath::Abs(Offset.Y);
	const FVector2D Toward = bAlongX ? FVector2D(FMath::Sign(Offset.X), 0) : FVector2D(0, FMath::Sign(Offset.Y));
	if (TryMoveDirection(Toward))
	{
		return true;
	}

	const FVector2D Side = bAlongX ? FVector2D(0, 1) : FVector2D(-1, 0);
	return TryMoveDirection(Side) || TryMoveDirection(-Side);
}

bool ACombatTurnTraining::TryAttackMount(FName Mount)
{
	ACombatUnit* Attacker = GetActiveUnit();
	APartDamageTarget* Defender = GetOpponent(Attacker);
	if (!Defender || AttackCost <= 0)
	{
		return false;
	}

	const EDirectAttackResult Result = TryDirectAttack(Attacker, Defender, Mount, AttackCost, DamagePerHit, AttackRange, BaseHitChance, ElevationHitPenalty);
	return ShowAttackResult(Result);
}

bool ACombatTurnTraining::TryAttackTrainingCover()
{
	if (!IsValid(TrainingCover) || TrainingCover->GetCoverHealth() == 0 || AttackCost <= 0)
	{
		UpdateReadout(TEXT("Cover unavailable"));
		return false;
	}
	const EDirectAttackResult Result = TryDirectAttackCover(GetActiveUnit(), TrainingCover, AttackCost, DamagePerHit,
		AttackRange, BaseHitChance, ElevationHitPenalty);
	return ShowAttackResult(Result, TrainingCover->GetCoverHealth() == 0 ? TEXT("Cover destroyed") : TEXT(""));
}

bool ACombatTurnTraining::ShowAttackResult(EDirectAttackResult Result, const TCHAR* HitFeedback)
{
	switch (Result)
	{
	case EDirectAttackResult::Hit:
		UpdateReadout(HitFeedback);
		return true;
	case EDirectAttackResult::Miss:
		UpdateReadout(TEXT("Attack missed"));
		return true;
	case EDirectAttackResult::InvalidMount:
		UpdateReadout(TEXT("Part unavailable"));
		break;
	case EDirectAttackResult::OutOfRange:
		UpdateReadout(TEXT("Target out of range"));
		break;
	case EDirectAttackResult::Blocked:
		UpdateReadout(TEXT("Line of sight blocked"));
		break;
	case EDirectAttackResult::InsufficientActionPoints:
		UpdateReadout(TEXT("Not enough AP"));
		break;
	default:
		UpdateReadout(TEXT("Cannot attack"));
		break;
	}
	return false;
}

APartDamageTarget* ACombatTurnTraining::GetOpponent(const ACombatUnit* Unit) const
{
	if (!Unit || UnitA == UnitB)
	{
		return nullptr;
	}
	if (Unit == UnitA)
	{
		return UnitB.Get();
	}
	return Unit == UnitB ? UnitA.Get() : nullptr;
}

bool ACombatTurnTraining::TryReserveTrainingReaction()
{
	ACombatUnit* Shooter = GetActiveUnit();
	const bool bReserved = ReserveDirectReaction(Shooter, GetOpponent(Shooter), APartDamageTarget::LeftMount,
		AttackCost, DamagePerHit, AttackRange, BaseHitChance, ElevationHitPenalty);
	UpdateReadout(bReserved ? TEXT("Reaction reserved") : TEXT("Reaction unavailable"));
	return bReserved;
}

void ACombatTurnTraining::OnDirectReactionResolved(ACombatUnit* Shooter, ACombatUnit* Target, EDirectAttackResult Result)
{
	LastReactionResult = Result;
}

bool ACombatTurnTraining::TryMoveDirection(FVector2D Direction)
{
	ACombatUnit* Unit = GetActiveUnit();
	if (!Unit || Direction.ContainsNaN() || Direction.IsNearlyZero() || MoveCost <= 0)
	{
		return false;
	}

	const FVector2D Offset = Direction.GetSafeNormal() * MoveDistance;
	const FVector Destination = Unit->GetActorLocation() + FVector(Offset.X, Offset.Y, 0);
	LastReactionResult = EDirectAttackResult::InvalidAttack;
	switch (TryMoveUnit(Unit, Destination, MoveCost, MoveDistance))
	{
	case ECombatMoveResult::Moved:
		UpdateReadout(LastReactionResult == EDirectAttackResult::Hit ? TEXT("Reaction hit")
			: LastReactionResult == EDirectAttackResult::Miss ? TEXT("Reaction missed") : TEXT(""));
		return true;
	case ECombatMoveResult::Blocked:
		UpdateReadout(TEXT("Movement blocked"));
		break;
	case ECombatMoveResult::Unsupported:
		UpdateReadout(TEXT("No ground at destination"));
		break;
	case ECombatMoveResult::InsufficientActionPoints:
		UpdateReadout(TEXT("Not enough AP"));
		break;
	default:
		UpdateReadout(TEXT("Cannot move"));
		break;
	}
	return false;
}

void ACombatTurnTraining::FinishTrainingTurn()
{
	AdvanceTurn();
	UpdateReadout();
	ScheduleOpponentAction();
}

void ACombatTurnTraining::FinishPlayerTurn()
{
	if (bSelectingAssembly)
	{
		TryBeginTrainingCombat();
	}
	else if (!IsAutomatedOpponentTurn())
	{
		FinishTrainingTurn();
	}
}

void ACombatTurnTraining::AttackLeft()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryAttackMount(APartDamageTarget::LeftMount);
	}
}

void ACombatTurnTraining::AttackRight()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryAttackMount(APartDamageTarget::RightMount);
	}
}

void ACombatTurnTraining::AttackBody()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryAttackMount(APartDamageTarget::BodyMount);
	}
}

void ACombatTurnTraining::AttackCover()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryAttackTrainingCover();
	}
}

void ACombatTurnTraining::HandleTrainingDefeat(ACombatUnit* Unit)
{
	APartDamageTarget* Opponent = GetOpponent(Unit);
	if (Winner || !IsValid(Opponent) || Opponent->IsCombatDisabled())
	{
		return;
	}
	Winner = Opponent;
	GetWorldTimerManager().ClearTimer(OpponentActionTimer);
	EndCombat();
	UpdateReadout();
}

void ACombatTurnTraining::ReserveReaction()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryReserveTrainingReaction();
	}
}

void ACombatTurnTraining::MoveByDirection(FVector2D Direction)
{
	if (bSelectingAssembly)
	{
		if (Direction.Y != 0.0)
		{
			CycleTrainingAssembly(Direction.Y > 0.0 ? -1 : 1);
		}
	}
	else if (!IsAutomatedOpponentTurn())
	{
		TryMoveDirection(Direction);
	}
}

void ACombatTurnTraining::UpdateReadout(const TCHAR* Feedback)
{
	if (bSelectingAssembly)
	{
		const UAssemblyDefinition* Choice = PlayerAssemblies.IsValidIndex(SelectedAssemblyIndex)
			? PlayerAssemblies[SelectedAssemblyIndex].Get() : nullptr;
		const FString Name = Choice
			? (Choice->DisplayName.IsEmpty() ? Choice->GetName() : Choice->DisplayName.ToString())
			: TEXT("No valid loadout");
		Readout->SetText(FText::FromString(FString::Printf(TEXT("Loadout: %s\n[Left/Right] Select  [Enter] Deploy"), *Name)));
		return;
	}
	if (Winner)
	{
		Readout->SetText(FText::FromString(Winner == UnitA ? TEXT("Unit A wins") : TEXT("Unit B wins")));
		return;
	}
	const ACombatUnit* Active = GetActiveUnit();
	const TCHAR* Label = Active == UnitA ? TEXT("A") : TEXT("B");
	const TCHAR* Controls = IsAutomatedOpponentTurn() ? TEXT("Opponent turn")
		: TEXT("[Arrows] Move  [1-3] Attack  [4] Cover  [R] React  [Enter] End");
	FString Status = Feedback;
	if (IsValid(TrainingCover))
	{
		if (!Status.IsEmpty())
		{
			Status += TEXT(" | ");
		}
		Status += FString::Printf(TEXT("Cover HP %d"), TrainingCover->GetCoverHealth());
	}
	if (HasDirectReaction(UnitA))
	{
		Status += Status.IsEmpty() ? TEXT("A ready") : TEXT(" | A ready");
	}
	if (HasDirectReaction(UnitB))
	{
		Status += Status.IsEmpty() ? TEXT("B ready") : TEXT(" | B ready");
	}
	const FText Text = Active
		? FText::FromString(FString::Printf(TEXT("Unit %s  |  AP %d\n%s%s%s"),
			Label, Active->GetActionPoints(), Controls, Status.IsEmpty() ? TEXT("") : TEXT("\n"), *Status))
		: FText::FromString(TEXT("No active unit"));
	Readout->SetText(Text);
}
