#include "Combat/CombatSlice.h"

#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/HangarSortie.h"
#include "Assembly/WeaponPartDefinition.h"
#include "Combat/M1Ballistics.h"
#include "Combat/M1EncounterRules.h"
#include "Combat/Chunks/M1CommandSet.h"
#include "Components/InputComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Outpost/RunCheckpointSave.h"
#include "Outpost/RunSessionSave.h"
#include "Production/ConveyorCheckpoint.h"
#include "Production/ConveyorCheckpointSave.h"
#include "Units/CombatUnit.h"
#include "Units/PilotDefinition.h"

namespace
{
	const TArray<FKey> AllyCommandKeys = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
	constexpr int32 ExpeditionEncounterUnitLimit = 30;
	constexpr double ExpeditionCarrierMovementScale = 0.35;
	const FName CombatSliceWeaponMount(TEXT("Weapon"));
	const FName BodyMount(TEXT("Body"));
	const FName SensorMount(TEXT("Head"));
	const FName ExpeditionTestReturnMap(TEXT("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild"));

	bool IntersectsCarrier(const FBox& Hull, const FVector& Start, const FVector& End)
	{
		const FBox Clearance = Hull.ExpandBy(FVector(24.0, 24.0, 0.0));
		const FVector UnitCenter(0.0, 0.0, 52.0);
		return FMath::LineBoxIntersection(Clearance, Start + UnitCenter, End + UnitCenter, End - Start);
	}

	FBox GetAttachedHullBounds(const ACombatUnit& Carrier)
	{
		FBox Bounds(ForceInit);
		TArray<AActor*> Attached;
		Carrier.GetAttachedActors(Attached);
		for (const AActor* Actor : Attached)
		{
			if (IsValid(Actor))
			{
				Bounds += Actor->GetComponentsBoundingBox(true);
			}
		}
		return Bounds;
	}


	bool RestoreExpeditionRoster(AActor& Owner, const TArray<TObjectPtr<ACombatUnit>>& Allies, const FString& SettlementSite)
	{
		FGuid RunId;
		const FString Slot = URunSessionSave::ResolveSlot(TEXT("BaseBuildLogistics"), TEXT("BaseBuildRunResult"), RunId);
		const UConveyorCheckpointSave* Checkpoint = Cast<UConveyorCheckpointSave>(URunCheckpointSave::LoadSection(Slot, RunId));
		if (!SettlementSite.IsEmpty())
		{
			const FExpeditionSettlement* Settlement = Checkpoint
				? Checkpoint->ExpeditionSettlements.Find(FName(*SettlementSite)) : nullptr;
			return Settlement && UHangarSortie::ApplySavedRoster(Owner, Settlement->Garrison, Allies);
		}
		if (!Checkpoint || !Checkpoint->bExpeditionDeparted)
		{
			return true;
		}

		return UHangarSortie::ApplySavedRoster(Owner, Checkpoint->ExpeditionRoster, Allies);
	}
}

ACombatSlice::ACombatSlice()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Readout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24.0f);
	ReactionPreview = CreateDefaultSubobject<ULineBatchComponent>(TEXT("ReactionPreview"));
	ReactionPreview->SetupAttachment(Readout);
}

