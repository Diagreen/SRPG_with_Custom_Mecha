#include "Combat/CombatTurnTraining.h"
#include "Outpost/RunCheckpointSave.h"
#include "Production/ConveyorCheckpointSave.h"
#include "Outpost/RunSessionSave.h"
#include "Algo/AnyOf.h"
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/HangarSortie.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Assembly/WeaponPartDefinition.h"
#include "AssetRegistry/AssetData.h"
#include "Combat/DestructibleCover.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Outpost/OutpostSurveyDock.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"
#include "Units/PartDamageTarget.h"
#include "Units/PilotDefinition.h"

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
	LoadoutSaveSlot = URunSessionSave::ResolveSlot(LoadoutSaveSlot, RunSessionProfile, ActiveRunId);
	FGuid ExpeditionRunId;
	const FString ExpeditionSlot = URunSessionSave::ResolveSlot(ExpeditionCheckpointSlot, RunSessionProfile, ExpeditionRunId);
	if (const UConveyorCheckpointSave* Saved = Cast<UConveyorCheckpointSave>(
		URunCheckpointSave::LoadSection(ExpeditionSlot, ExpeditionRunId)); Saved
		&& (Saved->bExpeditionDeparted || !Saved->ExpeditionSettlements.IsEmpty()))
	{
		if (IsValid(UnitA))
		{
			UnitA->SetActorHiddenInGame(true);
			UnitA->SetActorEnableCollision(false);
		}
		const TCHAR* Status = Saved->bExpeditionDeparted
			? TEXT("Hangar roster away on expedition")
			: TEXT("Hangar roster assigned to settlement defense");
		Readout->SetText(FText::FromString(Status));
		UE_LOG(LogMechaSRPG, Display, TEXT("%s"), Status);
		return;
	}
	if (IsValid(UnitA))
	{
		UnitAStart = UnitA->GetActorTransform();
		UnitA->OnCombatDisabled.AddDynamic(this, &ACombatTurnTraining::HandleTrainingDefeat);
	}
	if (IsValid(UnitB) && UnitB != UnitA)
	{
		UnitBStart = UnitB->GetActorTransform();
		UnitB->OnCombatDisabled.AddDynamic(this, &ACombatTurnTraining::HandleTrainingDefeat);
	}
	bSelectingAssembly = !PlayerAssemblies.IsEmpty();
	if (bSelectingAssembly)
	{
		if (IsValid(FabricatedPartStock))
		{
			ObservedPartsStock = FabricatedPartStock->GetProductionInventory();
			if (UResourceInventoryComponent* Inventory = ObservedPartsStock.Get())
			{
				Inventory->OnStockChanged.AddUObject(this, &ACombatTurnTraining::RefreshFabricatedPartReadout);
			}
		}
		DiscoverTrainingParts(PlayerAssemblies, AvailableTrainingParts, false);
		DiscoverTrainingParts(OpponentFrames, OpponentParts, true);
		CycleTrainingAssembly(1);
		if (HangarCombatLevel.IsNull())
		{
			RestoreTrainingAssembly();
		}
		else
		{
			InitializeHangarRoster();
		}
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
		if (!TrainingWeaponMount.IsNone())
		{
			InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ACombatTurnTraining::AttackWeapon);
		}
		InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACombatTurnTraining::FinishPlayerTurn);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACombatTurnTraining::ReserveReaction);
		if (!HangarCombatLevel.IsNull())
		{
			InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ACombatTurnTraining::CycleHangarMember);
			InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ACombatTurnTraining::CycleHangarPilot);
		}
		if (!OpponentFrames.IsEmpty())
		{
			InputComponent->BindKey(EKeys::O, IE_Pressed, this, &ACombatTurnTraining::ToggleOpponentLoadout);
		}
		if (bAllowOpponentTacticsSelection)
		{
			InputComponent->BindKey(EKeys::L, IE_Pressed, this, &ACombatTurnTraining::ToggleOpponentTacticsFromInput);
		}
		const auto BindPart = [this](const FKey& Key, int32 Direction)
		{
			FInputKeyBinding Binding(FInputChord(Key), IE_Pressed);
			Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ACombatTurnTraining::CycleTrainingPart, Direction);
			InputComponent->KeyBindings.Add(MoveTemp(Binding));
		};
		BindPart(EKeys::Comma, -1);
		BindPart(EKeys::Period, 1);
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

void ACombatTurnTraining::DiscoverTrainingParts(const TArray<TObjectPtr<UAssemblyDefinition>>& Presets,
	TArray<TObjectPtr<UPartDefinition>>& Parts, bool bNativeCatalog)
{
	TArray<const UUnitFrameDefinition*> Frames;
	for (const UAssemblyDefinition* Preset : Presets)
	{
		if (IsValid(Preset) && IsValid(Preset->Frame))
		{
			Frames.AddUnique(Preset->Frame);
		}
	}
	if (Frames.IsEmpty())
	{
		return;
	}

	TSet<FName> KnownPartIds;
	for (const UPartDefinition* Part : Parts)
	{
		if (IsValid(Part))
		{
			KnownPartIds.Add(Part->PartId);
		}
	}
	TArray<FAssetData> Assets;
	UAssetManager::Get().GetPrimaryAssetDataList(FPrimaryAssetType(TEXT("Part")), Assets);
	Assets.Sort([](const FAssetData& Left, const FAssetData& Right)
	{
		return Left.PackageName.LexicalLess(Right.PackageName);
	});
	for (const FAssetData& Asset : Assets)
	{
		const bool bNativePart = Asset.PackageName.ToString().StartsWith(TEXT("/Game/MechaSRPG/Mecha/Modular/Native/Parts/"));
		const FName PartId = Asset.GetPrimaryAssetId().PrimaryAssetName;
		if (bNativePart != bNativeCatalog || PartId.IsNone() || KnownPartIds.Contains(PartId))
		{
			continue;
		}
		UPartDefinition* Part = Cast<UPartDefinition>(Asset.GetAsset());
		if (IsValid(Part) && Part->MaxHealth > 0 && Algo::AnyOf(Frames, [Part](const UUnitFrameDefinition* Frame)
		{
			return Frame->Mounts.ContainsByPredicate([Part](const FUnitFrameMount& Mount)
			{
				return Part->Slot == Mount.Slot && Part->CompatibleInterfaces.Contains(Mount.InterfaceId);
			});
		}))
		{
			Parts.Add(Part);
			KnownPartIds.Add(PartId);
		}
	}
}

