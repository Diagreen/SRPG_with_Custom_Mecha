#include "Outpost/ExpeditionShipyard.h"
#include "EngineUtils.h"
#include "Outpost/BaseRaidReadout.h"

#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/HangarSortie.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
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
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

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
				InputComponent->BindKey(EKeys::F6, IE_Pressed, this, &AExpeditionShipyard::ToggleTerrainPreview);
				InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &AExpeditionShipyard::OpenBasinTest);
				InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &AExpeditionShipyard::OpenRidgeTest);
				InputComponent->BindKey(EKeys::F9, IE_Pressed, this, &AExpeditionShipyard::EstablishSettlementTest);
				InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AExpeditionShipyard::OpenSettlementTest);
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
	CloseTerrainPreview();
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
	for (const auto& Entry : Settlements)
	{
		const UHangarRosterSave* Garrison = Cast<UHangarRosterSave>(UGameplayStatics::LoadGameFromMemory(Entry.Value.Garrison));
		if (!Garrison)
		{
			return false;
		}
		for (const FHangarSavedMember& Settled : Garrison->Members)
		{
			if (Roster->Members.ContainsByPredicate([&Settled](const FHangarSavedMember& Candidate)
			{
				return Candidate.Pilot == Settled.Pilot;
			}))
			{
				return false;
			}
		}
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

bool AExpeditionShipyard::IsSettlementSite(FName SiteId)
{
	for (const FExpeditionSite& Site : GetExpeditionTestSites())
	{
		if (Site.Id == SiteId && Site.Kind == EExpeditionSiteKind::Settlement)
		{
			return true;
		}
	}
	return false;
}

bool AExpeditionShipyard::TryEstablishSettlement(FName SiteId)
{
	if (!bDeparted || !HasCompletedVessel() || Clock->IsRunClockStopped() || !IsValid(RunCheckpoint)
		|| !IsValid(EmbarkedRoster) || !IsSettlementSite(SiteId) || Settlements.Contains(SiteId))
	{
		return false;
	}

	FExpeditionSettlement Settlement;
	if (!UGameplayStatics::SaveGameToMemory(EmbarkedRoster, Settlement.Garrison))
	{
		return false;
	}

	const int64 PreviousCompletion = CompletionTick;
	const int32 GarrisonSize = EmbarkedRoster->Members.Num();
	UHangarRosterSave* PreviousRoster = EmbarkedRoster.Get();
	Settlement.Supplies = MoveTemp(LoadedSupplies);
	Settlement.ConstructionCargo = MoveTemp(LoadedSettlementCargo);
	Settlements.Add(SiteId, MoveTemp(Settlement));
	RestoreConstruction(INDEX_NONE, {}, {}, nullptr, false);
	if (!RunCheckpoint->SaveLogistics())
	{
		FExpeditionSettlement Previous;
		Settlements.RemoveAndCopyValue(SiteId, Previous);
		RestoreConstruction(PreviousCompletion, Previous.Supplies, Previous.ConstructionCargo, PreviousRoster, true);
		return false;
	}

	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition settlement established site=%s garrison=%d"), *SiteId.ToString(), GarrisonSize);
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
		? TEXT("Vessel departed | [F6] Survey | [F7] Basin | [F8] Ridge | [F9] Settlement") : TEXT("Vessel departed");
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
	CloseTerrainPreview();
	TerrainPreviewBrush.SetResourceObject(nullptr);
	TerrainPreviewTexture = nullptr;
	CompletionTick = SavedCompletionTick;
	LoadedSupplies = SavedSupplies;
	LoadedSettlementCargo = SavedSettlementCargo;
	EmbarkedRoster = SavedRoster;
	bDeparted = bSavedDeparted;
	DisplayedRemaining = INDEX_NONE;
	if (CompletionTick == INDEX_NONE)
	{
		Readout->SetText(FText::FromString(FString::Printf(
			TEXT("Expedition shipyard | Settlements %d | [J] Build vessel"), Settlements.Num())));
	}
	RefreshConstruction();
}

void AExpeditionShipyard::ToggleTerrainPreview()
{
	if (TerrainPreview)
	{
		CloseTerrainPreview();
		return;
	}

	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	FGuid ActiveRunId;
	if (!Viewport || !URunSessionSave::TryLoadActiveId(RunSessionProfile, ActiveRunId))
	{
		return;
	}
	const FGuid RunId = URunSessionSave::GetCheckpointRunId(RunSessionProfile, ActiveRunId);
	const uint32 Seed = RunId.A ^ RunId.B ^ RunId.C ^ RunId.D;
	constexpr int32 Size = 160;
	constexpr int32 Gap = 4;
	constexpr int32 Width = Size * 3 + Gap * 2;
	if (!TerrainPreviewTexture)
	{
		const FExpeditionTerrain Field(static_cast<int32>(Seed));
		TArray<FColor> Pixels;
		Pixels.Init(FColor(18, 24, 29), Width * Size);
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				const FExpeditionTerrainSample Sample = Field.Sample(FVector2D(X, Y) / (Size - 1.0));
				const int32 Index = Y * Width + X;
				Pixels[Index] = FMath::Lerp(FLinearColor(0.05f, 0.09f, 0.15f), FLinearColor(0.93f, 0.84f, 0.65f),
					Sample.Elevation).ToFColorSRGB();
				Pixels[Index + Size + Gap] = Sample.Terrain == EExpeditionTerrain::Ridge
					? FColor(192, 132, 69) : FColor(45, 99, 117);
				Pixels[Index + (Size + Gap) * 2] = FMath::Lerp(FLinearColor(0.03f, 0.07f, 0.11f),
					FLinearColor(0.21f, 0.82f, 0.60f), Sample.Resources).ToFColorSRGB();
			}
		}
		for (const FExpeditionSite& Site : GetExpeditionTestSites())
		{
			const bool bEncounter = Site.Kind == EExpeditionSiteKind::Encounter;
			if (bEncounter && !ClearedEncounterSites.Contains(Site.Id))
			{
				continue;
			}
			const FIntPoint Center(FMath::RoundToInt(Site.Position.X * (Size - 1)),
				FMath::RoundToInt(Site.Position.Y * (Size - 1)));
			const bool bSettled = Settlements.Contains(Site.Id);
			const FColor Marker = bEncounter ? FColor(255, 221, 129)
				: Site.Kind == EExpeditionSiteKind::MainBase ? FColor::White
				: bSettled ? FColor(105, 242, 153) : FColor(235, 180, 255);
			constexpr int32 Radius = 4;
			for (int32 Y = FMath::Max(0, Center.Y - Radius); Y <= FMath::Min(Size - 1, Center.Y + Radius); ++Y)
			{
				for (int32 X = FMath::Max(0, Center.X - Radius); X <= FMath::Min(Size - 1, Center.X + Radius); ++X)
				{
					const int32 Dx = FMath::Abs(Center.X - X);
					const int32 Dy = FMath::Abs(Center.Y - Y);
					if (bEncounter ? Dx == Dy : Dx + Dy <= Radius)
					{
						Pixels[Y * Width + Size + Gap + X] = Marker;
					}
				}
			}
		}
		TerrainPreviewTexture = UTexture2D::CreateTransient(Width, Size, PF_B8G8R8A8, NAME_None,
			TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor)));
		if (!TerrainPreviewTexture)
		{
			return;
		}
		TerrainPreviewTexture->UpdateResource();
		TerrainPreviewBrush.SetResourceObject(TerrainPreviewTexture);
		TerrainPreviewBrush.SetImageSize(FVector2D(Width * 2.0, Size * 2.0));
		TerrainPreviewBrush.DrawAs = ESlateBrushDrawType::Image;
	}

	TWeakObjectPtr<ABaseRaidReadout> RaidReadout;
	for (TActorIterator<ABaseRaidReadout> Actor(GetWorld()); Actor; ++Actor)
	{
		if (Actor->UsesClock(Clock))
		{
			RaidReadout = *Actor;
			break;
		}
	}
	TSharedRef<SConstraintCanvas> SiteActions = SNew(SConstraintCanvas);
	const TWeakObjectPtr<AExpeditionShipyard> Shipyard(this);
	for (const FExpeditionSite& Site : GetExpeditionTestSites())
	{
		const FName SiteId = Site.Id;
		const bool bWestSettlement = SiteId == TEXT("WestSettlement");
		const bool bEncounter = Site.Kind == EExpeditionSiteKind::Encounter;
		if (!bWestSettlement && (!bEncounter || ClearedEncounterSites.Contains(SiteId)))
		{
			continue;
		}
		const bool bBasin = SiteId == TEXT("CentralEncounter");
		const EExpeditionTerrain Terrain = bBasin ? EExpeditionTerrain::Basin : EExpeditionTerrain::Ridge;
		const TCHAR* Label = bWestSettlement
			? (Settlements.Contains(SiteId) ? TEXT("Visit west") : TEXT("Settle west"))
			: (bBasin ? TEXT("Basin") : TEXT("Ridge"));
		const float X = (Size + Gap + Site.Position.X * (Size - 1)) / Width;
		const float Y = Site.Position.Y * (Size - 1) / Size;
		SiteActions->AddSlot()
			.Anchors(FAnchors(X, Y))
			.Alignment(FVector2D(0.5, bWestSettlement ? 1.4 : 0.5))
			.AutoSize(true)
			[
				SNew(SButton)
				.Text(FText::FromString(Label))
				.IsEnabled_Lambda([Shipyard, SiteId, bWestSettlement]()
				{
					const AExpeditionShipyard* Yard = Shipyard.Get();
					return Yard && IsValid(Yard->RunCheckpoint) && ((bWestSettlement && Yard->Settlements.Contains(SiteId))
						|| (Yard->bDeparted && IsValid(Yard->Clock) && !Yard->Clock->IsRunClockStopped()));
				})
				.OnClicked_Lambda([Shipyard, SiteId, bWestSettlement, Terrain]()
				{
					if (AExpeditionShipyard* Yard = Shipyard.Get())
					{
						if (!bWestSettlement)
						{
							Yard->OpenEncounterTest(SiteId, ExpeditionEncounterMap(Terrain));
						}
						else if (Yard->Settlements.Contains(SiteId))
						{
							Yard->OpenSettlementTest();
						}
						else if (Yard->TryEstablishSettlement(SiteId))
						{
							Yard->ToggleTerrainPreview();
						}
					}
					return FReply::Handled();
				})
			];
	}
	TerrainPreview = SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Visibility(EVisibility::SelfHitTestInvisible)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.Padding(16.0f)
			.BorderBackgroundColor(FLinearColor(0.015f, 0.025f, 0.035f, 1.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(STextBlock)
					.Text(FText::FromString(FString::Printf(TEXT("Planet survey | Seed %08X | Outposts %d | Cleared %d | F6 close"),
						Seed, Settlements.Num(), ClearedEncounterSites.Num())))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()[SNew(STextBlock).Text(FText::FromString(TEXT("Elevation")))]
					+ SHorizontalBox::Slot()[SNew(STextBlock).Text(FText::FromString(TEXT("Terrain | Blue basin / amber ridge")))]
					+ SHorizontalBox::Slot()[SNew(STextBlock).Text(FText::FromString(TEXT("Resource density")))]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SImage).Image(&TerrainPreviewBrush)
					]
					+ SOverlay::Slot()
					[
						SiteActions
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("White: main base | Lilac: candidate | Green: outpost | Amber X: cleared encounter")))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
				[
					SNew(STextBlock)
					.Visibility(RaidReadout.IsValid() ? EVisibility::Visible : EVisibility::Collapsed)
					.Text_Lambda([RaidReadout]()
					{
						const ABaseRaidReadout* Schedule = RaidReadout.Get();
						return Schedule ? FText::FromString(Schedule->GetScheduleText()) : FText::GetEmpty();
					})
				]
			]
		];
	Viewport->AddViewportWidgetContent(TerrainPreview.ToSharedRef(), 20);
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && !Player->bShowMouseCursor)
	{
		bTerrainPreviewOwnsCursor = true;
		Player->SetShowMouseCursor(true);
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		Player->SetInputMode(InputMode);
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition terrain preview seed=%08X settlements=%d"), Seed, Settlements.Num());
}

