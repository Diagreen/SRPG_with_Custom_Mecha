#include "Production/ConveyorProcessor.h"

#include "Algo/AllOf.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MechaSRPG.h"
#include "Production/FactoryStation.h"
#include "Production/ProductionRecipe.h"
#include "Production/ResourceInventoryComponent.h"

namespace
{
	const TMap<FName, int32> NoStock;
	const FColor WaitingColor(255, 197, 92);
	const FColor RejectedColor(255, 100, 95);

	bool IsUsableRecipe(const UProductionRecipe* Recipe)
	{
		const auto IsStockAmount = [](const TPair<FName, int32>& Stock)
		{
			return !Stock.Key.IsNone() && Stock.Value > 0;
		};
		return IsValid(Recipe) && !Recipe->Outputs.IsEmpty() && FMath::IsFinite(Recipe->CycleSeconds)
			&& Recipe->CycleSeconds >= 0.05f && Algo::AllOf(Recipe->Inputs, IsStockAmount)
			&& Algo::AllOf(Recipe->Outputs, IsStockAmount);
	}
}

AConveyorProcessor::AConveyorProcessor()
{
	Input = CreateDefaultSubobject<UResourceInventoryComponent>(TEXT("InputInventory"));
	Output = CreateDefaultSubobject<UResourceInventoryComponent>(TEXT("OutputInventory"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProcessorMesh"));
	SetRootComponent(Mesh);
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ProcessorReadout"));
	Readout->SetupAttachment(Mesh);
	Readout->SetRelativeLocation(FVector(0, 0, 120));
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18);
}

void AConveyorProcessor::BeginPlay()
{
	Super::BeginPlay();
	if (IsUsableRecipe(InitialRecipe) && Recipes.Contains(InitialRecipe))
	{
		CurrentRecipe = InitialRecipe;
	}
	for (UProductionRecipe* Recipe : Recipes)
	{
		if (CurrentRecipe)
		{
			break;
		}
		if (!IsUsableRecipe(Recipe))
		{
			continue;
		}
		if (!RecommendedRecipe)
		{
			RecommendedRecipe = Recipe;
		}
		if (Input->CanExchange(Recipe->Inputs, NoStock))
		{
			RecommendedRecipe = Recipe;
			break;
		}
	}
	StartCycleTimer();
	ShowStatus(CurrentRecipe ? TEXT("Ready") : TEXT("Awaiting recipe selection"));
	if (RecommendedRecipe || Recipes.Num() > 1)
	{
		if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
		{
			EnableInput(Player);
			if (InputComponent)
			{
				InputComponent->BindKey(EKeys::I, IE_Pressed, this, &AConveyorProcessor::CycleRecipeFromInput);
			}
		}
	}
}

void AConveyorProcessor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CycleTimer);
	Super::EndPlay(EndPlayReason);
}

void AConveyorProcessor::StartCycleTimer(float FirstDelay)
{
	if (CurrentRecipe)
	{
		GetWorldTimerManager().SetTimer(CycleTimer, this, &AConveyorProcessor::RunCycle,
			CurrentRecipe->CycleSeconds, true, FirstDelay);
	}
}

void AConveyorProcessor::RunCycle()
{
	if (!CurrentRecipe || bChangingStock)
	{
		return;
	}
	TGuardValue<bool> Changing(bChangingStock, true);
	if (!Input->CanExchange(CurrentRecipe->Inputs, NoStock))
	{
		ShowStatus(TEXT("Waiting for input"), WaitingColor);
		return;
	}
	const FResourceInventoryExchange Work[] = {
		{Input, CurrentRecipe->Inputs, NoStock},
		{Output, NoStock, CurrentRecipe->Outputs}
	};
	if (!UResourceInventoryComponent::TryApplyExchanges(Work))
	{
		ShowStatus(TEXT("Output buffer full"), WaitingColor);
		return;
	}
	ShowStatus(TEXT("Produced"));
}

