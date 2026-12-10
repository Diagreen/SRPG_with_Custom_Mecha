#include "Combat/CombatSlice.h"

#include "Assembly/WeaponPartDefinition.h"
#include "Combat/M1Ballistics.h"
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
	const FName WeaponMount(TEXT("Weapon"));
	const FName BodyMount(TEXT("Body"));
	const FName SensorMount(TEXT("Head"));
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
			InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ACombatSlice::SelectNextEnemy);
			InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ACombatSlice::FireSelectedAlly);
			for (const FKey& Key : AllyCommandKeys)
			{
				InputComponent->BindKey(Key, IE_Pressed, this, &ACombatSlice::IssueAllyCommand);
			}
		}
	}
}

void ACombatSlice::SelectNextEnemy()
{
	if (Turns.GetPhase() != EFactionTurnPhase::AllyCommand || Enemies.IsEmpty())
	{
		return;
	}
	for (int32 Offset = 1; Offset <= Enemies.Num(); ++Offset)
	{
		const int32 Index = (SelectedEnemyIndex + Offset) % Enemies.Num();
		if (IsValid(Enemies[Index]) && !Enemies[Index]->IsCombatDisabled())
		{
			SelectedEnemyIndex = Index;
			ShowPhase();
			return;
		}
	}
}

void ACombatSlice::FireSelectedAlly()
{
	ACombatUnit* Shooter = SelectedAlly.Get();
	ACombatUnit* Target = Enemies.IsValidIndex(SelectedEnemyIndex) ? Enemies[SelectedEnemyIndex].Get() : nullptr;
	if (Turns.GetPhase() != EFactionTurnPhase::AllyCommand || !Shooter || Shooter->IsCombatDisabled()
		|| !IsValid(Target) || Target->IsCombatDisabled())
	{
		return;
	}
	const UWeaponPartDefinition* Weapon = FindReadyWeapon(*Shooter, *Target);
	if (!Weapon)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice shot rejected: sensor, range, angle, or path"));
		return;
	}
	FM1WeaponMagazine& Magazine = Magazines.FindOrAdd(SelectedAlly, FM1WeaponMagazine(Weapon->M1AmmoCapacity));
	if (!Magazine.TryFire(Turns.GetTurnNumber(), Weapon->M1ShotsPerTurn))
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice shot rejected ammo=%d shotsUsed=%d"),
			Magazine.GetAmmo(), Magazine.GetShotsUsed(Turns.GetTurnNumber()));
		return;
	}
	const int32 Damage = ResolveShotDamage(*Shooter, *Target, *Weapon);
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice shot damage=%d ammo=%d moveCm=%.2f indirect=%d"),
		Damage, Magazine.GetAmmo(), MovementRemainingCm, Weapon->bM1IndirectFire);
	ShowPhase();
}

const UWeaponPartDefinition* ACombatSlice::FindReadyWeapon(const ACombatUnit& Shooter, const ACombatUnit& Target) const
{
	const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Shooter.GetEquippedPart(WeaponMount));
	const UPartDefinition* Sensor = Shooter.GetEquippedPart(SensorMount);
	int32 WeaponHP = 0;
	int32 SensorHP = 0;
	const double SensorRange = Sensor
		? (Shooter.GetPartHealth(SensorMount, SensorHP) && SensorHP > 0 ? Sensor->M1SensorRangeCm : 0.0)
		: FallbackSensorRangeCm;
	const FVector SightOffset(0, 0, 65);
	const FVector Start = Shooter.GetActorLocation() + SightOffset;
	const FVector End = Target.GetActorLocation() + SightOffset;
	const FVector Offset = End - Start;
	if (!Weapon || Shooter.IsCombatDisabled() || Target.IsCombatDisabled()
		|| !Shooter.GetPartHealth(WeaponMount, WeaponHP) || WeaponHP <= 0
		|| !M1Ballistics::IsWithinRange(Offset, SensorRange)
		|| !M1Ballistics::IsWithinRange(Offset, Weapon->AttackStats.Range))
	{
		return nullptr;
	}
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatSliceFire), false, &Shooter);
	if (!Weapon->bM1IndirectFire)
	{
		return M1Ballistics::AllowsDirectElevation(Offset, Weapon->M1MaxElevationDegrees)
			&& !GetWorld()->LineTraceTestByChannel(Start, End, ECC_Visibility, Query) ? Weapon : nullptr;
	}
	constexpr int32 ArcSegments = 16;
	FVector Previous = Start;
	for (int32 Segment = 1; Segment <= ArcSegments; ++Segment)
	{
		const FVector Point = M1Ballistics::SampleArc(Start, End,
			static_cast<double>(Segment) / ArcSegments, Weapon->M1ArcRiseCm);
		if (GetWorld()->LineTraceTestByChannel(Previous, Point, ECC_Visibility, Query))
		{
			return nullptr;
		}
		Previous = Point;
	}
	return Weapon;
}

