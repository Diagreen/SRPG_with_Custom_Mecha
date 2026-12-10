#include "Combat/SquadBattle.h"
#include "Combat/DestructibleCover.h"
#include "Combat/Chunks/CombatCommandSet.h"
#include "Assembly/WeaponPartDefinition.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Outpost/OutpostSortie.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"
#include "Units/PartDamageTarget.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float MoveDistance = 150.0f;
	const FName WeaponMount(TEXT("Weapon"));

	bool IsAvailable(const FCombatTurnEntry& Entry)
	{
		return IsValid(Entry.Unit) && !Entry.Unit->IsActorBeingDestroyed() && !Entry.Unit->IsCombatDisabled();
	}

	FWeaponAttackStats GetAttackStats(const ACombatUnit& Shooter)
	{
		const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Shooter.GetEquippedPart(WeaponMount));
		if (!Weapon)
		{
			return {};
		}
		int32 Health = 0;
		return Shooter.GetPartHealth(WeaponMount, Health) && Health > 0 ? Weapon->AttackStats : FWeaponAttackStats{0, 0, 0.0f};
	}
}

ASquadBattle::ASquadBattle()
{
	MissionTitle = NSLOCTEXT("SquadBattle", "DefaultMissionTitle", "Standard squad battle");
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SquadReadout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18.0f);
}

void ASquadBattle::BeginPlay()
{
	Super::BeginPlay();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		AttachReadout(Player->GetLocalPlayer());
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASquadBattle::CycleTargetFromInput);
			InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ASquadBattle::CycleAllyFromInput);
			InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASquadBattle::EndTurnFromInput);
			InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ASquadBattle::AttackLeft);
			InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ASquadBattle::AttackRight);
			InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASquadBattle::AttackBody);
			InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ASquadBattle::AttackCover);
			InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ASquadBattle::AttackWeapon);
			InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ASquadBattle::ReserveReactionFromInput);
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
	if (!Allies.ContainsByPredicate(IsAvailable) || !Enemies.ContainsByPredicate(IsAvailable)
		|| Allies.ContainsByPredicate([this](const FCombatTurnEntry& Ally)
		{
			return Ally.Unit && Enemies.ContainsByPredicate([&Ally](const FCombatTurnEntry& Enemy) { return Enemy.Unit == Ally.Unit; });
		}))
	{
		Result = ESquadBattleResult::Draw;
		Readout->SetText(FText::FromString(GetOutpostSortie()
			? TEXT("Squad roster unavailable. [Enter] Return to outpost") : TEXT("Squad roster unavailable")));
		return;
	}
	TArray<FCombatTurnEntry> Roster = Allies;
	Roster.Append(Enemies);
	if (UOutpostSortie* Sortie = GetOutpostSortie())
	{
		ACombatUnit* Leader = Allies[0].Unit.Get();
		if (!IsValid(Leader) || !Leader->TryEquipAssembly(Sortie->GetAssembly())
			|| (Sortie->GetPilot() && !Leader->TryAssignPilot(Sortie->GetPilot())))
		{
			Result = ESquadBattleResult::Draw;
			Readout->SetText(FText::FromString(TEXT("Loadout unavailable. [Enter] Return to outpost")));
		}
	}
	for (const FCombatTurnEntry& Entry : Roster)
	{
		if (IsAvailable(Entry))
		{
			Entry.Unit->OnCombatDisabled.AddUniqueDynamic(this, &ASquadBattle::HandleUnitDisabled);
		}
	}
	if (Result == ESquadBattleResult::InProgress && StartCombat(Roster))
	{
		EnterActiveTurn();
	}
}

UOutpostSortie* ASquadBattle::GetOutpostSortie() const
{
	UGameInstance* Instance = GetGameInstance();
	UOutpostSortie* Sortie = Instance ? Instance->GetSubsystem<UOutpostSortie>() : nullptr;
	return Sortie && Sortie->IsActive() ? Sortie : nullptr;
}

void ASquadBattle::AttachReadout(ULocalPlayer* LocalPlayer)
{
	UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient : nullptr;
	if (!Viewport)
	{
		return;
	}
	ReadoutPlayer = LocalPlayer;
	ViewportReadout = SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(18.0f, 26.0f))
		.Visibility(EVisibility::HitTestInvisible)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.86f))
			.Padding(FMargin(24.0f, 16.0f))
			[
				SNew(STextBlock)
				.Text_Lambda([WeakReadout = TWeakObjectPtr<UTextRenderComponent>(Readout)]
				{
					const UTextRenderComponent* Text = WeakReadout.Get();
					return Text ? Text->Text : FText::GetEmpty();
				})
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 24))
				.ColorAndOpacity(FLinearColor(0.93f, 0.96f, 1.0f))
				.Justification(ETextJustify::Center)
				.AutoWrapText(true)
			]
		];
	Viewport->AddViewportWidgetForPlayer(LocalPlayer, ViewportReadout.ToSharedRef(), 10);
	Readout->SetHiddenInGame(true);
}