void ACombatSlice::BeginPlay()
{
	Super::BeginPlay();
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (UHangarSortie* Sortie = Instance->GetSubsystem<UHangarSortie>())
		{
			const TArray<FHangarMember> Members = Sortie->Consume(*GetWorld(), HangarReturnMap);
			if (!Members.IsEmpty())
			{
				bHangarResultReady = Members.Num() != Allies.Num();
				for (int32 Index = 0; Index < Members.Num() && !bHangarResultReady; ++Index)
				{
					ACombatUnit* Unit = Allies[Index].Get();
					const FHangarMember& Member = Members[Index];
					bHangarResultReady = !IsValid(Unit) || !Unit->TryEquipAssembly(Member.Assembly)
						|| !Unit->TryAssignPilot(Member.Pilot);
					if (!bHangarResultReady)
					{
						UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice roster unit=%d frame=%s pilot=%s"),
							Index + 1, *Member.Assembly->DisplayName.ToString(), *Member.Pilot->DisplayName.ToString());
					}
				}
			}
		}
	}
	const bool bDefense = DefenseTargetTurns > 0;
	const FString SettlementSite = bDefense ? GetWorld()->URL.GetOption(TEXT("SettlementSite="), TEXT("")) : TEXT("");
	const bool bEmbarkedRosterReady = bDefense
		? (!SettlementSite.IsEmpty() && RestoreExpeditionRoster(*this, Allies, SettlementSite))
		: (!IsValid(ExpeditionCarrier) || RestoreExpeditionRoster(*this, Allies, FString()));
	if (bDefense)
	{
		HangarReturnMap = ExpeditionTestReturnMap;
	}
	if (bEmbarkedRosterReady && IsValid(ExpeditionCarrier) && GetWorld()->URL.HasOption(TEXT("ExpeditionTestReturn")))
	{
		HangarReturnMap = ExpeditionTestReturnMap;
	}
	if (IsValid(ExpeditionCarrier) && !Allies.Contains(ExpeditionCarrier) && !Enemies.Contains(ExpeditionCarrier)
		&& Allies.Num() + Enemies.Num() < ExpeditionEncounterUnitLimit)
	{
		Allies.Add(ExpeditionCarrier);
	}
	EncounterTurnLimit = bDefense ? DefenseTargetTurns : M1EncounterRules::TurnLimit(Enemies.FilterByPredicate([](const ACombatUnit* Unit)
	{
		return IsValid(Unit) && !Unit->IsCombatDisabled();
	}).Num());
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		CreateCombatHud();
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
			InputComponent->BindKey(EKeys::G, IE_Pressed, this, &ACombatSlice::CycleTargetMount);
			InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ACombatSlice::FireSelectedAlly);
			if (IsValid(ExpeditionCarrier) && Allies.Contains(ExpeditionCarrier))
			{
				InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ACombatSlice::IssueAllyCommand);
			}
			for (const FKey& Key : AllyCommandKeys)
			{
				InputComponent->BindKey(Key, IE_Pressed, this, &ACombatSlice::IssueAllyCommand);
			}
		}
	}
	if (!bEmbarkedRosterReady)
	{
		DisableInput(GetWorld()->GetFirstPlayerController());
		if (bDefense)
		{
			bHangarResultReady = true;
			EnableInput(GetWorld()->GetFirstPlayerController());
		}
		SetCombatHudText(FText::FromString(bDefense
			? TEXT("Settlement roster unavailable | Enter: Return to base") : TEXT("Embarked expedition roster unavailable")));
		return;
	}
	if (bHangarResultReady)
	{
		SetCombatHudText(FText::FromString(TEXT("Loadout unavailable | Enter: Return to hangar")));
		return;
	}
	Turns.Start(false, CommandPointsPerTurn);
	if (!UpdateEncounterResult())
	{
		ShowPhase();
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
			SelectedTargetMount = BodyMount;
			ShowPhase();
			return;
		}
	}
}

