#if WITH_DEV_AUTOMATION_TESTS

#include "Outpost/BaseFacilityState.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseFacilityStateTest, "MechaSRPG.Base.FacilityWorkAndPower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseFacilityStateTest::RunTest(const FString& Parameters)
{
	FBaseFacilityState Generator;
	FBaseFacilityState Consumer;
	Generator.Advance(2, 3);
	Consumer.Advance(1, 1);
	TestEqual(TEXT("Worker allocation advances progress"), Generator.WorkerTicks, 2);
	Generator.Advance(0, 3);
	TestEqual(TEXT("No workers leaves progress unchanged"), Generator.WorkerTicks, 2);

	FBasePowerBalance Shortfall;
	Shortfall.IncludeCompletedFacility(Generator, 3, 5, 0);
	Shortfall.IncludeCompletedFacility(Consumer, 1, 0, 5);
	TestEqual(TEXT("Incomplete generator adds no supply"), Shortfall.Generation, int64{0});
	TestEqual(TEXT("Completed consumer adds demand"), Shortfall.Demand, int64{5});
	TestTrue(TEXT("Power shortage stops the completed consumer"),
		Consumer.Evaluate(1, 5, Shortfall.HasSufficientPower()) == EBaseFacilityOperation::OfflineInsufficientPower);
	TestTrue(TEXT("Construction status takes priority"),
		Generator.Evaluate(3, 0, Shortfall.HasSufficientPower()) == EBaseFacilityOperation::UnderConstruction);

	Generator.Advance(9, 3);
	TestEqual(TEXT("Work never exceeds required worker ticks"), Generator.WorkerTicks, 3);
	FBasePowerBalance Restored;
	Restored.IncludeCompletedFacility(Generator, 3, 5, 0);
	Restored.IncludeCompletedFacility(Consumer, 1, 0, 5);
	TestEqual(TEXT("Completed generator adds supply"), Restored.Generation, int64{5});
	TestTrue(TEXT("A balanced grid restores operation"),
		Consumer.Evaluate(1, 5, Restored.HasSufficientPower()) == EBaseFacilityOperation::Operating);
	return true;
}

#endif