bool ACombatTurnTraining::TrySelectTrainingAssembly(int32 Index)
{
	if (!bSelectingAssembly || !IsValid(UnitA) || !PlayerAssemblies.IsValidIndex(Index))
	{
		return false;
	}
	const FIntPoint Key(SelectedHangarMember, Index);
	UAssemblyDefinition* Assembly = AlliedDraftsByMemberAndPreset.FindRef(Key).Get();
	const bool bDraftUnavailable = Assembly && (!HasFabricatedParts(*Assembly) || !GetHangarStockIssue(Assembly).IsEmpty());
	if (!Assembly || bDraftUnavailable)
	{
		Assembly = PlayerAssemblies[Index].Get();
	}
	if (!IsValid(Assembly) || !HasFabricatedParts(*Assembly))
	{
		UpdateReadout(TEXT("Required parts unavailable"));
		return false;
	}
	if (const FString Issue = GetHangarStockIssue(Assembly); !Issue.IsEmpty())
	{
		UpdateReadout(*Issue);
		return false;
	}
	if (!UnitA->TryEquipAssembly(Assembly))
	{
		const FString Issue = Assembly->DescribeMountIssue();
		UpdateReadout(Issue.IsEmpty() ? TEXT("Loadout cannot be equipped") : *Issue);
		return false;
	}
	if (PlayerAssemblies.IsValidIndex(SelectedAssemblyIndex) && IsValid(SelectedAssembly)
		&& SelectedAssembly != PlayerAssemblies[SelectedAssemblyIndex])
	{
		AlliedDraftsByMemberAndPreset.Add(FIntPoint(SelectedHangarMember, SelectedAssemblyIndex), SelectedAssembly);
	}
	SelectedAssemblyIndex = Index;
	SelectedAssembly = Assembly;
	SelectedMountIndex = 0;
	UpdateReadout(bDraftUnavailable ? TEXT("Saved edit needs unavailable parts. Showing the preset.") : TEXT(""));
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

bool ACombatTurnTraining::TrySelectTrainingPart(FName MountId, UPartDefinition* Part)
{
	if (!bSelectingAssembly || !IsValid(UnitA) || !SelectedAssembly || !IsValid(Part) || !AvailableTrainingParts.Contains(Part))
	{
		return false;
	}

	const int32 MountIndex = SelectedAssembly->Mounts.IndexOfByPredicate([MountId](const FAssemblyMount& Mount)
	{
		return Mount.MountId == MountId;
	});
	if (MountIndex == INDEX_NONE)
	{
		UpdateReadout(*FString::Printf(TEXT("Unknown mount: %s"), *MountId.ToString()));
		return false;
	}
	if (SelectedAssembly->Mounts[MountIndex].Slot != Part->Slot)
	{
		UpdateReadout(*FString::Printf(TEXT("Part has the wrong slot type: %s"), *MountId.ToString()));
		return false;
	}

	UAssemblyDefinition* Draft = NewObject<UAssemblyDefinition>(this, NAME_None, RF_Transient);
	Draft->DisplayName = SelectedAssembly->DisplayName;
	Draft->Frame = SelectedAssembly->Frame;
	Draft->Mounts = SelectedAssembly->Mounts;
	Draft->Mounts[MountIndex].Part = Part;
	if (!HasFabricatedParts(*Draft))
	{
		UpdateReadout(TEXT("Produce more matching parts first"));
		return false;
	}
	if (const FString Issue = GetHangarStockIssue(Draft); !Issue.IsEmpty())
	{
		UpdateReadout(*Issue);
		return false;
	}
	if (!UnitA->TryEquipAssembly(Draft))
	{
		const FString Issue = Draft->DescribeMountIssue();
		UpdateReadout(Issue.IsEmpty() ? TEXT("Loadout cannot be equipped") : *Issue);
		return false;
	}

	SelectedAssembly = Draft;
	SelectedMountIndex = MountIndex;
	UpdateReadout();
	return true;
}

void ACombatTurnTraining::CycleTrainingMount(int32 Direction)
{
	if (!SelectedAssembly || SelectedAssembly->Mounts.IsEmpty())
	{
		return;
	}
	const int32 Count = SelectedAssembly->Mounts.Num();
	SelectedMountIndex = (SelectedMountIndex + Direction + Count) % Count;
	UpdateReadout();
}

void ACombatTurnTraining::ToggleOpponentLoadout()
{
	if (!bSelectingAssembly || !IsValid(UnitB) || OpponentFrames.IsEmpty())
	{
		return;
	}
	bEditingOpponent = !bEditingOpponent;
	if (bEditingOpponent && !OpponentAssembly)
	{
		CycleOpponentFrame(1);
		bEditingOpponent = OpponentAssembly != nullptr;
	}
	UpdateReadout();
}

bool ACombatTurnTraining::TryEquipOpponent(UAssemblyDefinition* Assembly)
{
	if (!IsValid(UnitB) || !UnitB->TryEquipAssembly(Assembly))
	{
		return false;
	}
	OpponentAssembly = Assembly;
	UpdateReadout();
	return true;
}

void ACombatTurnTraining::CycleOpponentFrame(int32 Direction)
{
	const int32 Count = OpponentFrames.Num();
	const int32 Index = OpponentFrameIndex == INDEX_NONE ? 0 : (OpponentFrameIndex + Direction + Count) % Count;
	UAssemblyDefinition* Assembly = OpponentDraftsByPreset.FindRef(Index).Get();
	UAssemblyDefinition* Previous = OpponentAssembly.Get();
	if (TryEquipOpponent(Assembly ? Assembly : OpponentFrames[Index].Get()))
	{
		if (OpponentFrames.IsValidIndex(OpponentFrameIndex) && Previous && Previous != OpponentFrames[OpponentFrameIndex])
		{
			OpponentDraftsByPreset.Add(OpponentFrameIndex, Previous);
		}
		OpponentFrameIndex = Index;
		OpponentMountIndex = 0;
		UpdateReadout();
	}
}

void ACombatTurnTraining::CycleTrainingPart(int32 Direction)
{
	UAssemblyDefinition* Assembly = bEditingOpponent ? OpponentAssembly.Get() : SelectedAssembly.Get();
	const int32 MountIndex = bEditingOpponent ? OpponentMountIndex : SelectedMountIndex;
	if (!bSelectingAssembly || !Assembly || !Assembly->Mounts.IsValidIndex(MountIndex))
	{
		return;
	}

	const FAssemblyMount& Mount = Assembly->Mounts[MountIndex];
	const UUnitFrameDefinition* Frame = Assembly->Frame.Get();
	const FUnitFrameMount* FrameMount = Frame ? Frame->Mounts.FindByPredicate([&Mount](const FUnitFrameMount& Entry)
	{
		return Entry.MountId == Mount.MountId;
	}) : nullptr;
	const TArray<TObjectPtr<UPartDefinition>>& Parts = bEditingOpponent ? OpponentParts : AvailableTrainingParts;
	int32 Index = Parts.IndexOfByKey(Mount.Part);
	const int32 Count = Parts.Num();
	for (int32 Checked = 0; Checked < Count; ++Checked)
	{
		Index = Index == INDEX_NONE ? (Direction > 0 ? 0 : Count - 1) : (Index + Direction + Count) % Count;
		UPartDefinition* Part = Parts[Index].Get();
		if (!IsValid(Part) || Part == Mount.Part || Part->Slot != Mount.Slot
			|| (Frame && (!FrameMount || !Part->CompatibleInterfaces.Contains(FrameMount->InterfaceId))))
		{
			continue;
		}
		if (bEditingOpponent)
		{
			UAssemblyDefinition* Draft = DuplicateObject(Assembly, this);
			Draft->SetFlags(RF_Transient);
			Draft->Mounts[MountIndex].Part = Part;
			if (TryEquipOpponent(Draft))
			{
				return;
			}
		}
		else if (TrySelectTrainingPart(Mount.MountId, Part))
		{
			return;
		}
	}
}

bool ACombatTurnTraining::TryBeginTrainingCombat()
{
	if (!bSelectingAssembly || !SelectedAssembly)
	{
		return false;
	}
	if (!HasFabricatedParts(*SelectedAssembly))
	{
		UpdateReadout(TEXT("Required parts unavailable"));
		return false;
	}
	if (!HangarCombatLevel.IsNull())
	{
		if (const FString Issue = GetHangarStockIssue(); !Issue.IsEmpty())
		{
			UpdateReadout(*Issue);
			return false;
		}
		UGameInstance* Instance = GetGameInstance();
		UHangarSortie* Sortie = Instance ? Instance->GetSubsystem<UHangarSortie>() : nullptr;
		if (!Sortie || !SaveHangarRoster() || !Sortie->Queue(*GetWorld(), HangarCombatLevel, HangarRoster))
		{
			UpdateReadout(TEXT("Could not prepare hangar sortie"));
			return false;
		}
		bSelectingAssembly = false;
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, HangarCombatLevel);
		return true;
	}
	if (IsDevelopedRegionPilotAvailable() && (!IsValid(UnitA) || !UnitA->TryAssignPilot(DevelopedRegionPilot)))
	{
		UpdateReadout(TEXT("Pilot assignment unavailable"));
		return false;
	}
	if (!StartConfiguredCombat())
	{
		return false;
	}
	bSelectingAssembly = false;
	SaveTrainingAssembly();
	UpdateReadout();
	ScheduleOpponentAction();
	return true;
}

