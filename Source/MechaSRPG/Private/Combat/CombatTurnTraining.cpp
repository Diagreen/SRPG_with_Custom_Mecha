#include "Combat/CombatTurnTraining.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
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
	UpdateReadout();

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
		InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACombatTurnTraining::FinishTrainingTurn);
	}
}

bool ACombatTurnTraining::TryAttackMount(FName Mount)
{
	ACombatUnit* Attacker = GetActiveUnit();
	if (!Attacker || (Attacker != UnitA && Attacker != UnitB) || UnitA == UnitB)
	{
		return false;
	}

	APartDamageTarget* Defender = Attacker == UnitA ? UnitB.Get() : UnitA.Get();
	const EDirectAttackResult Result = TryDirectAttack(Attacker, Defender, Mount, AttackCost, DamagePerHit, AttackRange);
	switch (Result)
	{
	case EDirectAttackResult::Hit:
		UpdateReadout();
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

void ACombatTurnTraining::FinishTrainingTurn()
{
	AdvanceTurn();
	UpdateReadout();
}

void ACombatTurnTraining::AttackLeft()
{
	TryAttackMount(APartDamageTarget::LeftMount);
}

void ACombatTurnTraining::AttackRight()
{
	TryAttackMount(APartDamageTarget::RightMount);
}

void ACombatTurnTraining::UpdateReadout(const TCHAR* Feedback)
{
	const ACombatUnit* Active = GetActiveUnit();
	const TCHAR* Label = Active == UnitA ? TEXT("A") : TEXT("B");
	const FText Text = Active
		? FText::FromString(FString::Printf(TEXT("Unit %s  |  AP %d\n[1] Left  [2] Right  [Enter] End Turn%s%s"),
			Label, Active->GetActionPoints(), *Feedback ? TEXT("\n") : TEXT(""), Feedback))
		: FText::FromString(TEXT("No active unit"));
	Readout->SetText(Text);
}