void ACombatSlice::CycleTargetMount()
{
	const ACombatUnit* Target = Enemies.IsValidIndex(SelectedEnemyIndex) ? Enemies[SelectedEnemyIndex].Get() : nullptr;
	if (Turns.GetPhase() != EFactionTurnPhase::AllyCommand || !IsValid(Target) || Target->IsCombatDisabled())
	{
		return;
	}
	const TArray<FName> Mounts = Target->GetLiveMountIds();
	if (!Mounts.IsEmpty())
	{
		const int32 Index = Mounts.IndexOfByKey(SelectedTargetMount);
		SelectedTargetMount = Mounts[(Index + 1) % Mounts.Num()];
		ShowPhase();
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
	int32 PartHealth = 0;
	if (!Target->GetPartHealth(SelectedTargetMount, PartHealth) || PartHealth <= 0)
	{
		SelectedTargetMount = BodyMount;
		if (!Target->GetPartHealth(SelectedTargetMount, PartHealth) || PartHealth <= 0)
		{
			return;
		}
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
	const FName HitMount = SelectedTargetMount;
	const int32 Damage = ResolveShotDamage(*Shooter, *Target, *Weapon, HitMount);
	if (Damage >= PartHealth)
	{
		SelectedTargetMount = BodyMount;
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice shot damage=%d ammo=%d moveCm=%.2f indirect=%d mount=%s"),
		Damage, Magazine.GetAmmo(), MovementRemainingCm, Weapon->bM1IndirectFire, *HitMount.ToString());
	if (!UpdateEncounterResult())
	{
		ShowPhase();
	}
}

double ACombatSlice::GetLiveSensorRange(const ACombatUnit& Shooter) const
{
	const UPartDefinition* Sensor = Shooter.GetEquippedPart(SensorMount);
	int32 SensorHP = 0;
	return Sensor ? (Shooter.GetPartHealth(SensorMount, SensorHP) && SensorHP > 0 ? Sensor->M1SensorRangeCm : 0.0)
		: FallbackSensorRangeCm;
}

const UWeaponPartDefinition* ACombatSlice::FindReadyWeapon(const ACombatUnit& Shooter, const ACombatUnit& Target) const
{
	const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Shooter.GetEquippedPart(CombatSliceWeaponMount));
	int32 WeaponHP = 0;
	const double SensorRange = GetLiveSensorRange(Shooter);
	const FVector SightOffset(0, 0, 65);
	const FVector Start = Shooter.GetActorLocation() + SightOffset;
	const FVector End = Target.GetActorLocation() + SightOffset;
	const FVector Offset = End - Start;
	if (!Weapon || Shooter.IsCombatDisabled() || Target.IsCombatDisabled()
		|| !Shooter.GetPartHealth(CombatSliceWeaponMount, WeaponHP) || WeaponHP <= 0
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
	const UWeaponPartDefinition& Weapon, FName TargetMount) const
{
	const double Chance = M1Ballistics::HitChance(Weapon.M1BaseHitChance,
		Target.GetActorLocation().Z - Shooter.GetActorLocation().Z, UphillPenaltyPerMeter,
		DownhillBonusPerMeter, Weapon.bM1IndirectFire);
	const bool bAutomaticShooter = Allies.Contains(&Shooter) && !Turns.HasIssuedCommand(Shooter.GetFName());
	const bool bAutomaticTarget = Allies.Contains(&Target) && !Turns.HasIssuedCommand(Target.GetFName());
	const double Effectiveness = FMath::Clamp<double>(AutomaticAllyEffectiveness, 0.01, 1.0);
	const double Damage = Weapon.AttackStats.Damage * (bAutomaticShooter ? Effectiveness : 1.0)
		/ (bAutomaticTarget ? Effectiveness : 1.0);
	return FMath::FRand() < Chance ? Target.ApplyPartDamage(TargetMount, FMath::RoundToInt(Damage)) : 0;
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
		if (Count >= Weapon->M1ReactionsPerMovement + (HoldingUnits.Contains(ShooterId) ? 1 : 0))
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
	if (Key == EKeys::Six && IsValid(ExpeditionCarrier) && Allies.Contains(ExpeditionCarrier))
	{
		Unit = ExpeditionCarrier.Get();
	}
	if (!IsValid(Unit) || Unit->IsCombatDisabled())
	{
		return;
	}
	const FName UnitId = Unit->GetFName();
	if (Turns.TryIssueAllyCommand(UnitId))
	{
		StopMovement();
		SelectedAlly = Unit;
		const double MovementScale = Unit == ExpeditionCarrier ? ExpeditionCarrierMovementScale : 1.0;
		MovementRemainingCm = BaseMovementCm * MovementScale * Turns.GetCommandedMovementMultiplier(UnitId);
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
	ACombatUnit* Unit = AutomaticUnit.IsValid() ? AutomaticUnit.Get() : SelectedAlly.Get();
	if (!Unit || Unit->IsCombatDisabled())
	{
		StopMovement();
		if (Turns.GetPhase() != EFactionTurnPhase::AllyCommand)
		{
			FinishAutomaticUnit();
		}
		return;
	}

	const FVector Start = Unit->GetActorLocation();
	const FVector Delta = MoveDestination - Start;
	const double MovementScale = Unit == ExpeditionCarrier ? ExpeditionCarrierMovementScale : 1.0;
	const double Speed = MovementSpeedCmPerSecond * MovementScale;
	const double Distance = FMath::Min3(Delta.Size(), MovementRemainingCm, Speed * static_cast<double>(DeltaSeconds));
	const FVector Next = Start + Delta.GetSafeNormal() * Distance;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatSliceMove), false, Unit);
	const FVector ProbeHeight(0, 0, 52);
	const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, Start + ProbeHeight, Next + ProbeHeight,
		FQuat::Identity, ECC_Visibility, FCollisionShape::MakeCapsule(24, 51), Query);
	bool bCarrierObstructed = false;
	if (IsValid(ExpeditionCarrier) && !ExpeditionCarrier->IsCombatDisabled())
	{
		const FBox Hull = GetAttachedHullBounds(*ExpeditionCarrier);
		if (Hull.IsValid && Unit == ExpeditionCarrier)
		{
			const FVector Travel = Next - Start;
			const auto BlocksHull = [&Hull, &Travel, Unit](const ACombatUnit* Other)
			{
				if (!IsValid(Other) || Other == Unit || Other->IsCombatDisabled())
				{
					return false;
				}
				const FVector Position = Other->GetActorLocation();
				return IntersectsCarrier(Hull, Position, Position - Travel);
			};
			bCarrierObstructed = Allies.ContainsByPredicate(BlocksHull) || Enemies.ContainsByPredicate(BlocksHull);
			FCollisionQueryParams TerrainQuery = Query;
			TArray<AActor*> AttachedHull;
			ExpeditionCarrier->GetAttachedActors(AttachedHull);
			TerrainQuery.AddIgnoredActors(AttachedHull);
			const FVector BottomClearance(0.0, 0.0, FMath::Max(0.0, Start.Z + 5.0 - Hull.Min.Z));
			const FVector HullCenter = Hull.GetCenter() + BottomClearance;
			bCarrierObstructed = bCarrierObstructed
				|| GetWorld()->SweepTestByChannel(HullCenter, HullCenter + Travel, FQuat::Identity,
					ECC_Visibility, FCollisionShape::MakeBox(Hull.GetExtent()), TerrainQuery);
		}
		else if (Hull.IsValid)
		{
			bCarrierObstructed = IntersectsCarrier(Hull, Start, Next);
		}
	}
	FHitResult Ground;
	const bool bHasGround = GetWorld()->LineTraceSingleByChannel(Ground, Next + ProbeHeight,
		Next - ProbeHeight, ECC_Visibility, Query) && Ground.ImpactNormal.Z >= 0.7;
	if (Distance <= UE_KINDA_SMALL_NUMBER || bBlocked || bCarrierObstructed || !bHasGround || !Unit->SetActorLocation(Next))
	{
		StopMovement();
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice movement stopped distance=%.2f blocked=%d ground=%d carrier=%d"),
			Distance, bBlocked, bHasGround, bCarrierObstructed);
		if (AutomaticUnit.IsValid())
		{
			FinishAutomaticUnit();
		}
		return;
	}
	MovementRemainingCm = FMath::Max(0.0, MovementRemainingCm - Distance);
	ResolveReactions(*Unit, GetAutomaticOpponents());
	if (UpdateEncounterResult())
	{
		return;
	}
	if (Unit->IsCombatDisabled() || MovementRemainingCm <= UE_KINDA_SMALL_NUMBER
		|| FVector::DistSquared(Next, MoveDestination) <= 1.0
		|| (bApproachingForShot && FindAutomaticTarget(*Unit, true)))
	{
		StopMovement();
		ShowPhase();
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice movementFinished remainingCm=%.2f location=%s"),
			MovementRemainingCm, *Next.ToCompactString());
		if (AutomaticUnit.IsValid())
		{
			FinishAutomaticUnit();
		}
	}
}