bool ACombatTurnTraining::IsDevelopedRegionPilotAvailable() const
{
	return IsValid(PilotUnlockDock) && IsValid(DevelopedRegionPilot) && PilotUnlockDock->HasDevelopedPrimaryRegion();
}

const UAssemblyDefinition* ACombatTurnTraining::GetDeployableAssembly() const
{
	return bSelectingAssembly && IsValid(SelectedAssembly) && HasFabricatedParts(*SelectedAssembly)
		? SelectedAssembly.Get() : nullptr;
}

UPilotDefinition* ACombatTurnTraining::GetSortiePilot() const
{
	return IsDevelopedRegionPilotAvailable() ? DevelopedRegionPilot.Get() : nullptr;
}

bool ACombatTurnTraining::HasFabricatedParts(const UAssemblyDefinition& Assembly) const
{
	const UResourceInventoryComponent* Inventory = ObservedPartsStock.Get();
	TMap<FName, int32> Required;
	for (const FAssemblyMount& Mount : Assembly.Mounts)
	{
		if (IsValid(Mount.Part) && FabricatedPartIds.Contains(Mount.Part->PartId))
		{
			const int32 Count = ++Required.FindOrAdd(Mount.Part->PartId);
			if (!Inventory || Inventory->GetStock(Mount.Part->PartId) < Count)
			{
				return false;
			}
		}
	}
	return true;
}

bool ACombatTurnTraining::TryPrepareNextSortie()
{
	if (!bAllowRepeatSorties || !Winner || PlayerAssemblies.IsEmpty() || !IsValid(UnitA) || !IsValid(UnitB))
	{
		return false;
	}

	Winner = nullptr;
	bVictoryRewardsDeposited = false;
	LastReactionResult = EDirectAttackResult::InvalidAttack;
	UnitA->SetActorTransform(UnitAStart, false, nullptr, ETeleportType::TeleportPhysics);
	UnitB->SetActorTransform(UnitBStart, false, nullptr, ETeleportType::TeleportPhysics);
	UnitA->ResetForTraining();
	UnitB->ResetForTraining();
	bEditingOpponent = false;
	if (OpponentAssembly)
	{
		TryEquipOpponent(OpponentAssembly);
	}
	if (IsValid(TrainingCover))
	{
		TrainingCover->RestoreCover();
	}

	bSelectingAssembly = true;
	if (!IsValid(SelectedAssembly) || !HasFabricatedParts(*SelectedAssembly) || !UnitA->TryEquipAssembly(SelectedAssembly))
	{
		SelectedAssembly = nullptr;
		SelectedAssemblyIndex = INDEX_NONE;
		SelectedMountIndex = INDEX_NONE;
		CycleTrainingAssembly(1);
	}
	UpdateReadout();
	return true;
}

UCombatCommandSet* ACombatTurnTraining::GetSortieOpponentCommands() const
{
	return bUseAlternateOpponentTactics ? OpponentCommandSet.Get() : nullptr;
}

void ACombatTurnTraining::RestoreSortieOpponentTactics(bool bAlternate)
{
	bUseAlternateOpponentTactics = bAlternate && bAutomateUnitB && bAllowOpponentTacticsSelection && IsValid(OpponentCommandSet);
	UpdateReadout();
}

