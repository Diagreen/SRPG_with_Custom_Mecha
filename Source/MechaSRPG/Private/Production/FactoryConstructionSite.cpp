#include "Production/FactoryConstructionSite.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Production/FactoryConstructionPlan.h"
#include "Production/FactoryStation.h"
#include "Production/ProductionRecipe.h"
#include "Production/ResourceInventoryComponent.h"

AFactoryConstructionSite::AFactoryConstructionSite()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SiteRoot")));
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SiteReadout"));
	Readout->SetupAttachment(RootComponent);
	Readout->SetRelativeLocation(FVector(55, 0, 125));
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18);
}

void AFactoryConstructionSite::BeginPlay()
{
	Super::BeginPlay();
	UpdateReadout(TEXT("Ready to build"));
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent && BuildKey.IsValid())
		{
			InputComponent->BindKey(BuildKey, IE_Pressed, this, &AFactoryConstructionSite::BuildFromInput);
		}
	}
}

bool AFactoryConstructionSite::TryConstructStation()
{
	return TryBuildStation(true);
}

bool AFactoryConstructionSite::RestoreBuiltStation()
{
	return TryBuildStation(false);
}

bool AFactoryConstructionSite::TryBuildStation(bool bChargeMaterials)
{
	if (IsValid(BuiltStation) || bConstructionInProgress)
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = IsValid(StockSource) ? StockSource->GetProductionInventory() : nullptr;
	if (!Inventory || !IsValid(Plan) || !IsValid(Plan->Recipe) || Plan->Cost.IsEmpty())
	{
		UpdateReadout(TEXT("Construction unavailable"));
		return false;
	}
	if (bChargeMaterials && !Inventory->CanExchange(Plan->Cost, {}))
	{
		UpdateReadout(TEXT("Not enough materials"));
		return false;
	}

	TGuardValue<bool> Constructing(bConstructionInProgress, true);
	const FTransform Placement = GetActorTransform();
	AFactoryStation* Station = GetWorld()->SpawnActorDeferred<AFactoryStation>(AFactoryStation::StaticClass(), Placement,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
	if (!Station)
	{
		UpdateReadout(TEXT("Construction site blocked"));
		return false;
	}
	if (bChargeMaterials && !Inventory->TryExchange(Plan->Cost, {}))
	{
		Station->Destroy();
		UpdateReadout(TEXT("Not enough materials"));
		return false;
	}

	Station->ConfigureDuringSpawn(Plan->Recipe, StockSource, StationToggleKey, Plan->bRepeatProduction);
	Station->FinishSpawning(Placement);
	if (!IsValid(Station) || Station->IsActorBeingDestroyed())
	{
		if (bChargeMaterials)
		{
			Inventory->TryExchange({}, Plan->Cost);
		}
		UpdateReadout(TEXT("Construction site blocked"));
		return false;
	}

	BuiltStation = Station;
	Readout->SetVisibility(false);
	return true;
}

void AFactoryConstructionSite::BuildFromInput()
{
	TryConstructStation();
}

void AFactoryConstructionSite::UpdateReadout(const TCHAR* Status)
{
	FString Text = FString::Printf(TEXT("%s\n%s"), Plan ? *Plan->DisplayName.ToString() : TEXT("Construction"), Status);
	if (BuildKey.IsValid())
	{
		Text += FString::Printf(TEXT("  |  [%s] Build"), *BuildKey.GetDisplayName().ToString());
	}
	if (Plan)
	{
		TArray<FName> Resources;
		Plan->Cost.GetKeys(Resources);
		Resources.Sort(FNameLexicalLess());
		for (FName Resource : Resources)
		{
			Text += FString::Printf(TEXT("\n%s: %d"), *Resource.ToString(), Plan->Cost.FindRef(Resource));
		}
	}
	Readout->SetVisibility(true);
	Readout->SetText(FText::FromString(Text));
}
