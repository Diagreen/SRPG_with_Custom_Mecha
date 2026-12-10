#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "Outpost/BaseSurvival.h"
#include "Production/ResourceInventoryComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseSurvivalTest, "MechaSRPG.Survival.CoreMeals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseSurvivalTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ABaseConstructionCoordinator* Base = World->SpawnActor<ABaseConstructionCoordinator>();
	const FBoolProperty* Enabled = FindFProperty<FBoolProperty>(ABaseConstructionCoordinator::StaticClass(), TEXT("bEnableWorkforce"));
	const FStructProperty* Workforce = FindFProperty<FStructProperty>(ABaseConstructionCoordinator::StaticClass(), TEXT("WorkforceRules"));
	const FObjectPropertyBase* MealOwner = FindFProperty<FObjectPropertyBase>(ABaseConstructionCoordinator::StaticClass(), TEXT("MealStockOwner"));
	if (!TestNotNull(TEXT("Base"), Base) || !TestNotNull(TEXT("Workforce switch"), Enabled)
		|| !TestNotNull(TEXT("Workforce rules"), Workforce) || !TestNotNull(TEXT("Meal provider"), MealOwner))
	{
		return false;
	}
	AActor* Core = World->SpawnActor<AActor>();
	UResourceInventoryComponent* Stock = NewObject<UResourceInventoryComponent>(Core);
	Core->AddInstanceComponent(Stock);
	Stock->RegisterComponent();
	const FName Food(TEXT("Food"));
	const FName Water(TEXT("Water"));
	Stock->RestoreStock({{Food, 2}, {Water, 2}});
	Enabled->SetPropertyValue_InContainer(Base, true);
	Workforce->ContainerPtrToValuePtr<FBaseWorkforceRules>(Base)->StartingManagers = 2;
	MealOwner->SetObjectPropertyValue_InContainer(Base, Core);
	World->GetTimerManager().Tick(0.0f);
	Base->DispatchBeginPlay();

	uint64 SimulatedFrame = GFrameCounter + 1;
	const auto RunTicks = [&](int32 Count)
	{
		while (Count-- > 0)
		{
			TGuardValue<uint64> NextFrame(GFrameCounter, SimulatedFrame++);
			World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds + 0.01f);
		}
	};
	RunTicks(29);
	TestEqual(TEXT("Food is reserved until mealtime"), Stock->GetStock(Food), 2);
	RunTicks(1);
	TestEqual(TEXT("Meal pays for food"), Stock->GetStock(Food), 0);
	TestEqual(TEXT("Meal pays for water"), Stock->GetStock(Water), 0);
	Stock->RestoreStock({{Food, 2}});
	RunTicks(60);
	TestEqual(TEXT("Water shortage leaves food intact"), Stock->GetStock(Food), 2);
	UBaseConstructionSave* Save = NewObject<UBaseConstructionSave>();
	TestTrue(TEXT("Capture survival state"), Base->CaptureConstruction(*Save));
	TestEqual(TEXT("Missed meal raises hunger"), Save->Survival.Hunger, 25);
	TestEqual(TEXT("Missed meal lowers morale"), Save->Survival.Morale, 90);
	TestTrue(TEXT("Work multiplier decreases"), Save->Survival.GetWorkMultiplier({}) < 1.0f);
	RunTicks(180);
	TestEqual(TEXT("Maximum hunger returns managers to the fleet"), Base->GetManagerCount(), 0);
	TestTrue(TEXT("Restore survival checkpoint"), Base->RestoreConstruction(*Save));
	TestEqual(TEXT("Managers restored"), Base->GetManagerCount(), 2);

	FBaseSurvivalState Severe;
	Severe.Hunger = 100;
	Severe.Morale = 0;
	FBaseSurvivalRules Rules;
	Rules.MinimumWorkMultiplier = 0.7f;
	TestEqual(TEXT("Combined penalty respects cap"), Severe.GetWorkMultiplier(Rules), 0.7f);
	return true;
}
#endif