void ACombatTurnTraining::RestoreSquadVictories(int64 Count)
{
	SquadVictories = FMath::Max<int64>(0, Count);
	UpdateReadout();
}

void ACombatTurnTraining::SetSquadDestination(const FText& Destination)
{
	SquadDestination = Destination;
	UpdateReadout();
}

bool ACombatTurnTraining::TryToggleOpponentTactics()
{
	if (!bSelectingAssembly || !bAutomateUnitB || !bAllowOpponentTacticsSelection || !IsValid(OpponentCommandSet))
	{
		return false;
	}
	bUseAlternateOpponentTactics = !bUseAlternateOpponentTactics;
	UpdateReadout();
	return true;
}

void ACombatTurnTraining::ToggleOpponentTacticsFromInput()
{
	TryToggleOpponentTactics();
}

void ACombatTurnTraining::RefreshFabricatedPartReadout()
{
	if (bSelectingAssembly)
	{
		UpdateReadout();
	}
}

void ACombatTurnTraining::InitializeHangarRoster()
{
	if (PlayerAssemblies.Num() < UHangarSortie::MemberCount || HangarPilots.Num() < UHangarSortie::MemberCount)
	{
		return;
	}
	TSet<UPilotDefinition*> Pilots;
	for (int32 Index = 0; Index < UHangarSortie::MemberCount; ++Index)
	{
		const FIntPoint Key(SelectedHangarMember, Index);
	UAssemblyDefinition* Assembly = AlliedDraftsByMemberAndPreset.FindRef(Key).Get();
	const bool bDraftUnavailable = Assembly && (!HasFabricatedParts(*Assembly) || !GetHangarStockIssue(Assembly).IsEmpty());
	if (!Assembly || bDraftUnavailable)
	{
		Assembly = PlayerAssemblies[Index].Get();
	}
		UPilotDefinition* Pilot = HangarPilots[Index].Get();
		if (!IsValid(Assembly) || !IsValid(Pilot) || Pilots.Contains(Pilot))
		{
			HangarRoster.Reset();
			return;
		}
		Pilots.Add(Pilot);
		HangarRoster.Add({Assembly, Pilot, Index});
	}
	if (IsValid(SelectedAssembly))
	{
		StoreHangarSelection();
	}

	const USaveGame* Saved = URunCheckpointSave::LoadSection(LoadoutSaveSlot, ActiveRunId);
	if (const UHangarRosterSave* RosterSave = Cast<UHangarRosterSave>(Saved);
		RosterSave && RosterSave->Members.Num() == HangarRoster.Num())
	{
		TArray<FHangarMember> Restored;
		Pilots.Reset();
		for (const FHangarSavedMember& SavedMember : RosterSave->Members)
		{
			UPilotDefinition* Pilot = SavedMember.Pilot.LoadSynchronous();
			const UAssemblyLoadoutSave* Loadout = Cast<UAssemblyLoadoutSave>(UGameplayStatics::LoadGameFromMemory(SavedMember.Loadout));
			if (!Loadout || !IsValid(Pilot) || !HangarPilots.Contains(Pilot) || Pilots.Contains(Pilot))
			{
				break;
			}
			const int32 PresetIndex = PlayerAssemblies.IndexOfByPredicate([Loadout](const UAssemblyDefinition* Preset)
			{
				return IsValid(Preset) && Loadout->MatchesPreset(*Preset);
			});
			UAssemblyDefinition* Assembly = PlayerAssemblies.IsValidIndex(PresetIndex)
				? Loadout->BuildAssembly(*PlayerAssemblies[PresetIndex], AvailableTrainingParts, this) : nullptr;
			if (!IsValid(Assembly) || !HasFabricatedParts(*Assembly))
			{
				break;
			}
			Pilots.Add(Pilot);
			Restored.Add({Assembly, Pilot, PresetIndex});
		}
		if (Restored.Num() == HangarRoster.Num())
		{
			HangarRoster = MoveTemp(Restored);
		}
	}
	else if (const UAssemblyLoadoutSave* LegacySave = Cast<UAssemblyLoadoutSave>(Saved))
	{
		if (TryRestoreTrainingLoadout(*LegacySave))
		{
			StoreHangarSelection();
		}
	}

	const FHangarMember& Lead = HangarRoster[0];
	if (IsValid(UnitA) && UnitA->TryEquipAssembly(Lead.Assembly))
	{
		SelectedAssembly = Lead.Assembly;
		SelectedAssemblyIndex = Lead.PresetIndex;
	}
}

void ACombatTurnTraining::StoreHangarSelection()
{
	FHangarMember& Member = HangarRoster[SelectedHangarMember];
	Member.Assembly = SelectedAssembly;
	Member.PresetIndex = SelectedAssemblyIndex;
}

void ACombatTurnTraining::CycleHangarMember()
{
	if (!bSelectingAssembly || HangarRoster.IsEmpty() || !IsValid(UnitA))
	{
		return;
	}
	StoreHangarSelection();
	const int32 Next = (SelectedHangarMember + 1) % HangarRoster.Num();
	const FHangarMember& Member = HangarRoster[Next];
	if (UnitA->TryEquipAssembly(Member.Assembly))
	{
		SelectedHangarMember = Next;
		SelectedAssembly = Member.Assembly;
		SelectedAssemblyIndex = Member.PresetIndex;
		SelectedMountIndex = 0;
		UpdateReadout();
	}
}

void ACombatTurnTraining::CycleHangarPilot()
{
	if (!bSelectingAssembly || HangarRoster.IsEmpty())
	{
		return;
	}
	FHangarMember& Selected = HangarRoster[SelectedHangarMember];
	const int32 Current = HangarPilots.IndexOfByKey(Selected.Pilot);
	UPilotDefinition* Next = HangarPilots[(Current + 1) % HangarPilots.Num()].Get();
	if (!IsValid(Next))
	{
		return;
	}
	for (FHangarMember& Member : HangarRoster)
	{
		if (Member.Pilot == Next)
		{
			Member.Pilot = Selected.Pilot;
			break;
		}
	}
	Selected.Pilot = Next;
	UpdateReadout();
}