void ACombatSlice::StopMovement()
{
	bApproachingForShot = false;
	SetActorTickEnabled(false);
}

void ACombatSlice::CreateCombatHud()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport)
	{
		return;
	}

	CombatHud = SNew(SVerticalBox)
		.Visibility(EVisibility::HitTestInvisible)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(20.0f)
		[
			SNew(SBorder)
			.Padding(FMargin(16.0f, 10.0f))
			.BorderBackgroundColor(FLinearColor(0.045f, 0.055f, 0.07f, 0.94f))
			[
				SAssignNew(CombatHudText, STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
				.ColorAndOpacity(FLinearColor::White)
				.WrapTextAt(440.0f)
			]
		];
	Viewport->AddViewportWidgetContent(CombatHud.ToSharedRef(), 10);
	Readout->SetVisibility(false);
}

void ACombatSlice::SetCombatHudText(const FText& Text)
{
	if (CombatHudText.IsValid())
	{
		CombatHudText->SetText(Text);
	}
	else
	{
		Readout->SetText(Text);
	}
}

void ACombatSlice::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (CombatHud.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(CombatHud.ToSharedRef());
		}
		CombatHud.Reset();
		CombatHudText.Reset();
	}
	GetWorldTimerManager().ClearTimer(PhaseTimer);
	StopMovement();
	Turns.Stop();
	Super::EndPlay(EndPlayReason);
}

