#include "Combat/CombatSlice.h"

#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MechaSRPG.h"
#include "Units/CombatUnit.h"

namespace
{
	const TArray<FKey> AllyCommandKeys = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
}

ACombatSlice::ACombatSlice()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Readout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24.0f);
}

void ACombatSlice::BeginPlay()
{
	Super::BeginPlay();
	Turns.Start(false, CommandPointsPerTurn);
	ShowPhase();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		Player->SetShowMouseCursor(true);
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Player->SetInputMode(InputMode);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACombatSlice::EndAllyCommand);
			InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ACombatSlice::MoveSelectedAlly);
			for (const FKey& Key : AllyCommandKeys)
			{
				InputComponent->BindKey(Key, IE_Pressed, this, &ACombatSlice::IssueAllyCommand);
			}
		}
	}
}

void ACombatSlice::IssueAllyCommand(FKey Key)
{
	const int32 Index = AllyCommandKeys.IndexOfByKey(Key);
	ACombatUnit* Unit = Allies.IsValidIndex(Index) ? Allies[Index].Get() : nullptr;
	if (!IsValid(Unit) || Unit->IsCombatDisabled())
	{
		return;
	}
	const FName UnitId(*FString::Printf(TEXT("Ally%d"), Index + 1));
	if (Turns.TryIssueAllyCommand(UnitId))
	{
		StopMovement();
		SelectedAlly = Unit;
		MovementRemainingCm = BaseMovementCm * Turns.GetCommandedMovementMultiplier(UnitId);
		ShowPhase();
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice command=%s movementMultiplier=%.2f"),
			*UnitId.ToString(), Turns.GetCommandedMovementMultiplier(UnitId));
	}
}

void ACombatSlice::MoveSelectedAlly()
{
	ACombatUnit* Unit = SelectedAlly.Get();
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	FHitResult Hit;
	if (Turns.GetPhase() != EFactionTurnPhase::AllyCommand || !Unit || Unit->IsCombatDisabled()
		|| MovementRemainingCm <= UE_KINDA_SMALL_NUMBER || !Player)
	{
		return;
	}
	if (!Player->GetHitResultUnderCursor(ECC_Visibility, false, Hit) || Hit.ImpactNormal.Z < 0.7)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice movement rejected: no ground under cursor"));
		return;
	}
	MoveDestination = Hit.ImpactPoint;
	MoveDestination.Z = Unit->GetActorLocation().Z;
	SetActorTickEnabled(true);
}

void ACombatSlice::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACombatUnit* Unit = SelectedAlly.Get();
	if (!Unit || Unit->IsCombatDisabled())
	{
		StopMovement();
		return;
	}

	const FVector Start = Unit->GetActorLocation();
	const FVector Delta = MoveDestination - Start;
	const double Distance = FMath::Min3(Delta.Size(), MovementRemainingCm, MovementSpeedCmPerSecond * static_cast<double>(DeltaSeconds));
	const FVector Next = Start + Delta.GetSafeNormal() * Distance;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatSliceMove), false, Unit);
	const FVector ProbeHeight(0, 0, 52);
	const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, Start + ProbeHeight, Next + ProbeHeight,
		FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(24), Query);
	FHitResult Ground;
	const bool bHasGround = GetWorld()->LineTraceSingleByChannel(Ground, Next + ProbeHeight,
		Next - ProbeHeight, ECC_Visibility, Query) && Ground.ImpactNormal.Z >= 0.7;
	if (Distance <= UE_KINDA_SMALL_NUMBER || bBlocked || !bHasGround || !Unit->SetActorLocation(Next))
	{
		StopMovement();
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice movement stopped distance=%.2f blocked=%d ground=%d"),
			Distance, bBlocked, bHasGround);
		return;
	}
	MovementRemainingCm = FMath::Max(0.0, MovementRemainingCm - Distance);
	if (MovementRemainingCm <= UE_KINDA_SMALL_NUMBER || FVector::DistSquared(Next, MoveDestination) <= 1.0)
	{
		StopMovement();
		ShowPhase();
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice movementFinished remainingCm=%.2f location=%s"),
			MovementRemainingCm, *Next.ToCompactString());
	}
}

void ACombatSlice::StopMovement()
{
	SetActorTickEnabled(false);
}

void ACombatSlice::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PhaseTimer);
	StopMovement();
	Turns.Stop();
	Super::EndPlay(EndPlayReason);
}

void ACombatSlice::EndAllyCommand()
{
	if (Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, Turns.GetTurnNumber()))
	{
		StopMovement();
		SelectedAlly.Reset();
		MovementRemainingCm = 0.0;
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
		Description = TEXT("Ally command [1-5 issue, click to move, Enter to end]");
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

	Readout->SetText(FText::FromString(FString::Printf(TEXT("Turn %d | %s\nCommand points: %.2f | Move: %.2f m"),
		Number, *Description, Turns.GetRemainingCommandPoints(), MovementRemainingCm / 100.0)));
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice turn=%d phase=%s commandPoints=%.3f"),
		Number, *Description, Turns.GetRemainingCommandPoints());

	if (Phase == EFactionTurnPhase::AllyAutomatic || Phase == EFactionTurnPhase::EnemyAutomatic)
	{
		FTimerDelegate Timer;
		Timer.BindUObject(this, &ACombatSlice::CompleteAutomaticPhase, Phase, Number);
		GetWorldTimerManager().SetTimer(PhaseTimer, Timer, FMath::Max(0.1f, PreviewPhaseSeconds), false);
	}
}