FString ACombatTurnTraining::GetHangarStockIssue(const UAssemblyDefinition* Replacement) const
{
	if (HangarRoster.IsEmpty() || (HangarPartStock.IsEmpty() && FabricatedPartIds.IsEmpty()))
	{
		return {};
	}

	const auto CountParts = [this](const UAssemblyDefinition* Active)
	{
		TMap<FName, int32> Counts;
		for (int32 Index = 0; Index < HangarRoster.Num(); ++Index)
		{
			const UAssemblyDefinition* Assembly = Index == SelectedHangarMember ? Active : HangarRoster[Index].Assembly.Get();
			if (IsValid(Assembly))
			{
				for (const FAssemblyMount& Mount : Assembly->Mounts)
				{
					if (IsValid(Mount.Part))
					{
						++Counts.FindOrAdd(Mount.Part->PartId);
					}
				}
			}
		}
		return Counts;
	};

	const TMap<FName, int32> Current = CountParts(SelectedAssembly.Get());
	const TMap<FName, int32> Proposed = Replacement ? CountParts(Replacement) : Current;
	TArray<FName> PartIds;
	Proposed.GetKeys(PartIds);
	PartIds.Sort(FNameLexicalLess());
	const UResourceInventoryComponent* Inventory = ObservedPartsStock.Get();
	for (FName PartId : PartIds)
	{
		const int32* Stock = HangarPartStock.Find(PartId);
		int32 Available = Stock ? FMath::Max(0, *Stock) : MAX_int32;
		if (FabricatedPartIds.Contains(PartId))
		{
			Available = FMath::Min(Available, Inventory ? Inventory->GetStock(PartId) : 0);
		}
		const int32 Count = Proposed.FindChecked(PartId);
		// A previously saved roster can be repaired even if the available stock has since decreased.
		if (Count > Available && (!Replacement || Count > Current.FindRef(PartId)))
		{
			return FString::Printf(TEXT("Squad stock: %s requires %d, available %d"), *PartId.ToString(), Count, Available);
		}
	}
	return {};
}

bool ACombatTurnTraining::SaveHangarRoster()
{
	if (HangarRoster.Num() != UHangarSortie::MemberCount || LoadoutSaveSlot.IsEmpty())
	{
		return false;
	}
	StoreHangarSelection();
	UHangarRosterSave* Save = NewObject<UHangarRosterSave>();
	for (const FHangarMember& Member : HangarRoster)
	{
		if (!IsValid(Member.Assembly) || !IsValid(Member.Pilot) || !PlayerAssemblies.IsValidIndex(Member.PresetIndex)
			|| !HasFabricatedParts(*Member.Assembly))
		{
			return false;
		}
		UAssemblyLoadoutSave* Loadout = NewObject<UAssemblyLoadoutSave>();
		FHangarSavedMember& SavedMember = Save->Members.AddDefaulted_GetRef();
		SavedMember.Pilot = Member.Pilot.Get();
		if (!Loadout->Capture(*PlayerAssemblies[Member.PresetIndex], *Member.Assembly)
			|| !UGameplayStatics::SaveGameToMemory(Loadout, SavedMember.Loadout))
		{
			return false;
		}
	}
	return URunCheckpointSave::SaveSection(Save, LoadoutSaveSlot, ActiveRunId);
}

void ACombatTurnTraining::RestoreTrainingAssembly()
{
	if (!IsValid(UnitA) || !URunCheckpointSave::HasSection(LoadoutSaveSlot, ActiveRunId))
	{
		return;
	}
	const UAssemblyLoadoutSave* Save = Cast<UAssemblyLoadoutSave>(URunCheckpointSave::LoadSection(LoadoutSaveSlot, ActiveRunId));
	if (!Save || !TryRestoreTrainingLoadout(*Save))
	{
		UE_LOG(LogMechaSRPG, Warning, TEXT("Saved training loadout '%s' is unavailable. Keeping the default loadout."), *LoadoutSaveSlot);
	}
	if (Save)
	{
		RestoreOpponentAssembly(*Save);
	}
}

void ACombatTurnTraining::RestoreOpponentAssembly(const UAssemblyLoadoutSave& Checkpoint)
{
	if (OpponentFrames.IsEmpty() || Checkpoint.OpponentLoadout.IsEmpty())
	{
		return;
	}
	const UAssemblyLoadoutSave* Save = Cast<UAssemblyLoadoutSave>(UGameplayStatics::LoadGameFromMemory(Checkpoint.OpponentLoadout));
	if (Save)
	{
		const int32 Index = OpponentFrames.IndexOfByPredicate([Save](const UAssemblyDefinition* Preset)
		{
			return IsValid(Preset) && Save->MatchesPreset(*Preset);
		});
		if (Index != INDEX_NONE
			&& TryEquipOpponent(Save->BuildAssembly(*OpponentFrames[Index], OpponentParts, this)))
		{
			OpponentFrameIndex = Index;
			return;
		}
	}
	UE_LOG(LogMechaSRPG, Warning, TEXT("Saved opponent loadout '%s' is unavailable. Keeping the default opponent."), *LoadoutSaveSlot);
}

bool ACombatTurnTraining::TryRestoreTrainingLoadout(const UAssemblyLoadoutSave& Save)
{
	if (!bSelectingAssembly || !IsValid(UnitA))
	{
		return false;
	}
	for (int32 Index = 0; Index < PlayerAssemblies.Num(); ++Index)
	{
		const UAssemblyDefinition* Preset = PlayerAssemblies[Index].Get();
		if (!IsValid(Preset) || !Save.MatchesPreset(*Preset))
		{
			continue;
		}
		UAssemblyDefinition* Restored = Save.BuildAssembly(*Preset, AvailableTrainingParts, this);
		if (!Restored || !HasFabricatedParts(*Restored) || !UnitA->TryEquipAssembly(Restored))
		{
			return false;
		}
		bool bMatchesPreset = true;
		for (int32 MountIndex = 0; MountIndex < Preset->Mounts.Num(); ++MountIndex)
		{
			bMatchesPreset &= Preset->Mounts[MountIndex].Part == Restored->Mounts[MountIndex].Part;
		}
		SelectedAssemblyIndex = Index;
		SelectedAssembly = bMatchesPreset ? PlayerAssemblies[Index].Get() : Restored;
		SelectedMountIndex = 0;
		UpdateReadout();
		return true;
	}
	return false;
}