void ASquadBattle::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(EnemyTimer);
	ULocalPlayer* LocalPlayer = ReadoutPlayer.Get();
	if (LocalPlayer && LocalPlayer->ViewportClient && ViewportReadout)
	{
		LocalPlayer->ViewportClient->RemoveViewportWidgetForPlayer(LocalPlayer, ViewportReadout.ToSharedRef());
	}
	ViewportReadout.Reset();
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
	ACombatUnit* Active = GetActiveUnit();
	const FWeaponAttackStats Stats = GetAttackStats(*Active);
	const EDirectAttackResult Attack = TryDirectAttack(Active, GetSelectedTarget(), Mount, Stats.ActionPointCost, Stats.Damage, Stats.Range);
	if (Result == ESquadBattleResult::InProgress)
	{
		UpdateReadout(DescribeAttackResult(Attack, TEXT("Hit")));
	}
	return Attack == EDirectAttackResult::Hit || Attack == EDirectAttackResult::Miss;
}

bool ASquadBattle::TryPlayerAttackCover()
{
	if (!IsPlayerTurn() || !IsValid(BattlefieldCover) || BattlefieldCover->GetCoverHealth() <= 0)
	{
		return false;
	}
	ACombatUnit* Active = GetActiveUnit();
	const FWeaponAttackStats Stats = GetAttackStats(*Active);
	const EDirectAttackResult Attack = TryDirectAttackCover(Active, BattlefieldCover, Stats.ActionPointCost, Stats.Damage, Stats.Range);
	const TCHAR* HitFeedback = BattlefieldCover->GetCoverHealth() == 0 ? TEXT("Cover destroyed") : TEXT("Cover hit");
	UpdateReadout(DescribeAttackResult(Attack, HitFeedback));
	return Attack == EDirectAttackResult::Hit || Attack == EDirectAttackResult::Miss;
}

bool ASquadBattle::TryPlayerReserveReaction()
{
	if (!IsPlayerTurn())
	{
		return false;
	}
	ACombatUnit* Active = GetActiveUnit();
	const FWeaponAttackStats Stats = GetAttackStats(*Active);
	const FName RequiredMount = Active->GetEquippedPart(WeaponMount) ? WeaponMount : NAME_None;
	const bool bReserved = ReserveDirectReaction(Active, GetSelectedTarget(), APartDamageTarget::LeftMount,
		Stats.ActionPointCost, Stats.Damage, Stats.Range, 1.0f, nullptr, RequiredMount);
	UpdateReadout(bReserved ? TEXT("Reaction reserved") : TEXT("Reaction unavailable"));
	return bReserved;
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

bool ASquadBattle::TryReturnToOutpost()
{
	UOutpostSortie* Sortie = GetOutpostSortie();
	if (!Sortie || Result == ESquadBattleResult::InProgress)
	{
		return false;
	}
	if (Sortie->TryReturn(*GetWorld(), Result == ESquadBattleResult::AlliesWin, VictoryRewards))
	{
		return true;
	}
	ShowBattleResult(TEXT("Could not save outpost rewards. [Enter] Retry return"));
	return false;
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
		const FWeaponAttackStats Stats = GetAttackStats(*Active);
		const UOutpostSortie* Sortie = GetOutpostSortie();
		const UCombatCommandSet* Commands = Sortie ? Sortie->GetOpponentCommands() : nullptr;
		const auto TryCommand = [this, Active, &Stats](const FCombatCommandRule& Rule)
		{
			if (Rule.Action == ETrainingOpponentCommand::ApproachOpponent && Rule.Condition == ECombatCommandCondition::Always)
			{
				return TryEnemyApproach(*Active);
			}

			for (const FCombatTurnEntry& Ally : Allies)
			{
				if (!IsAvailable(Ally))
				{
					continue;
				}
				int32 Health = 0;
				if (Rule.Condition != ECombatCommandCondition::Always
					&& !(Rule.Condition == ECombatCommandCondition::TargetMountHealthAtMost
						&& Ally.Unit->GetPartHealth(Rule.TargetMount, Health) && Health > 0 && Health <= Rule.HealthThreshold))
				{
					continue;
				}
				switch (Rule.Action)
				{
				case ETrainingOpponentCommand::AttackBody:
				case ETrainingOpponentCommand::AttackLeftArm:
				{
					const FName Mount = Rule.Action == ETrainingOpponentCommand::AttackBody
						? APartDamageTarget::BodyMount : APartDamageTarget::LeftMount;
					const EDirectAttackResult Attack = TryDirectAttack(Active, Ally.Unit, Mount, Stats.ActionPointCost, Stats.Damage, Stats.Range);
					if (Attack == EDirectAttackResult::Hit || Attack == EDirectAttackResult::Miss)
					{
						return true;
					}
					break;
				}
				case ETrainingOpponentCommand::ReserveReaction:
				{
					const FName RequiredMount = Active->GetEquippedPart(WeaponMount) ? WeaponMount : NAME_None;
					if (Stats.Damage > 0 && ReserveDirectReaction(Active, Ally.Unit, APartDamageTarget::LeftMount,
						Stats.ActionPointCost, Stats.Damage, Stats.Range, 1.0f, nullptr, RequiredMount))
					{
						return true;
					}
					break;
				}
				case ETrainingOpponentCommand::ApproachOpponent:
					return TryEnemyApproach(*Active, Ally.Unit);
				}
			}
			return false;
		};

		const bool bActed = Commands
			? Commands->Rules.ContainsByPredicate(TryCommand)
			: TryCommand(FCombatCommandRule()) || TryEnemyApproach(*Active);
		if (bActed)
		{
			if (Result == ESquadBattleResult::InProgress && GetActiveUnit() == Active)
			{
				EnterActiveTurn();
			}
			return;
		}
	}
	AdvanceSquadTurn();
}