void ACombatSlice::EndAllyCommand()
{
	if (bHangarResultReady)
	{
		if (!TrySaveExpeditionResult())
		{
			SetCombatHudText(FText::FromString(TEXT("Could not save expedition result | Enter: Retry")));
			return;
		}
		bHangarResultReady = false;
		UGameplayStatics::OpenLevel(this, HangarReturnMap);
		return;
	}
	if (Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, Turns.GetTurnNumber()))
	{
		StopMovement();
		SelectedAlly.Reset();
		MovementRemainingCm = 0.0;
		ShowPhase();
		BeginAutomaticPhase();
	}
}

const TArray<TObjectPtr<ACombatUnit>>& ACombatSlice::GetAutomaticOpponents() const
{
	return Turns.GetPhase() == EFactionTurnPhase::EnemyAutomatic ? Allies : Enemies;
}

ACombatUnit* ACombatSlice::FindAutomaticTarget(const ACombatUnit& Unit, bool bRequireShot) const
{
	ACombatUnit* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (ACombatUnit* Candidate : GetAutomaticOpponents())
	{
		if (!IsValid(Candidate) || Candidate->IsCombatDisabled() || (bRequireShot && !FindReadyWeapon(Unit, *Candidate)))
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Unit.GetActorLocation(), Candidate->GetActorLocation());
		if (Distance < BestDistance)
		{
			Best = Candidate;
			BestDistance = Distance;
		}
	}
	return Best;
}

void ACombatSlice::BeginAutomaticPhase()
{
	AutomaticQueue.Reset();
	AutomaticIndex = 0;
	const bool bEnemyPhase = Turns.GetPhase() == EFactionTurnPhase::EnemyAutomatic;
	for (ACombatUnit* Unit : bEnemyPhase ? Enemies : Allies)
	{
		if (IsValid(Unit) && !Unit->IsCombatDisabled() && (bEnemyPhase || !Turns.HasIssuedCommand(Unit->GetFName())))
		{
			AutomaticQueue.Add(Unit);
		}
	}
	ScheduleAutomaticUnit();
}

void ACombatSlice::ScheduleAutomaticUnit()
{
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ACombatSlice::RunNextAutomaticUnit,
		FMath::Max(0.1f, PreviewPhaseSeconds), false);
}

void ACombatSlice::RunNextAutomaticUnit()
{
	const EFactionTurnPhase Phase = Turns.GetPhase();
	if (Phase != EFactionTurnPhase::AllyAutomatic && Phase != EFactionTurnPhase::EnemyAutomatic)
	{
		return;
	}
	if (!AutomaticQueue.IsValidIndex(AutomaticIndex))
	{
		if (UpdateEncounterResult(Phase == EFactionTurnPhase::EnemyAutomatic))
		{
			return;
		}
		Turns.TryCompletePhase(Phase, Turns.GetTurnNumber());
		if (Turns.GetPhase() == EFactionTurnPhase::AllyCommand)
		{
			HoldingUnits.Reset();
		}
		ShowPhase();
		if (Turns.GetPhase() == EFactionTurnPhase::EnemyAutomatic)
		{
			BeginAutomaticPhase();
		}
		return;
	}

	AutomaticUnit = AutomaticQueue[AutomaticIndex++];
	ACombatUnit* Unit = AutomaticUnit.Get();
	if (!Unit || Unit->IsCombatDisabled())
	{
		FinishAutomaticUnit();
		return;
	}
	const UM1CommandSet* Commands = Phase == EFactionTurnPhase::EnemyAutomatic ? EnemyCommands.Get() : AllyCommands.Get();
	const ACombatUnit* Target = FindAutomaticTarget(*Unit, false);
	const bool bCanFire = FindAutomaticTarget(*Unit, true) != nullptr;
	const FVector Start = Unit->GetActorLocation();
	const FVector ToTarget = Target ? Target->GetActorLocation() - Start : FVector::ZeroVector;
	const double MoveBudget = BaseMovementCm * (Unit == ExpeditionCarrier ? ExpeditionCarrierMovementScale : 1.0);
	const FM1CommandContext Context{Target != nullptr, bCanFire, Target && ToTarget.Size2D() < MoveBudget * 0.33,
		Commands && Commands->bHasDestination};
	const EM1CommandAction Action = Commands ? Commands->Choose(Context) : EM1CommandAction::Wait;
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice automatic unit=%s chunk=%d"), *Unit->GetName(), static_cast<int32>(Action));
	switch (Action)
	{
	case EM1CommandAction::HoldAndFire:
		HoldingUnits.Add(AutomaticUnit);
		FinishAutomaticUnit();
		return;
	case EM1CommandAction::Wait:
		HoldingUnits.Add(AutomaticUnit);
		AutomaticUnit.Reset();
		ScheduleAutomaticUnit();
		return;
	case EM1CommandAction::ApproachAndFire:
		if (!Target || bCanFire)
		{
			FinishAutomaticUnit();
			return;
		}
		MoveDestination = Start + FVector(ToTarget.X, ToTarget.Y, 0.0);
		bApproachingForShot = true;
		break;
	case EM1CommandAction::WithdrawAndFire:
		MoveDestination = Start - ToTarget.GetSafeNormal2D() * (MoveBudget * 0.5);
		break;
	case EM1CommandAction::MoveToPointAndFire:
		MoveDestination = Commands->Destination;
		MoveDestination.Z = Start.Z;
		break;
	}
	MovementRemainingCm = MoveBudget;
	MovementReactionCounts.Reset();
	ObservingMovers.Reset();
	SetActorTickEnabled(true);
}

