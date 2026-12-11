#include "Outpost/OutpostCheckpoint.h"
#include "Misc/PackageName.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Combat/CombatTurnTraining.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Outpost/OutpostSurveyDock.h"
#include "Outpost/SurveyRegion.h"
#include "Outpost/OutpostSortie.h"
#include "Outpost/RunSessionSave.h"
#include "Outpost/RunCheckpointSave.h"
#include "Production/FactoryConstructionSite.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"

AOutpostCheckpoint::AOutpostCheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AOutpostCheckpoint::BeginPlay()
{
	Super::BeginPlay();
	SaveSlot = URunSessionSave::ResolveSlot(SaveSlot, RunSessionProfile, ActiveRunId);
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (UOutpostSortie* Sortie = Instance->GetSubsystem<UOutpostSortie>())
		{
			Sortie->CompleteReturn(SaveSlot);
		}
	}
	if (IsValid(SurveyDock))
	{
		SurveyDock->OnRegionChanged.AddUObject(this, &AOutpostCheckpoint::RefreshSortieDestination);
	}
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]
	{
		const bool bHasSave = URunCheckpointSave::HasSection(SaveSlot, ActiveRunId);
		const bool bCanSave = !bHasSave || RestoreCheckpoint();
		if (!bCanSave)
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not restore outpost checkpoint %s"), *SaveSlot);
		}
		RefreshSortieDestination();
		bCheckpointReady = bCanSave;
	}));
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::F5, IE_Pressed, this, &AOutpostCheckpoint::SaveFromInput);
			if (!SquadLevel.IsNull() && !ReturnLevel.IsNull())
			{
				InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AOutpostCheckpoint::LaunchSquadFromInput);
				InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AOutpostCheckpoint::CollectSortieRewardsFromInput);
			}
		}
	}
}

bool AOutpostCheckpoint::IsRegionalSortieSelected() const
{
	return IsValid(SurveyDock) && !RegionalSortieRegion.IsNull() && !RegionalSquadLevel.IsNull()
		&& SurveyDock->HasDevelopedRegion() && SurveyDock->GetSelectedRegionPath() == RegionalSortieRegion.ToSoftObjectPath();
}

void AOutpostCheckpoint::RefreshSortieDestination()
{
	if (IsValid(Training) && !SquadLevel.IsNull() && !ReturnLevel.IsNull())
	{
		const USurveyRegion* Region = IsRegionalSortieSelected() ? RegionalSortieRegion.Get() : nullptr;
		Training->SetSquadDestination(Region ? Region->DisplayName : FText::FromString(TEXT("Standard squad battle")));
	}
}

bool AOutpostCheckpoint::TryLaunchSquadSortie()
{
	const UAssemblyDefinition* Assembly = IsValid(Training) ? Training->GetDeployableAssembly() : nullptr;
	UGameInstance* Instance = GetGameInstance();
	UOutpostSortie* Sortie = Instance ? Instance->GetSubsystem<UOutpostSortie>() : nullptr;
	const TSoftObjectPtr<UWorld>& Destination = IsRegionalSortieSelected() ? RegionalSquadLevel : SquadLevel;
	if (!Assembly || !Sortie || Sortie->IsActive()
		|| !FPackageName::DoesPackageExist(UWorld::RemovePIEPrefix(Destination.ToSoftObjectPath().GetLongPackageName()))
		|| !FPackageName::DoesPackageExist(UWorld::RemovePIEPrefix(ReturnLevel.ToSoftObjectPath().GetLongPackageName()))
		|| !TrySaveCheckpoint() || !Sortie->BeginSortie(SaveSlot, ActiveRunId, ReturnLevel, *Assembly, Training->GetSortiePilot(),
			Training->GetSortieOpponentCommands()))
	{
		return false;
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Destination);
	return true;
}

