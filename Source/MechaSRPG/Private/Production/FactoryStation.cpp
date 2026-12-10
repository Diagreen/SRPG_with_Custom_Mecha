#include "Production/FactoryStation.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Production/ProductionRecipe.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AFactoryStation::AFactoryStation()
{
	PrimaryActorTick.bCanEverTick = false;
	Inventory = CreateDefaultSubobject<UResourceInventoryComponent>(TEXT("Inventory"));
	StationMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StationMesh"));
	SetRootComponent(StationMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StationShape(TEXT("/Engine/BasicShapes/Cube.Cube"));
	StationMesh->SetStaticMesh(StationShape.Object);

	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Readout"));
	Readout->SetupAttachment(StationMesh);
	Readout->SetRelativeLocation(FVector(55, 0, 125));
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18);
}

void AFactoryStation::BeginPlay()
{
	Super::BeginPlay();
	ObservedInventory = GetProductionInventory();
	if (UResourceInventoryComponent* Source = ObservedInventory.Get())
	{
		Source->OnStockChanged.AddUObject(this, &AFactoryStation::HandleStockChanged);
	}
	UpdateReadout(TEXT("Idle"));
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent && ToggleKey.IsValid())
		{
			InputComponent->BindKey(ToggleKey, IE_Pressed, this, &AFactoryStation::ToggleProduction);
		}
	}
}

void AFactoryStation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CycleTimer);
	if (UResourceInventoryComponent* Source = ObservedInventory.Get())
	{
		Source->OnStockChanged.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

UResourceInventoryComponent* AFactoryStation::GetProductionInventory() const
{
	if (!StockSource)
	{
		return Inventory.Get();
	}
	return IsValid(StockSource) && StockSource->GetWorld() == GetWorld() ? StockSource->Inventory.Get() : nullptr;
}

void AFactoryStation::ConfigureDuringSpawn(UProductionRecipe* InRecipe, AFactoryStation* InStockSource, FKey InToggleKey, bool bRepeat)
{
	check(!HasActorBegunPlay());
	Recipe = InRecipe;
	StockSource = InStockSource;
	ToggleKey = InToggleKey;
	bRepeatProduction = bRepeat;
}

bool AFactoryStation::IsProducing() const
{
	return GetWorldTimerManager().IsTimerActive(CycleTimer);
}

bool AFactoryStation::TryStartProduction()
{
	if (bProductionEnabled || bCompletingCycle)
	{
		return false;
	}
	bProductionEnabled = true;
	QueueCycle();
	return bProductionEnabled;
}

void AFactoryStation::StopProduction()
{
	bProductionEnabled = false;
	GetWorldTimerManager().ClearTimer(CycleTimer);
	UpdateReadout(TEXT("Stopped"));
}

void AFactoryStation::QueueCycle()
{
	if (!IsValid(Recipe) || Recipe->Outputs.IsEmpty()
		|| !FMath::IsFinite(Recipe->CycleSeconds) || Recipe->CycleSeconds < 0.05f)
	{
		bProductionEnabled = false;
		UpdateReadout(TEXT("No valid recipe"));
		return;
	}
	const UResourceInventoryComponent* Source = GetProductionInventory();
	if (!Source || !Source->CanExchange(Recipe->Inputs, Recipe->Outputs))
	{
		bProductionEnabled = Source && bRepeatProduction && bResumeWhenStockAvailable;
		UpdateReadout(bProductionEnabled ? TEXT("Waiting for stock") : TEXT("Cannot produce with current stock"));
		return;
	}
	GetWorldTimerManager().SetTimer(CycleTimer, this, &AFactoryStation::CompleteCycle, Recipe->CycleSeconds, false);
	UpdateReadout(TEXT("Producing"));
}

void AFactoryStation::CompleteCycle()
{
	TGuardValue<bool> Completing(bCompletingCycle, true);
	UResourceInventoryComponent* Source = GetProductionInventory();
	if (!IsValid(Recipe) || !Source || !Source->TryExchange(Recipe->Inputs, Recipe->Outputs))
	{
		bProductionEnabled = Source && IsValid(Recipe) && bRepeatProduction && bResumeWhenStockAvailable;
		UpdateReadout(bProductionEnabled ? TEXT("Waiting for stock") : TEXT("Production stopped: stock changed"));
		return;
	}
	if (!bProductionEnabled)
	{
		return;
	}
	if (bRepeatProduction)
	{
		QueueCycle();
	}
	else
	{
		bProductionEnabled = false;
		UpdateReadout(TEXT("Cycle complete"));
	}
}

void AFactoryStation::ToggleProduction()
{
	if (bProductionEnabled)
	{
		StopProduction();
	}
	else
	{
		TryStartProduction();
	}
}

void AFactoryStation::HandleStockChanged()
{
	if (bProductionEnabled && bRepeatProduction && bResumeWhenStockAvailable && !bCompletingCycle && !IsProducing())
	{
		QueueCycle();
		return;
	}
	RefreshReadout();
}

void AFactoryStation::UpdateReadout(const TCHAR* Status)
{
	ProductionStatus = Status;
	RefreshReadout();
}

void AFactoryStation::RefreshReadout()
{
	FString Text = FString::Printf(TEXT("%s\n%s"),
		Recipe ? *Recipe->DisplayName.ToString() : TEXT("Factory"), *ProductionStatus);
	if (ToggleKey.IsValid())
	{
		Text += FString::Printf(TEXT("  |  [%s] Start / Stop"), *ToggleKey.GetDisplayName().ToString());
	}
	const UResourceInventoryComponent* Source = GetProductionInventory();
	if (Recipe && Source)
	{
		TSet<FName> Resources;
		for (const TPair<FName, int32>& Entry : Recipe->Inputs)
		{
			Resources.Add(Entry.Key);
		}
		for (const TPair<FName, int32>& Entry : Recipe->Outputs)
		{
			Resources.Add(Entry.Key);
		}
		TArray<FName> SortedResources = Resources.Array();
		SortedResources.Sort(FNameLexicalLess());
		for (const FName Resource : SortedResources)
		{
			Text += FString::Printf(TEXT("\n%s: %d"), *Resource.ToString(), Source->GetStock(Resource));
		}
	}
	Readout->SetText(FText::FromString(Text));
}
