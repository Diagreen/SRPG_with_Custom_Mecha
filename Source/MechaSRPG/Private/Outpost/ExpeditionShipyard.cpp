#include "Outpost/ExpeditionShipyard.h"

#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/HangarSortie.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/ExpeditionTerrain.h"
#include "Outpost/RunCheckpointSave.h"
#include "Outpost/RunSessionSave.h"
#include "Production/ConveyorCheckpoint.h"
#include "Production/ResourceInventoryComponent.h"
#include "Units/PilotDefinition.h"

namespace
{
	bool IsEncounterTestShipyard(const AExpeditionShipyard& Shipyard)
	{
		return UGameplayStatics::GetCurrentLevelName(&Shipyard) == TEXT("L_Test_BaseBuild");
	}
}

AExpeditionShipyard::AExpeditionShipyard()
{
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ShipyardReadout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24);
}

void AExpeditionShipyard::BeginPlay()
{
	Super::BeginPlay();
	RestoreConstruction(CompletionTick, {}, {}, nullptr, false);
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.AddUObject(this, &AExpeditionShipyard::RefreshConstruction);
	}
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::J, IE_Pressed, this, &AExpeditionShipyard::StartFromInput);
			InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AExpeditionShipyard::LoadCargoFromInput);
			InputComponent->BindKey(EKeys::Y, IE_Pressed, this, &AExpeditionShipyard::EmbarkFromInput);
			InputComponent->BindKey(EKeys::O, IE_Pressed, this, &AExpeditionShipyard::DepartFromInput);
			if (IsEncounterTestShipyard(*this))
			{
				InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &AExpeditionShipyard::OpenBasinTest);
				InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &AExpeditionShipyard::OpenRidgeTest);
			}
		}
	}
}

void AExpeditionShipyard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool AExpeditionShipyard::TryStartConstruction()
{
	if (bStarting || CompletionTick != INDEX_NONE || !IsValid(Clock) || Clock->IsRunClockStopped()
		|| !IsValid(StockOwner) || ConstructionCost.IsEmpty() || ConstructionTicks <= 0)
	{
		return false;
	}
	const int64 StartTick = Clock->GetElapsedTicks();
	if (StartTick > MAX_int64 - ConstructionTicks)
	{
		return false;
	}
	TGuardValue<bool> Starting(bStarting, true);
	UResourceInventoryComponent* Inventory = StockOwner->FindComponentByClass<UResourceInventoryComponent>();
	if (!Inventory || !Inventory->TryExchange(ConstructionCost, {}))
	{
		return false;
	}
	CompletionTick = StartTick + ConstructionTicks;
	RefreshConstruction();
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition construction started tick=%lld due=%lld"), StartTick, CompletionTick);
	return true;
}

bool AExpeditionShipyard::HasCompletedVessel() const
{
	return CompletionTick != INDEX_NONE && IsValid(Clock) && GetRemainingTicks() == 0;
}

bool AExpeditionShipyard::TryLoadCargo()
{
	if (bLoading || !HasCompletedVessel() || Clock->IsRunClockStopped() || !IsValid(StockOwner)
		|| !LoadedSupplies.IsEmpty() || SupplyManifest.IsEmpty() || SettlementManifest.IsEmpty())
	{
		return false;
	}
	TMap<FName, int32> Total;
	for (const TMap<FName, int32>* Manifest : {&SupplyManifest, &SettlementManifest})
	{
		for (const auto& Entry : *Manifest)
		{
			int32& Quantity = Total.FindOrAdd(Entry.Key);
			if (Entry.Key.IsNone() || Entry.Value <= 0 || Quantity > MAX_int32 - Entry.Value)
			{
				return false;
			}
			Quantity += Entry.Value;
		}
	}
	TGuardValue<bool> Loading(bLoading, true);
	UResourceInventoryComponent* Inventory = StockOwner->FindComponentByClass<UResourceInventoryComponent>();
	if (!Inventory || !Inventory->TryExchange(Total, {}))
	{
		return false;
	}
	LoadedSupplies = SupplyManifest;
	LoadedSettlementCargo = SettlementManifest;
	UpdateCargoReadout();
	return true;
}

bool AExpeditionShipyard::IsRosterValid(const UHangarRosterSave& Roster)
{
	if (Roster.Members.Num() != UHangarSortie::MemberCount)
	{
		return false;
	}
	TSet<const UPilotDefinition*> Pilots;
	for (const FHangarSavedMember& Member : Roster.Members)
	{
		const UPilotDefinition* Pilot = Member.Pilot.LoadSynchronous();
		if (!IsValid(Pilot) || Pilots.Contains(Pilot)
			|| !Cast<UAssemblyLoadoutSave>(UGameplayStatics::LoadGameFromMemory(Member.Loadout)))
		{
			return false;
		}
		Pilots.Add(Pilot);
	}
	return true;
}

bool AExpeditionShipyard::TryEmbarkHangarRoster()
{
	if (!HasCompletedVessel() || Clock->IsRunClockStopped() || LoadedSupplies.IsEmpty() || IsValid(EmbarkedRoster))
	{
		return false;
	}
	FGuid ActiveRunId;
	const FString Slot = URunSessionSave::ResolveSlot(HangarRosterSlot, RunSessionProfile, ActiveRunId);
	UHangarRosterSave* Roster = Cast<UHangarRosterSave>(URunCheckpointSave::LoadSection(Slot, ActiveRunId));
	if (!Roster || !IsRosterValid(*Roster))
	{
		return false;
	}
	EmbarkedRoster = Roster;
	UpdateCargoReadout();
	return true;
}