bool ACombatTurnTraining::CaptureTrainingLoadout(UAssemblyLoadoutSave& Save) const
{
	const UAssemblyDefinition* Preset = PlayerAssemblies.IsValidIndex(SelectedAssemblyIndex)
		? PlayerAssemblies[SelectedAssemblyIndex].Get() : nullptr;
	return IsValid(Preset) && IsValid(SelectedAssembly) && Save.Capture(*Preset, *SelectedAssembly);
}

bool ACombatTurnTraining::SaveTrainingAssembly() const
{
	if (LoadoutSaveSlot.IsEmpty() || !SelectedAssembly || !PlayerAssemblies.IsValidIndex(SelectedAssemblyIndex))
	{
		return false;
	}
	UAssemblyLoadoutSave* Save = NewObject<UAssemblyLoadoutSave>();
	if (OpponentAssembly && OpponentFrames.IsValidIndex(OpponentFrameIndex))
	{
		UAssemblyLoadoutSave* OpponentSave = NewObject<UAssemblyLoadoutSave>();
		if (!OpponentSave->Capture(*OpponentFrames[OpponentFrameIndex], *OpponentAssembly)
			|| !UGameplayStatics::SaveGameToMemory(OpponentSave, Save->OpponentLoadout))
		{
			UE_LOG(LogMechaSRPG, Warning, TEXT("Could not capture opponent loadout '%s'."), *LoadoutSaveSlot);
			return false;
		}
	}
	if (!CaptureTrainingLoadout(*Save) || !URunCheckpointSave::SaveSection(Save, LoadoutSaveSlot, ActiveRunId))
	{
		UE_LOG(LogMechaSRPG, Warning, TEXT("Could not save training loadout '%s'."), *LoadoutSaveSlot);
		return false;
	}
	return true;
}

void ACombatTurnTraining::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(OpponentActionTimer);
	if (UResourceInventoryComponent* Inventory = ObservedPartsStock.Get())
	{
		Inventory->OnStockChanged.RemoveAll(this);
	}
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
		if (IsValid(OpponentCommandSet) && (!bAllowOpponentTacticsSelection || bUseAlternateOpponentTactics))
		{
			for (const FCombatCommandRule& Rule : OpponentCommandSet->Rules)
			{
				if (MatchesOpponentRule(Rule) && TryExecuteOpponentCommand(Rule.Action))
				{
					ScheduleOpponentAction();
					return;
				}
			}
		}
		else
		{
			for (const ETrainingOpponentCommand Command : OpponentCommands)
			{
				if (TryExecuteOpponentCommand(Command))
				{
					ScheduleOpponentAction();
					return;
				}
			}
		}
	}

	FinishTrainingTurn();
}

bool ACombatTurnTraining::MatchesOpponentRule(const FCombatCommandRule& Rule) const
{
	switch (Rule.Condition)
	{
	case ECombatCommandCondition::Always:
		return true;
	case ECombatCommandCondition::TargetMountHealthAtMost:
		int32 Health;
		return UnitA->GetPartHealth(Rule.TargetMount, Health) && Health > 0 && Health <= Rule.HealthThreshold;
	}
	return false;
}

bool ACombatTurnTraining::TryExecuteOpponentCommand(ETrainingOpponentCommand Command)
{
	switch (Command)
	{
	case ETrainingOpponentCommand::AttackBody:
		return TryAttackMount(APartDamageTarget::BodyMount);
	case ETrainingOpponentCommand::AttackLeftArm:
		return TryAttackMount(APartDamageTarget::ResolveTrainingMount(GetOpponent(GetActiveUnit()), APartDamageTarget::LeftMount));
	case ETrainingOpponentCommand::ApproachOpponent:
		return TryApproachOpponent();
	case ETrainingOpponentCommand::ReserveReaction:
		return TryReserveTrainingReaction();
	}
	return false;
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

bool ACombatTurnTraining::ResolveAttackStats(const ACombatUnit* Attacker, FWeaponAttackStats& OutStats, FName& OutWeaponMount)
{
	if (!IsValid(Attacker))
	{
		return false;
	}
	OutWeaponMount = NAME_None;
	OutStats = {AttackCost, DamagePerHit, AttackRange};
	if (const UPartDefinition* Part = Attacker->GetEquippedPart(TrainingWeaponMount))
	{
		int32 Health = 0;
		const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Part);
		if (!IsValid(Weapon) || !Attacker->GetPartHealth(TrainingWeaponMount, Health) || Health <= 0)
		{
			UpdateReadout(TEXT("Weapon unavailable"));
			return false;
		}
		OutStats = Weapon->AttackStats;
		OutWeaponMount = TrainingWeaponMount;
	}
	return OutStats.ActionPointCost > 0 && OutStats.Damage > 0 && FMath::IsFinite(OutStats.Range) && OutStats.Range > 0.0f;
}

bool ACombatTurnTraining::TryAttackMount(FName Mount)
{
	ACombatUnit* Attacker = GetActiveUnit();
	APartDamageTarget* Defender = GetOpponent(Attacker);
	FWeaponAttackStats Stats;
	FName WeaponMount;
	if (!Defender || !ResolveAttackStats(Attacker, Stats, WeaponMount))
	{
		return false;
	}

	const EDirectAttackResult Result = TryDirectAttack(Attacker, Defender, Mount, Stats.ActionPointCost, Stats.Damage,
		Stats.Range, BaseHitChance, ElevationHitPenalty);
	return ShowAttackResult(Result);
}

bool ACombatTurnTraining::TryAttackTrainingCover()
{
	if (!IsValid(TrainingCover) || TrainingCover->GetCoverHealth() == 0)
	{
		UpdateReadout(TEXT("Cover unavailable"));
		return false;
	}
	ACombatUnit* Attacker = GetActiveUnit();
	FWeaponAttackStats Stats;
	FName WeaponMount;
	if (!ResolveAttackStats(Attacker, Stats, WeaponMount))
	{
		return false;
	}
	const EDirectAttackResult Result = TryDirectAttackCover(Attacker, TrainingCover, Stats.ActionPointCost, Stats.Damage,
		Stats.Range, BaseHitChance, ElevationHitPenalty);
	return ShowAttackResult(Result, TrainingCover->GetCoverHealth() == 0 ? TEXT("Cover destroyed") : TEXT(""));
}

