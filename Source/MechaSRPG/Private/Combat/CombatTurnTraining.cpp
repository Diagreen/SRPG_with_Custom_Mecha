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
	int32 Health = 0;
	if (!IsValid(Defender) || Defender->GetWorld() != GetWorld() || Defender->IsActorBeingDestroyed()
		|| DamagePerHit <= 0 || AttackCost <= 0 || !Defender->GetPartHealth(Mount, Health) || Health <= 0
		|| !TrySpendActiveUnitActionPoints(Attacker, AttackCost))
	{
		return false;
	}

	Defender->ApplyPartDamage(Mount, DamagePerHit);
	UpdateReadout();
	return true;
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

void ACombatTurnTraining::UpdateReadout()
{
	const ACombatUnit* Active = GetActiveUnit();
	const TCHAR* Label = Active == UnitA ? TEXT("A") : TEXT("B");
	const FText Text = Active
		? FText::FromString(FString::Printf(TEXT("Unit %s  |  AP %d\n[1] Left  [2] Right  [Enter] End Turn"), Label, Active->GetActionPoints()))
		: FText::FromString(TEXT("No active unit"));
	Readout->SetText(Text);
}