void AOutpostCheckpoint::LaunchSquadFromInput()
{
	if (!TryLaunchSquadSortie() && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, FColor::Yellow, TEXT("Squad sortie unavailable. Prepare a valid loadout and try again."));
	}
}

bool AOutpostCheckpoint::TryCollectSortieRewards()
{
	UResourceInventoryComponent* Inventory = IsValid(StockSource) ? StockSource->GetProductionInventory() : nullptr;
	if (!bCheckpointReady || !Inventory || PendingSortieRewards.IsEmpty())
	{
		return false;
	}

	TMap<FName, int32> Stock = Inventory->GetStockSnapshot();
	TMap<FName, int64> Remaining = PendingSortieRewards;
	for (auto Reward = Remaining.CreateIterator(); Reward; ++Reward)
	{
		const int32 Available = Stock.FindRef(Reward.Key());
		const int32 Delivered = static_cast<int32>(FMath::Min<int64>(Reward.Value(), MAX_int32 - Available));
		if (Delivered > 0)
		{
			Stock.Add(Reward.Key(), Available + Delivered);
			Reward.Value() -= Delivered;
		}
		if (Reward.Value() == 0)
		{
			Reward.RemoveCurrent();
		}
	}
	if (Remaining.OrderIndependentCompareEqual(PendingSortieRewards) || !SaveCheckpointStock(Stock, Remaining))
	{
		return false;
	}
	PendingSortieRewards = MoveTemp(Remaining);
	return Inventory->RestoreStock(Stock);
}

void AOutpostCheckpoint::CollectSortieRewardsFromInput()
{
	const bool bCollected = TryCollectSortieRewards();
	if (GEngine)
	{
		const TCHAR* Message = bCollected
			? (PendingSortieRewards.IsEmpty() ? TEXT("Sortie rewards collected") : TEXT("Sortie rewards partially collected"))
			: (PendingSortieRewards.IsEmpty() ? TEXT("No pending sortie rewards") : TEXT("Cannot collect pending sortie rewards. Check stock and save availability."));
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 4.0f, bCollected ? FColor::Green : FColor::Yellow, Message);
	}
}

bool AOutpostCheckpoint::TrySaveCheckpoint()
{
	const UResourceInventoryComponent* Inventory = IsValid(StockSource) ? StockSource->GetProductionInventory() : nullptr;
	return Inventory && SaveCheckpointStock(Inventory->GetStockSnapshot(), PendingSortieRewards);
}

bool AOutpostCheckpoint::SaveCheckpointStock(const TMap<FName, int32>& Stock, const TMap<FName, int64>& PendingRewards)
{
	if (!bCheckpointReady || SaveSlot.IsEmpty() || !IsValid(StockSource) || !IsValid(ExtractorSite) || !IsValid(SurveyDock))
	{
		return false;
	}
	UOutpostCheckpointSave* Save = NewObject<UOutpostCheckpointSave>();
	if (!SurveyDock->CaptureCargoProgress(Save->PendingSurveyCargo, Save->SurveySecondsRemaining))
	{
		return false;
	}
	Save->Stock = Stock;
	Save->PendingSortieRewards = PendingRewards;
	Save->bExtractorBuilt = IsValid(ExtractorSite->GetBuiltStation());
	Save->bAlternateSmeltingRecipe = StockSource->IsUsingAlternateRecipe();
	Save->bVesselBuilt = SurveyDock->HasBuiltVessel();
	Save->bRegionSurveyed = SurveyDock->HasSurveyedRegion();
	Save->bRegionDeveloped = SurveyDock->HasDevelopedRegion();
	Save->SelectedSurveyRegion = SurveyDock->GetSelectedRegionPath();
	Save->SurveyedRegions = SurveyDock->GetSurveyedRegions();
	Save->DevelopedRegions = SurveyDock->GetDevelopedRegions();
	if (IsValid(Training))
	{
		Save->bAlternateOpponentTactics = Training->GetSortieOpponentCommands() != nullptr;
		Save->SquadVictories = Training->GetSquadVictories();
		UAssemblyLoadoutSave* Loadout = NewObject<UAssemblyLoadoutSave>();
		if (!Training->CaptureTrainingLoadout(*Loadout) || !UGameplayStatics::SaveGameToMemory(Loadout, Save->LoadoutData))
		{
			return false;
		}
	}
	return URunCheckpointSave::SaveSection(Save, SaveSlot, ActiveRunId);
}