bool ACombatTurnTraining::ShowAttackResult(EDirectAttackResult Result, const TCHAR* HitFeedback)
{
	UpdateReadout(DescribeAttackResult(Result, HitFeedback));
	return Result == EDirectAttackResult::Hit || Result == EDirectAttackResult::Miss;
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
	FWeaponAttackStats Stats;
	FName WeaponMount;
	if (!ResolveAttackStats(Shooter, Stats, WeaponMount))
	{
		return false;
	}
	ACombatUnit* Target = GetOpponent(Shooter);
	const FName TargetMount = APartDamageTarget::ResolveTrainingMount(Target, APartDamageTarget::LeftMount);
	const bool bReserved = ReserveDirectReaction(Shooter, Target, TargetMount,
		Stats.ActionPointCost, Stats.Damage, Stats.Range, BaseHitChance, ElevationHitPenalty, WeaponMount);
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
	if (Winner && bAllowRepeatSorties)
	{
		TryPrepareNextSortie();
	}
	else if (bSelectingAssembly)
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
		TryAttackMount(APartDamageTarget::ResolveTrainingMount(GetOpponent(GetActiveUnit()), APartDamageTarget::LeftMount));
	}
}

void ACombatTurnTraining::AttackRight()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryAttackMount(APartDamageTarget::ResolveTrainingMount(GetOpponent(GetActiveUnit()), APartDamageTarget::RightMount));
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

void ACombatTurnTraining::AttackWeapon()
{
	if (!IsAutomatedOpponentTurn())
	{
		TryAttackMount(TrainingWeaponMount);
	}
}

