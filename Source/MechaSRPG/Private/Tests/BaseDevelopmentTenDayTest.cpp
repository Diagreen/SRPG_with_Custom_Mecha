#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "Outpost/PlanetResearchSubsystem.h"
#include "Production/ResourceInventoryComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseDevelopmentTenDayTest, "MechaSRPG.Base.Development.TenDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseDevelopmentTenDayTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ABaseConstructionCoordinator* Base = World->SpawnActor<ABaseConstructionCoordinator>();
	UPlanetResearchSubsystem* Research = World->GetSubsystem<UPlanetResearchSubsystem>();
	if (!TestNotNull(TEXT("Base"), Base) || !TestNotNull(TEXT("Planet research"), Research))
	{
		return false;
	}
	const UClass* BaseClass = Base->GetClass();
	const FBoolProperty* Enabled = FindFProperty<FBoolProperty>(BaseClass, TEXT("bEnableWorkforce"));
	const FStructProperty* Rules = FindFProperty<FStructProperty>(BaseClass, TEXT("WorkforceRules"));
	const FArrayProperty* Tiers = FindFProperty<FArrayProperty>(BaseClass, TEXT("UpgradeLevels"));
	const FObjectPropertyBase* MealOwner = FindFProperty<FObjectPropertyBase>(BaseClass, TEXT("MealStockOwner"));
	if (!TestNotNull(TEXT("Workforce enabled property"), Enabled) || !TestNotNull(TEXT("Workforce rules"), Rules)
		|| !TestNotNull(TEXT("Upgrade tiers"), Tiers) || !TestNotNull(TEXT("Meal provider"), MealOwner))
	{
		return false;
	}

	const FName Alloy(TEXT("Alloy"));
	const FName Food(TEXT("Food"));
	const FName Water(TEXT("Water"));
	const int32 Day = ABaseConstructionCoordinator::TicksPerDay;
	Enabled->SetPropertyValue_InContainer(Base, true);
	auto& Workforce = *Rules->ContainerPtrToValuePtr<FBaseWorkforceRules>(Base);
	Workforce.StartingManagers = 2;
	Workforce.PilotResidents = 1;
	Workforce.HousingCapacity = 5;
	Workforce.ArrivalIntervalTicks = Day;
	Workforce.ResearchPercent = 50;

	FPlanetResearchProject Project;
	Project.ResearchId = TEXT("ImprovedPower");
	Project.MaterialCost.Add(Alloy, 2);
	Project.RequiredWorkerTicks = 4;
	auto& Levels = *Tiers->ContainerPtrToValuePtr<TArray<FBaseUpgradeLevel>>(Base);
	Levels.SetNum(2);
	Levels[1].InfrastructureGradeCap = 2;
	Levels[1].MaterialCost.Add(Alloy, 2);
	Levels[1].UnlockedResearch.Add(Project.ResearchId);

	AActor* Core = World->SpawnActor<AActor>();
	UResourceInventoryComponent* Meals = NewObject<UResourceInventoryComponent>(Core);
	Core->AddInstanceComponent(Meals);
	Meals->RegisterComponent();
	TestTrue(TEXT("Stock forty meals"), Meals->RestoreStock({{Food, 40}, {Water, 40}}));
	MealOwner->SetObjectPropertyValue_InContainer(Base, Core);
	UResourceInventoryComponent* Warehouse = NewObject<UResourceInventoryComponent>(Base);
	TestTrue(TEXT("Stock four alloy"), Warehouse->RestoreStock({{Alloy, 4}}));

	World->GetTimerManager().Tick(0.0f);
	Base->DispatchBeginPlay();
	TestTrue(TEXT("Set 20× speed"), Base->SetClockRate(20));
	uint64 SimulatedFrame = GFrameCounter + 1;
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, SimulatedFrame++);
		World->GetTimerManager().Tick(0.0f);
	}
	const auto RunTicks = [&](int32 Count)
	{
		for (int32 Tick = 0; Tick < Count; ++Tick)
		{
			TGuardValue<uint64> NextFrame(GFrameCounter, SimulatedFrame++);
			World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds / 20 + 0.0001f);
		}
	};

	RunTicks(Day);
	TestEqual(TEXT("First day elapsed"), Base->GetElapsedTicks(), int64(Day));
	TestEqual(TEXT("Day one arrival"), Base->GetManagerCount(), 3);
	TestTrue(TEXT("Warehouse materials raise the base to level two"), Base->TryUpgrade(Warehouse));
	TestTrue(TEXT("Level two makes its research executable"), Research->TryStart(Project, *Base, Warehouse));
	TestEqual(TEXT("Upgrade and research consume all four alloy"), Warehouse->GetStock(Alloy), 0);
	RunTicks(3);
	TestFalse(TEXT("Three worker ticks are insufficient"), Research->IsCompleted(Project.ResearchId));
	RunTicks(1);
	TestTrue(TEXT("Fourth worker tick completes research"), Research->IsCompleted(Project.ResearchId));
	RunTicks(9 * Day - 4);

	TestEqual(TEXT("Exactly ten days on the shared clock"), Base->GetElapsedTicks(), int64(10 * Day));
	TestEqual(TEXT("Four managers and a pilot fill housing"), Base->GetManagerCount(), 4);
	TestEqual(TEXT("Ten meals consumed 37 food"), Meals->GetStock(Food), 3);
	TestEqual(TEXT("Ten meals consumed 37 water"), Meals->GetStock(Water), 3);
	UBaseConstructionSave* Save = NewObject<UBaseConstructionSave>();
	TestTrue(TEXT("Capture the ten-day base"), Base->CaptureConstruction(*Save));
	TestEqual(TEXT("Ten-day save records the upgrade"), Save->BaseLevel, 2);
	TestEqual(TEXT("Regular meals kept hunger at zero"), Save->Survival.Hunger, 0);
	TestEqual(TEXT("Regular meals kept morale at maximum"), Save->Survival.Morale, 100);
	return true;
}
#endif
