#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseWorkforceTest, "MechaSRPG.Base.Workforce.ArrivalsAndAllocation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseWorkforceTest::RunTest(const FString& Parameters)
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
	const FStructProperty* Rules = FindFProperty<FStructProperty>(ABaseConstructionCoordinator::StaticClass(), TEXT("WorkforceRules"));
	if (!TestNotNull(TEXT("Base"), Base) || !TestNotNull(TEXT("Workforce setting"), Enabled)
		|| !TestNotNull(TEXT("Workforce rules"), Rules))
	{
		return false;
	}
	Enabled->SetPropertyValue_InContainer(Base, true);
	auto& Settings = *Rules->ContainerPtrToValuePtr<FBaseWorkforceRules>(Base);
	Settings.StartingManagers = 2;
	Settings.HousingCapacity = 4;
	Settings.PilotResidents = 1;
	Settings.ResearchPercent = 50;
	Settings.ArrivalIntervalTicks = 2;
	World->GetTimerManager().Tick(0.0f);
	Base->DispatchBeginPlay();

	uint64 SimulatedFrame = GFrameCounter + 1;
	const auto AdvanceTick = [World, &SimulatedFrame]
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, SimulatedFrame++);
		World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds + 0.01f);
	};
	TestEqual(TEXT("Initial management roster"), Base->GetManagerCount(), 2);
	TestEqual(TEXT("Research has one worker"), Base->GetAssignedResearchWorkers(), 1);
	AdvanceTick();
	TestEqual(TEXT("Nobody arrives before the scheduled tick"), Base->GetManagerCount(), 2);
	AdvanceTick();
	TestEqual(TEXT("One manager arrives"), Base->GetManagerCount(), 3);
	TestEqual(TEXT("Whole-worker remainder goes to construction"), Base->GetAssignedConstructionWorkers(), 2);
	AdvanceTick();
	AdvanceTick();
	TestEqual(TEXT("Pilot occupies the last housing slot"), Base->GetManagerCount(), 3);

	Base->SetResearchAllocation(100);
	TestEqual(TEXT("Slider sends all managers to research"), Base->GetAssignedResearchWorkers(), 3);
	TestEqual(TEXT("No managers are assigned twice"), Base->GetAssignedConstructionWorkers(), 0);
	UBaseConstructionSave* Save = NewObject<UBaseConstructionSave>();
	TestTrue(TEXT("Workforce saved"), Base->CaptureConstruction(*Save));
	Base->SetResearchAllocation(0);
	TestEqual(TEXT("Zero percent sends all to construction"), Base->GetAssignedConstructionWorkers(), 3);
	TestTrue(TEXT("Workforce restored"), Base->RestoreConstruction(*Save));
	TestEqual(TEXT("Restored research allocation"), Base->GetAssignedResearchWorkers(), 3);
	return true;
}
#endif
