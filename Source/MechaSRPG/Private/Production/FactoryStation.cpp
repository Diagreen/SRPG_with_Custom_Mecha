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
	UpdateReadout(TEXT("Idle"));
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AFactoryStation::ToggleProduction);
		}
	}
}

void AFactoryStation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CycleTimer);
	Super::EndPlay(EndPlayReason);
}

bool AFactoryStation::IsProducing() const
{
	return GetWorldTimerManager().IsTimerActive(CycleTimer);
}

bool AFactoryStation::TryStartProduction()
{
	return !IsProducing() && QueueCycle();
}

void AFactoryStation::StopProduction()
{
	GetWorldTimerManager().ClearTimer(CycleTimer);
	UpdateReadout(TEXT("Stopped"));
}

bool AFactoryStation::QueueCycle()
{
	if (!IsValid(Recipe) || Recipe->Inputs.IsEmpty() || Recipe->Outputs.IsEmpty()
		|| !FMath::IsFinite(Recipe->CycleSeconds) || Recipe->CycleSeconds < 0.05f)
	{
		UpdateReadout(TEXT("No valid recipe"));
		return false;
	}
	if (!Inventory->CanExchange(Recipe->Inputs, Recipe->Outputs))
	{
		UpdateReadout(TEXT("Cannot produce with current stock"));
		return false;
	}
	GetWorldTimerManager().SetTimer(CycleTimer, this, &AFactoryStation::CompleteCycle, Recipe->CycleSeconds, false);
	UpdateReadout(TEXT("Producing"));
	return true;
}

void AFactoryStation::CompleteCycle()
{
	if (!IsValid(Recipe) || !Inventory->TryExchange(Recipe->Inputs, Recipe->Outputs))
	{
		UpdateReadout(TEXT("Production stopped: stock changed"));
		return;
	}
	if (bRepeatProduction)
	{
		QueueCycle();
	}
	else
	{
		UpdateReadout(TEXT("Cycle complete"));
	}
}

void AFactoryStation::ToggleProduction()
{
	if (IsProducing())
	{
		StopProduction();
	}
	else
	{
		TryStartProduction();
	}
}

void AFactoryStation::UpdateReadout(const TCHAR* Status)
{
	FString Text = FString::Printf(TEXT("%s\n%s  |  [E] Start / Stop"),
		Recipe ? *Recipe->DisplayName.ToString() : TEXT("Factory"), Status);
	if (Recipe)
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
			Text += FString::Printf(TEXT("\n%s: %d"), *Resource.ToString(), Inventory->GetStock(Resource));
		}
	}
	Readout->SetText(FText::FromString(Text));
}