void ACombatTurnTraining::HandleTrainingDefeat(ACombatUnit* Unit)
{
	APartDamageTarget* Opponent = GetOpponent(Unit);
	if (Winner || bSelectingAssembly || !IsValid(Opponent) || Opponent->IsCombatDisabled())
	{
		return;
	}
	Winner = Opponent;
	GetWorldTimerManager().ClearTimer(OpponentActionTimer);
	EndCombat();
	if (Winner == UnitA && !VictoryRewards.IsEmpty() && IsValid(FabricatedPartStock))
	{
		if (UResourceInventoryComponent* Inventory = FabricatedPartStock->GetProductionInventory())
		{
			bVictoryRewardsDeposited = Inventory->TryExchange({}, VictoryRewards);
		}
	}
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
		if (bEditingOpponent && OpponentAssembly)
		{
			if (Direction.Y != 0.0)
			{
				CycleOpponentFrame(Direction.Y > 0.0 ? -1 : 1);
			}
			else if (const int32 Count = OpponentAssembly->Mounts.Num(); Count > 0 && Direction.X != 0.0)
			{
				OpponentMountIndex = (OpponentMountIndex + (Direction.X > 0.0 ? 1 : -1) + Count) % Count;
				UpdateReadout();
			}
			return;
		}
		if (Direction.Y != 0.0)
		{
			CycleTrainingAssembly(Direction.Y > 0.0 ? -1 : 1);
		}
		else if (Direction.X != 0.0)
		{
			CycleTrainingMount(Direction.X > 0.0 ? 1 : -1);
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
		if (bEditingOpponent && OpponentAssembly && OpponentAssembly->Mounts.IsValidIndex(OpponentMountIndex))
		{
			const FAssemblyMount& Mount = OpponentAssembly->Mounts[OpponentMountIndex];
			const UPartDefinition* Part = Mount.Part.Get();
			FString Text = FString::Printf(TEXT("Native: %s\n%s: %s"),
				*OpponentAssembly->DisplayName.ToString(), *Mount.MountId.ToString(),
				Part ? *Part->PartId.ToString() : TEXT("-"));
			if (Part)
			{
				Text += FString::Printf(TEXT(" | %d HP"), Part->MaxHealth);
			}
			FAssemblyPreviewStats Preview;
			if (OpponentAssembly->TryBuildPreviewStats(Preview))
			{
				Text += FString::Printf(TEXT("\nTotal part HP: %lld"), Preview.TotalPartHealth);
				if (Preview.Sensor)
				{
					Text += FString::Printf(TEXT(" | Sensor: %.1f m"), Preview.Sensor->M1SensorRangeCm / 100.0f);
				}
				if (const UWeaponPartDefinition* Weapon = Preview.Weapon)
				{
					Text += FString::Printf(TEXT("\n%s | %d damage | %.1f m | %d shots/turn | %d ammo"),
						Weapon->bM1IndirectFire ? TEXT("Indirect") : TEXT("Direct"), Weapon->AttackStats.Damage,
						Weapon->AttackStats.Range / 100.0f, Weapon->M1ShotsPerTurn, Weapon->M1AmmoCapacity);
				}
			}
			Text += TEXT("\n[Left/Right] Frame  [Up/Down] Mount\n[, / .] Module  [O] Allied  [Enter] Deploy");
			Readout->SetText(FText::FromString(Text));
			return;
		}
		const UAssemblyDefinition* Choice = SelectedAssembly.Get();
		const FString Name = Choice
			? (Choice->DisplayName.IsEmpty() ? Choice->GetName() : Choice->DisplayName.ToString())
			: TEXT("No valid loadout");
		const UAssemblyDefinition* Preset = PlayerAssemblies.IsValidIndex(SelectedAssemblyIndex)
			? PlayerAssemblies[SelectedAssemblyIndex].Get() : nullptr;
		const bool bCustomized = Choice && Preset && Choice != Preset;
		FString AssemblyStats;
		FAssemblyPreviewStats Preview;
		if (Choice && (Choice->Frame || !HangarCombatLevel.IsNull()) && Choice->TryBuildPreviewStats(Preview))
		{
			AssemblyStats = FString::Printf(TEXT("\nPart HP total: %lld"), Preview.TotalPartHealth);
			if (Preview.Sensor)
			{
				AssemblyStats += FString::Printf(TEXT(" | Sensor: %.1f m"), Preview.Sensor->M1SensorRangeCm / 100.0f);
			}
			AssemblyStats += Preview.MissingMassCount == 0
				? FString::Printf(TEXT("\nMass: %.1f kg"), Preview.MassKg)
				: FString::Printf(TEXT("\nMass: incomplete (%d missing)"), Preview.MissingMassCount);
			FAssemblyPreviewStats Baseline;
			if (bCustomized && Preview.MissingMassCount == 0 && Preset->TryBuildPreviewStats(Baseline)
				&& Baseline.MissingMassCount == 0)
			{
				AssemblyStats += FString::Printf(TEXT(" (%+.1f kg vs preset)"), Preview.MassKg - Baseline.MassKg);
			}
			if (const UWeaponPartDefinition* Weapon = Preview.Weapon; Weapon && !HangarCombatLevel.IsNull())
			{
				AssemblyStats += FString::Printf(TEXT("\nWeapon: %d damage | %.1f m | %d shots/turn | %d ammo"),
					Weapon->AttackStats.Damage, Weapon->AttackStats.Range / 100.0f,
					Weapon->M1ShotsPerTurn, Weapon->M1AmmoCapacity);
			}
		}
		FString MountText;
		if (Choice && Choice->Mounts.IsValidIndex(SelectedMountIndex))
		{
			const FAssemblyMount& Mount = Choice->Mounts[SelectedMountIndex];
			if (IsValid(Mount.Part))
			{
				MountText = FString::Printf(TEXT("\n%s: %s (%d HP)"),
					*Mount.MountId.ToString(), *Mount.Part->PartId.ToString(), Mount.Part->MaxHealth);
				if (Choice->Frame && FMath::IsFinite(Mount.Part->MassKg) && Mount.Part->MassKg > 0.0f)
				{
					MountText += FString::Printf(TEXT(" | %.1f kg"), Mount.Part->MassKg);
				}
				if (const UWeaponPartDefinition* Weapon = Cast<UWeaponPartDefinition>(Mount.Part); Weapon && HangarCombatLevel.IsNull())
				{
					const FWeaponAttackStats& Stats = Weapon->AttackStats;
					MountText += FString::Printf(TEXT("\n%d AP | %d damage | %.1f m"),
						Stats.ActionPointCost, Stats.Damage, Stats.Range / 100.0f);
				}
			}
		}

		FString Supply;
		if (HangarRoster.IsValidIndex(SelectedHangarMember))
		{
			const UPilotDefinition* Pilot = HangarRoster[SelectedHangarMember].Pilot;
			Supply += FString::Printf(TEXT("\n[Tab] Unit %d/%d  [P] Pilot: %s"), SelectedHangarMember + 1,
				HangarRoster.Num(), *Pilot->DisplayName.ToString());
		}
		if (const UResourceInventoryComponent* Inventory = ObservedPartsStock.Get())
		{
			for (FName PartId : FabricatedPartIds)
			{
				Supply += FString::Printf(TEXT("\nStock %s: %d"), *PartId.ToString(), Inventory->GetStock(PartId));
			}
		}
		if (*Feedback)
		{
			Supply += FString::Printf(TEXT("\n%s"), Feedback);
		}
		if (bAutomateUnitB && bAllowOpponentTacticsSelection && IsValid(OpponentCommandSet))
		{
			const FString TacticsName = bUseAlternateOpponentTactics
				? (OpponentCommandSet->DisplayName.IsEmpty() ? OpponentCommandSet->GetName() : OpponentCommandSet->DisplayName.ToString())
				: TEXT("Standard");
			Supply += FString::Printf(TEXT("\n[L] Opponent tactics: %s"), *TacticsName);
		}
		if (!SquadDestination.IsEmpty())
		{
			Supply += FString::Printf(TEXT("\n[M] Sortie: %s"), *SquadDestination.ToString());
		}
		if (SquadVictories > 0)
		{
			Supply += FString::Printf(TEXT("\nSquad victories: %lld"), SquadVictories);
		}
		if (IsValid(PilotUnlockDock) && IsValid(DevelopedRegionPilot))
		{
			Supply += FString::Printf(TEXT("\nPilot: %s (%s)"), *DevelopedRegionPilot->DisplayName.ToString(),
				IsDevelopedRegionPilotAvailable() ? TEXT("ready for deployment") : TEXT("requires region development"));
		}
		Readout->SetText(FText::FromString(FString::Printf(
			TEXT("Loadout: %s%s%s%s\n[Left/Right] Preset  [Up/Down] Slot\n[, / .] Part  [Enter] Deploy%s"),
			*Name, bCustomized ? TEXT(" (custom)") : TEXT(""), *MountText, *AssemblyStats, *(OpponentFrames.IsEmpty() ? Supply : Supply + TEXT("\n[O] Native loadout")))));
		return;
	}
	if (Winner)
	{
		FString Result = Winner == UnitA ? TEXT("Unit A wins") : TEXT("Unit B wins");
		if (Winner == UnitA && !VictoryRewards.IsEmpty())
		{
			if (bVictoryRewardsDeposited)
			{
				TArray<FName> Resources;
				VictoryRewards.GetKeys(Resources);
				Resources.Sort(FNameLexicalLess());
				for (FName Resource : Resources)
				{
					Result += FString::Printf(TEXT("\nStock +%d %s"), VictoryRewards.FindRef(Resource), *Resource.ToString());
				}
			}
			else
			{
				Result += TEXT("\nReward deposit failed");
			}
		}
		if (bAllowRepeatSorties)
		{
			Result += TEXT("\n[Enter] Prepare next sortie");
		}
		Readout->SetText(FText::FromString(Result));
		return;
	}
	const ACombatUnit* Active = GetActiveUnit();
	const TCHAR* Label = Active == UnitA ? TEXT("A") : TEXT("B");
	FString Controls = IsAutomatedOpponentTurn() ? TEXT("Opponent turn")
		: TEXT("[Arrows] Move  [1-3] Attack  [4] Cover  [R] React  [Enter] End");
	const ACombatUnit* Target = GetOpponent(Active);
	if (!TrainingWeaponMount.IsNone() && Target && Target->GetEquippedPart(TrainingWeaponMount) && !IsAutomatedOpponentTurn())
	{
		Controls += TEXT("\n[5] Target weapon");
	}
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
	FString UnitLabel = FString::Printf(TEXT("Unit %s"), Label);
	if (const UPilotDefinition* Pilot = Active ? Active->GetPilot() : nullptr; IsValid(Pilot) && !Pilot->DisplayName.IsEmpty())
	{
		UnitLabel += FString::Printf(TEXT(" (%s)"), *Pilot->DisplayName.ToString());
	}
	const FText Text = Active
		? FText::FromString(FString::Printf(TEXT("%s  |  AP %d\n%s%s%s"),
			*UnitLabel, Active->GetActionPoints(), *Controls, Status.IsEmpty() ? TEXT("") : TEXT("\n"), *Status))
		: FText::FromString(TEXT("No active unit"));
	Readout->SetText(Text);
}