int32 ACombatSlice::ResolveShotDamage(const ACombatUnit& Shooter, ACombatUnit& Target,
	const UWeaponPartDefinition& Weapon) const
{
	const double Chance = M1Ballistics::HitChance(Weapon.M1BaseHitChance,
		Target.GetActorLocation().Z - Shooter.GetActorLocation().Z, UphillPenaltyPerMeter,
		DownhillBonusPerMeter, Weapon.bM1IndirectFire);
	return FMath::FRand() < Chance ? Target.ApplyPartDamage(BodyMount, Weapon.AttackStats.Damage) : 0;
}

void ACombatSlice::ResolveReactions(ACombatUnit& Mover, const TArray<TObjectPtr<ACombatUnit>>& Opponents)
{
	for (ACombatUnit* Shooter : Opponents)
	{
		if (Mover.IsCombatDisabled() || !IsValid(Shooter))
		{
			continue;
		}
		const TWeakObjectPtr<ACombatUnit> ShooterId(Shooter);
		const UWeaponPartDefinition* Weapon = FindReadyWeapon(*Shooter, Mover);
		if (!Weapon)
		{
			ObservingMovers.Remove(ShooterId);
			continue;
		}
		if (ObservingMovers.Contains(ShooterId))
		{
			continue;
		}
		ObservingMovers.Add(ShooterId);
		int32& Count = MovementReactionCounts.FindOrAdd(ShooterId);
		if (Count >= Weapon->M1ReactionsPerMovement)
		{
			continue;
		}
		FM1WeaponMagazine& Magazine = Magazines.FindOrAdd(ShooterId, FM1WeaponMagazine(Weapon->M1AmmoCapacity));
		if (!Magazine.TryFireReaction())
		{
			continue;
		}
		++Count;
		const int32 Damage = ResolveShotDamage(*Shooter, Mover, *Weapon);
		if (Damage > 0)
		{
			MovementRemainingCm = FMath::Max(0.0, MovementRemainingCm - Weapon->M1SuppressionCm);
		}
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice reaction shooter=%s damage=%d ammo=%d remainingCm=%.2f"),
			*Shooter->GetName(), Damage, Magazine.GetAmmo(), MovementRemainingCm);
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
	if (!IsActorTickEnabled())
	{
		MovementReactionCounts.Reset();
		ObservingMovers.Reset();
	}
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
	ResolveReactions(*Unit, Enemies);
	if (Unit->IsCombatDisabled() || MovementRemainingCm <= UE_KINDA_SMALL_NUMBER
		|| FVector::DistSquared(Next, MoveDestination) <= 1.0)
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
		Description = TEXT("Ally [1-5 command | click move | Tab target | F fire | Enter end]");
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

	FString Text = FString::Printf(TEXT("Turn %d | %s\nCommand points: %.2f | Move: %.2f m"),
		Number, *Description, Turns.GetRemainingCommandPoints(), MovementRemainingCm / 100.0);
	if (const ACombatUnit* Shooter = SelectedAlly.Get())
	{
		if (const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Shooter->GetEquippedPart(WeaponMount)))
		{
			const FM1WeaponMagazine* Magazine = Magazines.Find(SelectedAlly);
			const int32 Ammo = Magazine ? Magazine->GetAmmo() : Weapon->M1AmmoCapacity;
			const int32 Used = Magazine ? Magazine->GetShotsUsed(Number) : 0;
			Text += FString::Printf(TEXT("\nEnemy %d | Ammo: %d | Shots: %d/%d"),
				SelectedEnemyIndex + 1, Ammo, Used, Weapon->M1ShotsPerTurn);
		}
	}
	Readout->SetText(FText::FromString(Text));
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice turn=%d phase=%s commandPoints=%.3f"),
		Number, *Description, Turns.GetRemainingCommandPoints());

	if (Phase == EFactionTurnPhase::AllyAutomatic || Phase == EFactionTurnPhase::EnemyAutomatic)
	{
		FTimerDelegate Timer;
		Timer.BindUObject(this, &ACombatSlice::CompleteAutomaticPhase, Phase, Number);
		GetWorldTimerManager().SetTimer(PhaseTimer, Timer, FMath::Max(0.1f, PreviewPhaseSeconds), false);
	}
}