void AExpeditionShipyard::CloseTerrainPreview()
{
	if (TerrainPreview)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(TerrainPreview.ToSharedRef());
		}
		TerrainPreview.Reset();
		if (bTerrainPreviewOwnsCursor)
		{
			if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
			{
				Player->SetShowMouseCursor(false);
				Player->SetInputMode(FInputModeGameOnly());
			}
			bTerrainPreviewOwnsCursor = false;
		}
	}
}

void AExpeditionShipyard::OpenBasinTest()
{
	OpenEncounterTest(TEXT("CentralEncounter"), ExpeditionEncounterMap(EExpeditionTerrain::Basin));
}

void AExpeditionShipyard::OpenRidgeTest()
{
	OpenEncounterTest(TEXT("NorthEncounter"), ExpeditionEncounterMap(EExpeditionTerrain::Ridge));
}

void AExpeditionShipyard::EstablishSettlementTest()
{
	if (IsEncounterTestShipyard(*this))
	{
		TryEstablishSettlement(TEXT("WestSettlement"));
	}
}

void AExpeditionShipyard::OpenSettlementTest()
{
	if (Settlements.Contains(TEXT("WestSettlement")) && IsValid(RunCheckpoint) && RunCheckpoint->SaveLogistics())
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionSettlement"),
			true, TEXT("SettlementSite=WestSettlement"));
	}
}

void AExpeditionShipyard::OpenEncounterTest(FName SiteId, FName Map)
{
	if (!bDeparted || !IsValid(Clock) || Clock->IsRunClockStopped() || !IsValid(RunCheckpoint))
	{
		return;
	}
	if (ClearedEncounterSites.Contains(SiteId))
	{
		Readout->SetText(FText::FromString(FString::Printf(TEXT("Encounter cleared: %s"), *SiteId.ToString())));
		return;
	}
	if (!RunCheckpoint->SaveLogistics())
	{
		Readout->SetText(FText::FromString(TEXT("Encounter test unavailable: checkpoint could not be saved")));
		return;
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition encounter test opening %s"), *Map.ToString());
	UGameplayStatics::OpenLevel(this, Map, true, FString::Printf(TEXT("ExpeditionTestReturn?ExpeditionSite=%s"), *SiteId.ToString()));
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