void ACombatSlice::FinishAutomaticUnit()
{
	ACombatUnit* Unit = AutomaticUnit.Get();
	const UWeaponPartDefinition* Weapon = Unit ? Cast<UWeaponPartDefinition>(Unit->GetEquippedPart(CombatSliceWeaponMount)) : nullptr;
	while (Weapon && IsValid(Unit) && !Unit->IsCombatDisabled())
	{
		ACombatUnit* Target = FindAutomaticTarget(*Unit, true);
		if (!Target)
		{
			break;
		}
		FM1WeaponMagazine& Magazine = Magazines.FindOrAdd(Unit, FM1WeaponMagazine(Weapon->M1AmmoCapacity));
		if (!Magazine.TryFire(Turns.GetTurnNumber(), Weapon->M1ShotsPerTurn))
		{
			break;
		}
		const int32 AmmoAfterShot = Magazine.GetAmmo();
		const int32 Damage = ResolveShotDamage(*Unit, *Target, *Weapon);
		UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice automatic shot damage=%d ammo=%d"), Damage, AmmoAfterShot);
	}
	AutomaticUnit.Reset();
	MovementRemainingCm = 0.0;
	if (!UpdateEncounterResult())
	{
		ScheduleAutomaticUnit();
	}
}

bool ACombatSlice::TrySaveExpeditionResult()
{
	if (PendingExpeditionVictory.IsNone() && !bPendingExpeditionRetreat)
	{
		return true;
	}
	FGuid RunId;
	const FString Slot = URunSessionSave::ResolveSlot(TEXT("BaseBuildLogistics"), TEXT("BaseBuildRunResult"), RunId);
	if (bPendingExpeditionRetreat)
	{
		if (!AConveyorCheckpoint::RecordExpeditionRetreat(Slot, RunId))
		{
			return false;
		}
		bPendingExpeditionRetreat = false;
		UE_LOG(LogMechaSRPG, Display, TEXT("Expedition retreat cargo loss saved"));
		return true;
	}
	if (!AConveyorCheckpoint::RecordExpeditionVictory(Slot, RunId, PendingExpeditionVictory))
	{
		return false;
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition encounter cleared site=%s"), *PendingExpeditionVictory.ToString());
	PendingExpeditionVictory = NAME_None;
	return true;
}

bool ACombatSlice::UpdateEncounterResult(bool bTurnEnded)
{
	if (Turns.GetPhase() == EFactionTurnPhase::Inactive)
	{
		return true;
	}

	const auto IsCombatReady = [](const ACombatUnit* Unit) { return IsValid(Unit) && !Unit->IsCombatDisabled(); };
	const int32 Turn = Turns.GetTurnNumber();
	const EM1EncounterResult Result = M1EncounterRules::Evaluate(
		Allies.ContainsByPredicate(IsCombatReady), Enemies.ContainsByPredicate(IsCombatReady),
		bTurnEnded && Turn >= EncounterTurnLimit, DefenseTargetTurns > 0);
	const TCHAR* Label;
	switch (Result)
	{
	case EM1EncounterResult::Victory: Label = TEXT("Victory"); break;
	case EM1EncounterResult::Defeat: Label = TEXT("Defeat"); break;
	case EM1EncounterResult::Retreat: Label = TEXT("Retreat"); break;
	default: return false;
	}

	GetWorldTimerManager().ClearTimer(PhaseTimer);
	StopMovement();
	Turns.Stop();
	AutomaticQueue.Reset();
	AutomaticUnit.Reset();
	SelectedAlly.Reset();
	ReactionPreview->Flush();
	MovementRemainingCm = 0.0;
	bHangarResultReady = !HangarReturnMap.IsNone();
	if (!bHangarResultReady)
	{
		DisableInput(GetWorld()->GetFirstPlayerController());
	}
	if (bHangarResultReady && IsValid(ExpeditionCarrier) && GetWorld()->URL.HasOption(TEXT("ExpeditionTestReturn")))
	{
		if (Result == EM1EncounterResult::Victory)
		{
			PendingExpeditionVictory = FName(GetWorld()->URL.GetOption(TEXT("ExpeditionSite="), TEXT("")));
		}
		bPendingExpeditionRetreat = Result == EM1EncounterResult::Retreat;
		if (!TrySaveExpeditionResult())
		{
			SetCombatHudText(FText::FromString(TEXT("Could not save expedition result | Enter: Retry")));
			return true;
		}
	}
	const TCHAR* ReturnPrompt = HangarReturnMap == ExpeditionTestReturnMap
		? TEXT(" | Enter: Return to base") : TEXT(" | Enter: Return to hangar");
	SetCombatHudText(FText::FromString(FString::Printf(TEXT("%s | Turn %d/%d%s"), Label, Turn, EncounterTurnLimit,
		bHangarResultReady ? ReturnPrompt : TEXT(""))));
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice result=%s turn=%d limit=%d"), Label, Turn, EncounterTurnLimit);
	return true;
}

int32 ACombatSlice::RefreshReactionPreview()
{
	ReactionPreview->Flush();
	const ACombatUnit* Mover = SelectedAlly.Get();
	if (Turns.GetPhase() != EFactionTurnPhase::AllyCommand || !IsValid(Mover) || Mover->IsCombatDisabled())
	{
		return 0;
	}

	const double Elevation = Mover->GetActorLocation().Z;
	int32 ThreatsHere = 0;
	constexpr int32 Segments = 40;
	TArray<FBatchedLine> Lines;
	Lines.Reserve(Enemies.Num() * Segments);
	for (ACombatUnit* Enemy : Enemies)
	{
		if (!IsValid(Enemy) || Enemy->IsCombatDisabled())
		{
			continue;
		}
		const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Enemy->GetEquippedPart(CombatSliceWeaponMount));
		const FM1WeaponMagazine* Magazine = Magazines.Find(Enemy);
		int32 WeaponHealth = 0;
		if (!Weapon || !Enemy->GetPartHealth(CombatSliceWeaponMount, WeaponHealth) || WeaponHealth <= 0
			|| Weapon->M1ReactionsPerMovement + (HoldingUnits.Contains(Enemy) ? 1 : 0) <= 0
			|| (Magazine ? Magazine->GetAmmo() : Weapon->M1AmmoCapacity) <= 0)
		{
			continue;
		}

		const double Reach = FMath::Min<double>(Weapon->AttackStats.Range, GetLiveSensorRange(*Enemy));
		const FVector Origin = Enemy->GetActorLocation();
		const double HeightDifference = Origin.Z - Elevation;
		if (Reach <= FMath::Abs(HeightDifference))
		{
			continue;
		}
		const double Radius = FMath::Sqrt(FMath::Square(Reach) - FMath::Square(HeightDifference));
		const FVector Center(Origin.X, Origin.Y, Elevation + 10.0);
		const bool bCanReactHere = FindReadyWeapon(*Enemy, *Mover) != nullptr;
		ThreatsHere += bCanReactHere ? 1 : 0;
		const FLinearColor Color = bCanReactHere ? FLinearColor(1.0f, 0.12f, 0.08f) : FLinearColor(1.0f, 0.56f, 0.12f);
		for (int32 Index = 0; Index < Segments; ++Index)
		{
			const double Angle = 2.0 * UE_DOUBLE_PI * Index / Segments;
			const double NextAngle = 2.0 * UE_DOUBLE_PI * (Index + 1) / Segments;
			const FVector Start = Center + Radius * FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			const FVector End = Center + Radius * FVector(FMath::Cos(NextAngle), FMath::Sin(NextAngle), 0.0);
			Lines.Emplace(Start, End, Color, -1.0f, 2.0f, SDPG_World);
		}
	}
	ReactionPreview->DrawLines(Lines);
	return ThreatsHere;
}