bool AOutpostCheckpoint::RestoreCheckpoint()
{
	if (!IsValid(StockSource) || !IsValid(ExtractorSite) || !IsValid(SurveyDock))
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = StockSource->GetProductionInventory();
	const UOutpostCheckpointSave* Save = Cast<UOutpostCheckpointSave>(URunCheckpointSave::LoadSection(SaveSlot, ActiveRunId));
	if (!Inventory || !Save || !SurveyDock->CanRestoreRegions(Save->SelectedSurveyRegion, Save->SurveyedRegions,
		Save->DevelopedRegions, Save->bVesselBuilt)
		|| !SurveyDock->CanRestoreProgress(Save->bVesselBuilt, Save->bRegionSurveyed, Save->bRegionDeveloped,
			Save->PendingSurveyCargo, Save->SurveySecondsRemaining, Save->SelectedSurveyRegion))
	{
		return false;
	}
	for (const TPair<FName, int32>& Entry : Save->Stock)
	{
		if (Entry.Key.IsNone() || Entry.Value <= 0)
		{
			return false;
		}
	}
	for (const TPair<FName, int64>& Reward : Save->PendingSortieRewards)
	{
		if (Reward.Key.IsNone() || Reward.Value <= 0)
		{
			return false;
		}
	}
	if (Save->bExtractorBuilt && !ExtractorSite->RestoreBuiltStation())
	{
		return false;
	}
	SurveyDock->RestoreRegions(Save->SelectedSurveyRegion, Save->SurveyedRegions, Save->DevelopedRegions);
	SurveyDock->RestoreProgress(Save->bVesselBuilt, Save->bRegionSurveyed, Save->bRegionDeveloped,
		Save->PendingSurveyCargo, Save->SurveySecondsRemaining);
	if (!Inventory->RestoreStock(Save->Stock))
	{
		return false;
	}
	PendingSortieRewards = Save->PendingSortieRewards;
	if (!PendingSortieRewards.IsEmpty() && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 8.0f, FColor::Yellow, TEXT("[V] Collect pending sortie rewards when stock has room"));
	}
	if (Save->bAlternateSmeltingRecipe && !StockSource->TrySelectAlternateRecipe(true))
	{
		UE_LOG(LogTemp, Warning, TEXT("Outpost checkpoint %s restored with default smelting recipe"), *SaveSlot);
	}
	if (IsValid(Training))
	{
		Training->RestoreSortieOpponentTactics(Save->bAlternateOpponentTactics);
		Training->RestoreSquadVictories(Save->SquadVictories);
	}
	if (IsValid(Training) && !Save->LoadoutData.IsEmpty())
	{
		const UAssemblyLoadoutSave* Loadout = Cast<UAssemblyLoadoutSave>(UGameplayStatics::LoadGameFromMemory(Save->LoadoutData));
		if (!Loadout || !Training->TryRestoreTrainingLoadout(*Loadout))
		{
			UE_LOG(LogTemp, Warning, TEXT("Outpost checkpoint %s restored with default loadout"), *SaveSlot);
		}
	}
	return true;
}

void AOutpostCheckpoint::SaveFromInput()
{
	const bool bSaved = TrySaveCheckpoint();
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, bSaved ? FColor::Green : FColor::Yellow,
			bSaved ? TEXT("Outpost checkpoint saved") : TEXT("Outpost checkpoint unavailable. Select a valid loadout and try again."));
	}
}