bool AExpeditionShipyard::TryDepart()
{
	if (bDeparted || !HasCompletedVessel() || Clock->IsRunClockStopped()
		|| !IsValid(EmbarkedRoster) || LoadedSupplies.IsEmpty() || LoadedSettlementCargo.IsEmpty()
		|| !IsValid(RunCheckpoint))
	{
		return false;
	}
	bDeparted = true;
	if (!RunCheckpoint->SaveLogistics())
	{
		bDeparted = false;
		return false;
	}
	UpdateCargoReadout();
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition vessel departed tick=%lld"), Clock->GetElapsedTicks());
	return true;
}

int64 AExpeditionShipyard::GetRemainingTicks() const
{
	return FMath::Max<int64>(0, CompletionTick - Clock->GetElapsedTicks());
}

void AExpeditionShipyard::RefreshConstruction()
{
	if (CompletionTick == INDEX_NONE)
	{
		return;
	}
	const int64 Remaining = GetRemainingTicks();
	if (DisplayedRemaining == Remaining)
	{
		return;
	}
	DisplayedRemaining = Remaining;
	if (Remaining == 0)
	{
		UpdateCargoReadout();
		UE_LOG(LogMechaSRPG, Display, TEXT("Expedition construction completed tick=%lld"), Clock->GetElapsedTicks());
	}
	else
	{
		Readout->SetText(FText::FromString(FString::Printf(TEXT("Expedition vessel | %lld ticks remaining"), Remaining)));
	}
}

void AExpeditionShipyard::UpdateCargoReadout()
{
	if (LoadedSupplies.IsEmpty())
	{
		Readout->SetText(FText::FromString(TEXT("Expedition vessel ready | [H] Load cargo")));
		return;
	}
	int64 SupplyCount = 0;
	int64 SettlementCount = 0;
	for (const auto& Entry : LoadedSupplies)
	{
		SupplyCount += Entry.Value;
	}
	for (const auto& Entry : LoadedSettlementCargo)
	{
		SettlementCount += Entry.Value;
	}
	const int32 Embarked = EmbarkedRoster ? EmbarkedRoster->Members.Num() : 0;
	const TCHAR* DepartedStatus = IsEncounterTestShipyard(*this)
		? TEXT("Vessel departed | [F7] Basin test | [F8] Ridge test") : TEXT("Vessel departed");
	const TCHAR* Status = bDeparted ? DepartedStatus : Embarked
		? TEXT("5 mechs and 5 pilots embarked | [O] Depart") : TEXT("[Y] Embark saved hangar roster");
	Readout->SetText(FText::FromString(FString::Printf(
		TEXT("Supplies %lld | Settlement %lld\n%s"), SupplyCount, SettlementCount, Status)));
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition cargo supplies=%lld settlement=%lld embarked=%d"),
		SupplyCount, SettlementCount, Embarked);
}

void AExpeditionShipyard::RestoreConstruction(int64 SavedCompletionTick, const TMap<FName, int32>& SavedSupplies,
	const TMap<FName, int32>& SavedSettlementCargo, UHangarRosterSave* SavedRoster, bool bSavedDeparted)
{
	CompletionTick = SavedCompletionTick;
	LoadedSupplies = SavedSupplies;
	LoadedSettlementCargo = SavedSettlementCargo;
	EmbarkedRoster = SavedRoster;
	bDeparted = bSavedDeparted;
	DisplayedRemaining = INDEX_NONE;
	if (CompletionTick == INDEX_NONE)
	{
		Readout->SetText(FText::FromString(TEXT("Expedition shipyard | [J] Build vessel")));
	}
	RefreshConstruction();
}

void AExpeditionShipyard::OpenBasinTest()
{
	OpenEncounterTest(ExpeditionEncounterMap(EExpeditionTerrain::Basin));
}

void AExpeditionShipyard::OpenRidgeTest()
{
	OpenEncounterTest(ExpeditionEncounterMap(EExpeditionTerrain::Ridge));
}

void AExpeditionShipyard::OpenEncounterTest(FName Map)
{
	if (!bDeparted || !IsValid(Clock) || Clock->IsRunClockStopped() || !IsValid(RunCheckpoint))
	{
		return;
	}
	if (!RunCheckpoint->SaveLogistics())
	{
		Readout->SetText(FText::FromString(TEXT("Encounter test unavailable: checkpoint could not be saved")));
		return;
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition encounter test opening %s"), *Map.ToString());
	UGameplayStatics::OpenLevel(this, Map, true, TEXT("ExpeditionTestReturn"));
}

void AExpeditionShipyard::DepartFromInput()
{
	if (!TryDepart() && !bDeparted && IsValid(EmbarkedRoster))
	{
		Readout->SetText(FText::FromString(TEXT("Departure could not be saved | [O] Retry")));
	}
}

void AExpeditionShipyard::EmbarkFromInput()
{
	if (!TryEmbarkHangarRoster() && HasCompletedVessel() && !LoadedSupplies.IsEmpty() && !IsValid(EmbarkedRoster))
	{
		Readout->SetText(FText::FromString(TEXT("No saved five-unit hangar roster | [Y] Retry")));
	}
}

void AExpeditionShipyard::LoadCargoFromInput()
{
	if (!TryLoadCargo() && HasCompletedVessel() && LoadedSupplies.IsEmpty())
	{
		Readout->SetText(FText::FromString(TEXT("Cargo unavailable | Check stock and press H")));
	}
}

void AExpeditionShipyard::StartFromInput()
{
	if (!TryStartConstruction() && CompletionTick == INDEX_NONE)
	{
		Readout->SetText(FText::FromString(TEXT("Vessel unavailable | Check materials")));
	}
}