bool ASquadBattle::TryEnemyApproach(ACombatUnit& Active, const ACombatUnit* Target)
{
	const FVector Start = Active.GetActorLocation();
	FVector Approach = FVector::ZeroVector;
	if (Target)
	{
		Approach = Target->GetActorLocation() - Start;
		Approach.Z = 0.0;
	}
	else
	{
		double NearestDistanceSquared = TNumericLimits<double>::Max();
		for (const FCombatTurnEntry& Ally : Allies)
		{
			if (IsAvailable(Ally))
			{
				FVector Offset = Ally.Unit->GetActorLocation() - Start;
				Offset.Z = 0.0;
				if (Offset.SizeSquared() < NearestDistanceSquared)
				{
					NearestDistanceSquared = Offset.SizeSquared();
					Approach = Offset;
				}
			}
		}
	}

	Approach = Approach.GetClampedToMaxSize(MoveDistance);
	constexpr float ApproachAngles[] = {0.0f, 45.0f, -45.0f, 75.0f, -75.0f};
	for (const float Angle : ApproachAngles)
	{
		const FVector Destination = Start + Approach.RotateAngleAxis(Angle, FVector::UpVector);
		if (TryMoveUnit(&Active, Destination, 1, MoveDistance) == ECombatMoveResult::Moved)
		{
			return true;
		}
	}
	return false;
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
	if (GetOutpostSortie())
	{
		ShowBattleResult(TEXT("[Enter] Return to outpost"));
	}
	else if (Result == ESquadBattleResult::AlliesWin && IsValid(RewardStation) && !VictoryRewards.IsEmpty())
	{
		UResourceInventoryComponent* Inventory = RewardStation->GetProductionInventory();
		const bool bDelivered = Inventory && Inventory->TryExchange({}, VictoryRewards);
		ShowBattleResult(bDelivered ? TEXT("Rewards delivered") : TEXT("Reward deposit failed"), bDelivered);
	}
	else
	{
		ShowBattleResult(TEXT(""));
	}
	return true;
}

void ASquadBattle::ShowBattleResult(const TCHAR* ReturnInstruction, bool bRewardsDelivered)
{
	const TCHAR* Outcome = Result == ESquadBattleResult::AlliesWin ? TEXT("Allies win")
		: Result == ESquadBattleResult::EnemiesWin ? TEXT("Enemies win") : TEXT("Draw");
	FString Text = FString::Printf(TEXT("%s\n%s"), *MissionTitle.ToString(), Outcome);
	if (Result == ESquadBattleResult::AlliesWin && (GetOutpostSortie() || bRewardsDelivered) && !VictoryRewards.IsEmpty())
	{
		TArray<FName> Resources;
		VictoryRewards.GetKeys(Resources);
		Resources.Sort(FNameLexicalLess());
		TArray<FString> Amounts;
		for (const FName Resource : Resources)
		{
			Amounts.Add(FString::Printf(TEXT("%d %s"), VictoryRewards.FindRef(Resource), *Resource.ToString()));
		}
		Text += FString::Printf(TEXT("\n%s: %s"), bRewardsDelivered ? TEXT("Deposited") : TEXT("Victory rewards"),
			*FString::Join(Amounts, TEXT(", ")));
	}
	if (*ReturnInstruction)
	{
		Text += TEXT("\n");
		Text += ReturnInstruction;
	}
	Readout->SetText(FText::FromString(Text));
}