void ACombatSlice::ShowPhase()
{
	const EFactionTurnPhase Phase = Turns.GetPhase();
	const int32 Number = Turns.GetTurnNumber();
	const int32 ThreatsHere = RefreshReactionPreview();
	FString Description;
	switch (Phase)
	{
	case EFactionTurnPhase::AllyCommand:
		Description = IsValid(ExpeditionCarrier) && Allies.Contains(ExpeditionCarrier)
			? TEXT("Ally [1-5 command | 6 carrier | click move | Tab target | G part | F fire | Enter end]")
			: TEXT("Ally [1-5 command | click move | Tab target | G part | F fire | Enter end]");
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

	FString Text = FString::Printf(TEXT("Turn %d/%d | %s\nCommand points: %.2f | Move: %.2f m"),
		Number, EncounterTurnLimit, *Description, Turns.GetRemainingCommandPoints(), MovementRemainingCm / 100.0);
	if (const ACombatUnit* Target = Enemies.IsValidIndex(SelectedEnemyIndex) ? Enemies[SelectedEnemyIndex].Get() : nullptr;
		Turns.GetPhase() == EFactionTurnPhase::AllyCommand && IsValid(Target) && !Target->IsCombatDisabled())
	{
		int32 HP = 0;
		if (Target->GetPartHealth(SelectedTargetMount, HP))
		{
			Text += FString::Printf(TEXT("\nTarget %d | %s: %d HP"), SelectedEnemyIndex + 1, *SelectedTargetMount.ToString(), HP);
			const FBox Bounds = Target->GetLiveMountVisualBounds(SelectedTargetMount);
			if (Bounds.IsValid)
			{
				constexpr float PaddingCm = 3.0f;
				ReactionPreview->DrawBox(Bounds.GetCenter(), Bounds.GetExtent() + FVector(PaddingCm),
					FLinearColor(0.05f, 0.9f, 1.0f), -1.0f, SDPG_Foreground, 2.0f);
			}
		}
	}
	if (const ACombatUnit* Shooter = SelectedAlly.Get())
	{
		Text += FString::Printf(TEXT("\nReaction range outline | Enemies able to react here: %d"), ThreatsHere);
		Text += FString::Printf(TEXT("\nUnit %d"), Allies.IndexOfByKey(Shooter) + 1);
		int32 SensorHP = 0;
		if (Shooter->GetEquippedPart(SensorMount)
			&& (!Shooter->GetPartHealth(SensorMount, SensorHP) || SensorHP <= 0))
		{
			Text += TEXT(" | Sensor destroyed");
		}
		else
		{
			Text += FString::Printf(TEXT(" | Sensor %.1f m"), GetLiveSensorRange(*Shooter) / 100.0);
		}

		int32 WeaponHP = 0;
		const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Shooter->GetEquippedPart(CombatSliceWeaponMount));
		if (!Weapon)
		{
			Text += TEXT("\nNo weapon equipped");
		}
		else if (!Shooter->GetPartHealth(CombatSliceWeaponMount, WeaponHP) || WeaponHP <= 0)
		{
			Text += TEXT("\nWeapon destroyed");
		}
		else
		{
			const FM1WeaponMagazine* Magazine = Magazines.Find(SelectedAlly);
			const int32 Ammo = Magazine ? Magazine->GetAmmo() : Weapon->M1AmmoCapacity;
			const int32 Used = Magazine ? Magazine->GetShotsUsed(Number) : 0;
			const int32 ShotsLeft = FMath::Min(Ammo, FMath::Max(0, Weapon->M1ShotsPerTurn - Used));
			Text += FString::Printf(TEXT("\n%s %.1f m | Ammo %d | Shots left %d"),
				Weapon->bM1IndirectFire ? TEXT("Indirect") : TEXT("Direct"), Weapon->AttackStats.Range / 100.0f, Ammo, ShotsLeft);
		}
	}
	SetCombatHudText(FText::FromString(Text));
	UE_LOG(LogMechaSRPG, Display, TEXT("CombatSlice turn=%d phase=%s commandPoints=%.3f"),
		Number, *Description, Turns.GetRemainingCommandPoints());

}
