#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/RunOutcome.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunOutcomeTest, "MechaSRPG.Run.Outcome",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunOutcomeTest::RunTest(const FString& Parameters)
{
	constexpr int64 Day = ABaseConstructionCoordinator::TicksPerDay;
	const FName Alloy(TEXT("Alloy"));
	const FName Crystal(TEXT("Crystal"));
	const TMap<FName, int32> Stock{{Alloy, 7}, {Crystal, 4}};
	const TMap<FName, int32> Points{{Alloy, 2}, {Crystal, 5}};
	FRunOutcome Result;
	TestFalse(TEXT("The run is active one tick before the deadline"),
		FRunOutcome::TryResolve(100 * Day - 1, false, Stock, Points, Result));
	TestTrue(TEXT("The 100-day deadline returns the full stock"),
		FRunOutcome::TryResolve(100 * Day, false, Stock, Points, Result));
	TestTrue(TEXT("The scheduled return is recorded"), Result.End == ERunEnd::ScheduledReturn);
	TestEqual(TEXT("All recovered stock contributes its configured points"), Result.Score, int64(34));
	TestTrue(TEXT("Core loss resolves before the deadline"),
		FRunOutcome::TryResolve(50 * Day + 1, true, Stock, Points, Result));
	TestTrue(TEXT("Core loss is recorded"), Result.End == ERunEnd::CoreLost);
	TestEqual(TEXT("Fractional resources are rounded down per type"), Result.Recovered.FindRef(Alloy), 3);
	TestEqual(TEXT("Fifty completed days recover half the stock"), Result.Score, int64(16));
	TestTrue(TEXT("A late core loss still resolves"),
		FRunOutcome::TryResolve(99 * Day, true, Stock, Points, Result));
	TestEqual(TEXT("Defeat recovery is capped at 80 percent"), Result.Score, int64(25));
	TestFalse(TEXT("Missing points for recovered stock prevents resolution"),
		FRunOutcome::TryResolve(100 * Day, false, Stock, {{Alloy, 2}}, Result));
	TestEqual(TEXT("A failed resolution preserves the supplied result"), Result.Score, int64(25));
	return true;
}
#endif