void ASquadBattle::UpdateReadout(const TCHAR* Status)
{
	const ACombatUnit* Active = GetActiveUnit();
	if (Active && Result == ESquadBattleResult::InProgress)
	{
		const bool bPlayerTurn = IsPlayerTurn();
		const ACombatUnit* Target = bPlayerTurn ? GetSelectedTarget() : nullptr;
		const auto FormatUnitName = [this](const ACombatUnit* Unit)
		{
			const auto IsUnit = [Unit](const FCombatTurnEntry& Entry) { return Entry.Unit == Unit; };
			const int32 AllyIndex = Allies.IndexOfByPredicate(IsUnit);
			if (AllyIndex != INDEX_NONE)
			{
				return FString::Printf(TEXT("Ally %d"), AllyIndex + 1);
			}
			const int32 EnemyIndex = Enemies.IndexOfByPredicate(IsUnit);
			return EnemyIndex != INDEX_NONE ? FString::Printf(TEXT("Enemy %d"), EnemyIndex + 1) : FString();
		};
		const auto FormatParts = [](const ACombatUnit& Unit)
		{
			const auto Health = [&Unit](FName Mount)
			{
				int32 HP = 0;
				return Unit.GetPartHealth(Mount, HP) ? FString::FromInt(HP) : FString(TEXT("-"));
			};
			return FString::Printf(TEXT("L %s  R %s  Body %s"),
				*Health(APartDamageTarget::LeftMount), *Health(APartDamageTarget::RightMount), *Health(APartDamageTarget::BodyMount));
		};
		FString TargetName = Target ? FormatUnitName(Target) : FString();
		if (Target)
		{
			TargetName += TEXT(" | ") + FormatParts(*Target);
		}
		int32 WeaponHealth = 0;
		if (Target && Target->GetPartHealth(WeaponMount, WeaponHealth))
		{
			TargetName += WeaponHealth > 0 ? FString::Printf(TEXT("  Weapon: %d HP"), WeaponHealth) : TEXT("  Weapon disabled");
		}
		FString RangeLine;
		if (Target)
		{
			const FWeaponAttackStats Stats = GetAttackStats(*Active);
			RangeLine = Stats.Damage > 0
				? FString::Printf(TEXT("\nDistance %.1f m  |  Range %.1f m"),
					FVector::Distance(Active->GetActorLocation(), Target->GetActorLocation()) / 100.0, Stats.Range / 100.0)
				: TEXT("\nYour weapon is disabled");
		}
		const FString Text = FString::Printf(TEXT("%s\n%s | AP %d | %s\n%s\n%s%s"),
			*MissionTitle.ToString(), *FormatUnitName(Active), Active->GetActionPoints(), *FormatParts(*Active),
			bPlayerTurn ? TEXT("[T] Ally  [Tab] Target  [1-3] Attack  [4] Cover\n[5] Weapon  [R] Reaction  [Arrows] Move  [Enter] End") : TEXT("Enemy turn"),
			*FString::Printf(TEXT("%s%s%s"), *TargetName,
				*Status ? TEXT("  ") : TEXT(""), Status), *RangeLine);
		Readout->SetText(FText::FromString(Text));
	}
}

void ASquadBattle::CycleTargetFromInput() { SelectNextTarget(); }
void ASquadBattle::CycleAllyFromInput() { SelectNextAlly(); }
void ASquadBattle::EndTurnFromInput()
{
	if (Result == ESquadBattleResult::InProgress)
	{
		TryEndPlayerTurn();
	}
	else
	{
		TryReturnToOutpost();
	}
}
void ASquadBattle::AttackLeft() { TryPlayerAttack(APartDamageTarget::LeftMount); }
void ASquadBattle::AttackRight() { TryPlayerAttack(APartDamageTarget::RightMount); }
void ASquadBattle::AttackBody() { TryPlayerAttack(APartDamageTarget::BodyMount); }
void ASquadBattle::AttackCover() { TryPlayerAttackCover(); }
void ASquadBattle::AttackWeapon() { TryPlayerAttack(WeaponMount); }
void ASquadBattle::ReserveReactionFromInput() { TryPlayerReserveReaction(); }
void ASquadBattle::MoveFromInput(FVector2D Direction) { TryPlayerMove(Direction); }
