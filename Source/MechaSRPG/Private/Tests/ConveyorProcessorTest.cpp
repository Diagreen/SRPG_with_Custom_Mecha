#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Production/ConveyorProcessor.h"
#include "Production/FactoryStation.h"
#include "Production/ProductionRecipe.h"
#include "Production/ResourceInventoryComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConveyorProcessorTest, "MechaSRPG.Logistics.AutomaticRecipeAndReturns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FConveyorProcessorTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Processor test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	World->InitializeActorsForPlay(FURL());
	AConveyorProcessor* Processor = World->SpawnActor<AConveyorProcessor>();
	AFactoryStation* Warehouse = World->SpawnActor<AFactoryStation>(FVector(300, 0, 0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Automatic processor"), Processor) || !TestNotNull(TEXT("Return warehouse"), Warehouse))
	{
		return false;
	}

	const FName Ore(TEXT("Ore"));
	const FName Alloy(TEXT("Alloy"));
	UProductionRecipe* Original = NewObject<UProductionRecipe>();
	Original->Inputs = {{Ore, 2}};
	Original->Outputs = {{Alloy, 1}};
	UProductionRecipe* Alternate = NewObject<UProductionRecipe>();
	Alternate->Inputs = {{Ore, 1}};
	Alternate->Outputs = {{Alloy, 1}};
	UProductionRecipe* Invalid = NewObject<UProductionRecipe>();
	Invalid->Outputs = {{NAME_None, 1}};

	FArrayProperty* RecipesProperty = FindFProperty<FArrayProperty>(AConveyorProcessor::StaticClass(), TEXT("Recipes"));
	FObjectProperty* ReturnProperty = FindFProperty<FObjectProperty>(AConveyorProcessor::StaticClass(), TEXT("ReturnWarehouse"));
	FIntProperty* Capacity = FindFProperty<FIntProperty>(UResourceInventoryComponent::StaticClass(), TEXT("MaximumUnits"));
	if (!TestNotNull(TEXT("Recipe authoring property"), RecipesProperty)
		|| !TestNotNull(TEXT("Return warehouse authoring property"), ReturnProperty)
		|| !TestNotNull(TEXT("Capacity authoring property"), Capacity))
	{
		return false;
	}
	*RecipesProperty->ContainerPtrToValuePtr<TArray<TObjectPtr<UProductionRecipe>>>(Processor) = {Invalid, Original, Alternate};
	ReturnProperty->SetObjectPropertyValue_InContainer(Processor, Warehouse);

	UResourceInventoryComponent* Input = Processor->GetInputInventory();
	UResourceInventoryComponent* Output = Processor->GetOutputInventory();
	UResourceInventoryComponent* Stock = Warehouse->GetProductionInventory();
	Capacity->SetPropertyValue_InContainer(Output, 1);
	Capacity->SetPropertyValue_InContainer(Stock, 4);
	World->GetTimerManager().Tick(0.0f);
	Processor->DispatchBeginPlay();
	TestTrue(TEXT("A recommendation does not activate production"), Processor->GetCurrentRecipe() == nullptr);
	Input->TryExchange({}, {{Ore, 6}});
	TestFalse(TEXT("Malformed recipes cannot be selected"), Processor->TrySelectRecipe(Invalid));
	TestTrue(TEXT("A player can confirm the initial recipe"), Processor->TrySelectRecipe(Original));
	TestEqual(TEXT("Initial selection keeps material already at the input"), Input->GetStock(Ore), 6);
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(2.01f);
	}
	TestEqual(TEXT("Automatic operation produces without worker allocation or input keys"), Output->GetStock(Alloy), 1);
	TestEqual(TEXT("A full output leaves the next batch of input intact"), Input->GetStock(Ore), 4);

	TestFalse(TEXT("A warehouse that cannot fit both buffers blocks the change"), Processor->TrySelectRecipe(Alternate));
	TestTrue(TEXT("Rejected change preserves the old recipe"), Processor->GetCurrentRecipe() == Original);
	TestEqual(TEXT("Rejected change keeps all input"), Input->GetStock(Ore), 4);
	TestEqual(TEXT("Rejected change keeps the finished product"), Output->GetStock(Alloy), 1);
	TestEqual(TEXT("Rejected change leaves the warehouse unchanged"), Stock->GetStock(Ore), 0);

	Capacity->SetPropertyValue_InContainer(Stock, 5);
	bool bObserverSawCommit = false;
	const FDelegateHandle Observed = Stock->OnStockChanged.AddLambda([&]
	{
		bObserverSawCommit = Input->GetStock(Ore) == 0 && Output->GetStock(Alloy) == 0
			&& Processor->GetCurrentRecipe() == Alternate;
	});
	TestTrue(TEXT("Making sufficient room allows the recipe switch"), Processor->TrySelectRecipe(Alternate));
	Stock->OnStockChanged.Remove(Observed);
	TestTrue(TEXT("Observers see the new recipe and both drained buffers"), bObserverSawCommit);
	TestEqual(TEXT("The warehouse received remaining ore"), Stock->GetStock(Ore), 4);
	TestEqual(TEXT("The warehouse received finished alloy"), Stock->GetStock(Alloy), 1);
	return true;
}

#endif
