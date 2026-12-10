#include "Outpost/OutpostCheckpoint.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Outpost/OutpostSurveyDock.h"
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
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]
	{
		if (!SaveSlot.IsEmpty() && UGameplayStatics::DoesSaveGameExist(SaveSlot, 0) && !RestoreCheckpoint())
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not restore outpost checkpoint %s"), *SaveSlot);
		}
	}));
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::F5, IE_Pressed, this, &AOutpostCheckpoint::SaveFromInput);
		}
	}
}

bool AOutpostCheckpoint::TrySaveCheckpoint()
{
	if (SaveSlot.IsEmpty() || !IsValid(StockSource) || !IsValid(ExtractorSite) || !IsValid(SurveyDock)
		|| SurveyDock->IsSurveying() || SurveyDock->HasPendingSurveyCargo())
	{
		return false;
	}
	const UResourceInventoryComponent* Inventory = StockSource->GetProductionInventory();
	if (!Inventory)
	{
		return false;
	}
	UOutpostCheckpointSave* Save = NewObject<UOutpostCheckpointSave>();
	Save->Stock = Inventory->GetStockSnapshot();
	Save->bExtractorBuilt = IsValid(ExtractorSite->GetBuiltStation());
	Save->bVesselBuilt = SurveyDock->HasBuiltVessel();
	Save->bRegionSurveyed = SurveyDock->HasSurveyedRegion();
	Save->bRegionDeveloped = SurveyDock->HasDevelopedRegion();
	return UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
}

bool AOutpostCheckpoint::RestoreCheckpoint()
{
	if (!IsValid(StockSource) || !IsValid(ExtractorSite) || !IsValid(SurveyDock))
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = StockSource->GetProductionInventory();
	const UOutpostCheckpointSave* Save = Cast<UOutpostCheckpointSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!Inventory || !Save || !SurveyDock->CanRestoreProgress(Save->bVesselBuilt, Save->bRegionSurveyed, Save->bRegionDeveloped))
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
	if (Save->bExtractorBuilt && !ExtractorSite->RestoreBuiltStation())
	{
		return false;
	}
	SurveyDock->RestoreProgress(Save->bVesselBuilt, Save->bRegionSurveyed, Save->bRegionDeveloped);
	return Inventory->RestoreStock(Save->Stock);
}

void AOutpostCheckpoint::SaveFromInput()
{
	const bool bSaved = TrySaveCheckpoint();
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, bSaved ? FColor::Green : FColor::Yellow,
			bSaved ? TEXT("Outpost checkpoint saved") : TEXT("Outpost checkpoint unavailable. Finish any survey delivery and try again."));
	}
}