UResourceInventoryComponent* AConveyorProcessor::FindReturnInventory() const
{
	if (!IsValid(ReturnWarehouse))
	{
		return nullptr;
	}
	if (AFactoryStation* Station = Cast<AFactoryStation>(ReturnWarehouse))
	{
		return Station->GetProductionInventory();
	}
	return ReturnWarehouse->FindComponentByClass<UResourceInventoryComponent>();
}

bool AConveyorProcessor::TrySelectRecipe(UProductionRecipe* Recipe)
{
	if (bChangingStock || !IsUsableRecipe(Recipe) || !Recipes.Contains(Recipe))
	{
		return false;
	}
	if (CurrentRecipe == Recipe)
	{
		SelectionFeedback.Reset();
		return true;
	}
	TGuardValue<bool> Changing(bChangingStock, true);
	const TMap<FName, int32>& Materials = Input->GetStockSnapshot();
	const TMap<FName, int32>& Products = Output->GetStockSnapshot();
	TMap<FName, int32> Returned;
	if (CurrentRecipe)
	{
		Returned = Materials;
		for (const TPair<FName, int32>& Product : Products)
		{
			int32& Available = Returned.FindOrAdd(Product.Key);
			if (Product.Value > MAX_int32 - Available)
			{
				SelectionFeedback = TEXT("Return stock exceeds warehouse capacity");
				ShowStatus(TEXT("Recipe unchanged"), RejectedColor);
				return false;
			}
			Available += Product.Value;
		}
	}

	if (!Returned.IsEmpty())
	{
		UResourceInventoryComponent* Warehouse = FindReturnInventory();
		const FResourceInventoryExchange Exchanges[] = {
			{Input, Materials, NoStock},
			{Output, Products, NoStock},
			{Warehouse, NoStock, Returned}
		};
		UProductionRecipe* PreviousRecipe = CurrentRecipe;
		CurrentRecipe = Recipe;
		if (!UResourceInventoryComponent::TryApplyExchanges(Exchanges))
		{
			CurrentRecipe = PreviousRecipe;
			SelectionFeedback = Warehouse ? TEXT("Warehouse full") : TEXT("Return warehouse unavailable");
			ShowStatus(TEXT("Recipe unchanged"), RejectedColor);
			UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor processor recipe unchanged: %s"), *SelectionFeedback);
			return false;
		}
	}
	CurrentRecipe = Recipe;
	SelectionFeedback.Reset();
	StartCycleTimer();
	ShowStatus(TEXT("Recipe changed"));
	UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor processor recipe=%s returnedTypes=%d"),
		*Recipe->GetName(), Returned.Num());
	return true;
}

void AConveyorProcessor::CycleRecipeFromInput()
{
	if (!CurrentRecipe)
	{
		TrySelectRecipe(RecommendedRecipe);
		return;
	}
	const int32 Current = Recipes.IndexOfByKey(CurrentRecipe);
	for (int32 Offset = 1; Offset < Recipes.Num(); ++Offset)
	{
		UProductionRecipe* Next = Recipes[(Current + Offset) % Recipes.Num()];
		if (IsUsableRecipe(Next))
		{
			TrySelectRecipe(Next);
			return;
		}
	}
}

void AConveyorProcessor::ShowStatus(const TCHAR* Status, FColor Color)
{
	const FString Name = CurrentRecipe ? CurrentRecipe->DisplayName.ToString() : TEXT("Processor");
	FString Text = FString::Printf(TEXT("%s | %s"), *Name, Status);
	if (!CurrentRecipe && RecommendedRecipe)
	{
		Text += FString::Printf(TEXT("\n[I] Select %s"), *RecommendedRecipe->DisplayName.ToString());
	}
	else if (Recipes.Num() > 1 && CurrentRecipe)
	{
		Text += TEXT("\n[I] Switch recipe");
	}
	if (!SelectionFeedback.IsEmpty())
	{
		Text += TEXT("\nLast recipe change: ") + SelectionFeedback;
	}
	Readout->SetTextRenderColor(Color);
	if (Readout->Text.ToString() != Text)
	{
		Readout->SetText(FText::FromString(Text));
		if (Color == WaitingColor)
		{
			UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor processor diagnostic: %s"), Status);
		}
	}
}
