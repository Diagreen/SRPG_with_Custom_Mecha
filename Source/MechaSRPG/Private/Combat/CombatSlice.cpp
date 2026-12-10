#include "Combat/CombatSlice.h"

#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MechaSRPG.h"

ACombatSlice::ACombatSlice()
{
	PrimaryActorTick.bCanEverTick = false;
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Readout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24.0f);
}

void ACombatSlice::BeginPlay()
{
	Super::BeginPlay();
	Turns.Start();
	ShowPhase();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACombatSlice::EndAllyCommand);
		}
	}
}

void ACombatSlice::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PhaseTimer);
	Turns.Stop();
	Super::EndPlay(EndPlayReason);
}

void ACombatSlice::EndAllyCommand()
{
	if (Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, Turns.GetTurnNumber()))
	{
		ShowPhase();
	}
}

void ACombatSlice::CompleteAutomaticPhase(EFactionTurnPhase ExpectedPhase, int32 ExpectedTurn)
{
	if (Turns.TryCompletePhase(ExpectedPhase, ExpectedTurn))
	{
		ShowPhase();
	}
}

void ACombatSlice::ShowPhase()
{
	const EFactionTurnPhase Phase = Turns.GetPhase();
	const int32 Number = Turns.GetTurnNumber();
	FString Description;
	switch (Phase)
	{
	case EFactionTurnPhase::AllyCommand:
		Description = TEXT("Ally command [Enter to end]");
		break;
	case EFactionTurnPhase::AllyAutomatic:
		Description = TEXT("Ally automatic");
		break;
	case EFactionTurnPhase::EnemyAutomatic:
		Description = TEXT("Enemy automatic");
		break;
	default:
		return;
	}

	Readout->SetText(FText::FromString(FString::Printf(TEXT("Turn %d | %s"), Number, *Description)));
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice turn=%d phase=%s"), Number, *Description);

	if (Phase == EFactionTurnPhase::AllyAutomatic || Phase == EFactionTurnPhase::EnemyAutomatic)
	{
		FTimerDelegate Timer;
		Timer.BindUObject(this, &ACombatSlice::CompleteAutomaticPhase, Phase, Number);
		GetWorldTimerManager().SetTimer(PhaseTimer, Timer, FMath::Max(0.1f, PreviewPhaseSeconds), false);
	}
}
