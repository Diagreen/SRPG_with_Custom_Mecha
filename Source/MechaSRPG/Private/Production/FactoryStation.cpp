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
		if (InputComponent && IsValid(AlternateRecipe))
		{
			InputComponent->BindKey(EKeys::I, IE_Pressed, this, &AFactoryStation::ToggleRecipeFromInput);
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
	const UProductionRecipe* ActiveRecipe = GetActiveRecipe();
	if (!IsValid(ActiveRecipe) || ActiveRecipe->Outputs.IsEmpty()
		|| !FMath::IsFinite(ActiveRecipe->CycleSeconds) || ActiveRecipe->CycleSeconds < 0.05f)
	{
		bProductionEnabled = false;
		UpdateReadout(TEXT("No valid recipe"));
		return;
	}
	const UResourceInventoryComponent* Source = GetProductionInventory();
	if (!Source || !Source->CanExchange(ActiveRecipe->Inputs, ActiveRecipe->Outputs))
	{
		bProductionEnabled = Source && bRepeatProduction && bResumeWhenStockAvailable;
		UpdateReadout(bProductionEnabled ? TEXT("Waiting for stock") : TEXT("Cannot produce with current stock"));
		return;
	}
	GetWorldTimerManager().SetTimer(CycleTimer, this, &AFactoryStation::CompleteCycle, ActiveRecipe->CycleSeconds, false);
	UpdateReadout(TEXT("Producing"));
}

void AFactoryStation::CompleteCycle()
{
	TGuardValue<bool> Completing(bCompletingCycle, true);
	const UProductionRecipe* ActiveRecipe = GetActiveRecipe();
	UResourceInventoryComponent* Source = GetProductionInventory();
	if (!IsValid(ActiveRecipe) || !Source || !Source->TryExchange(ActiveRecipe->Inputs, ActiveRecipe->Outputs))
	{
		bProductionEnabled = Source && IsValid(ActiveRecipe) && bRepeatProduction && bResumeWhenStockAvailable;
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

const UProductionRecipe* AFactoryStation::GetActiveRecipe() const
{
	return bUsingAlternateRecipe ? AlternateRecipe.Get() : Recipe.Get();
}

bool AFactoryStation::TrySelectAlternateRecipe(bool bUseAlternate)
{
	if (bProductionEnabled || bCompletingCycle || !IsValid(bUseAlternate ? AlternateRecipe.Get() : Recipe.Get()))
	{
		return false;
	}
	bUsingAlternateRecipe = bUseAlternate;
	UpdateReadout(TEXT("Recipe ready"));
	return true;
}

void AFactoryStation::ToggleRecipeFromInput()
{
	if (!TrySelectAlternateRecipe(!bUsingAlternateRecipe) && bProductionEnabled)
	{
		UpdateReadout(TEXT("Stop production to change recipe"));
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
	const UProductionRecipe* ActiveRecipe = GetActiveRecipe();
	FString Text = FString::Printf(TEXT("%s\n%s"),
		ActiveRecipe ? *ActiveRecipe->DisplayName.ToString() : TEXT("Factory"), *ProductionStatus);
	if (ToggleKey.IsValid())
	{
		Text += FString::Printf(TEXT("  |  [%s] Start / Stop"), *ToggleKey.GetDisplayName().ToString());
	}
	if (IsValid(AlternateRecipe))
	{
		Text += TEXT("\n[I] Change recipe");
	}
	const UResourceInventoryComponent* Source = GetProductionInventory();
	if (ActiveRecipe && Source)
	{
		TSet<FName> Resources;
		for (const TPair<FName, int32>& Entry : ActiveRecipe->Inputs)
		{
			Resources.Add(Entry.Key);
		}
		for (const TPair<FName, int32>& Entry : ActiveRecipe->Outputs)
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
