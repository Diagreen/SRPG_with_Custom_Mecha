#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/M1EncounterRules.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FM1EncounterRulesTest, "MechaSRPG.Combat.Encounter.Outcome",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FM1EncounterRulesTest::RunTest(const FString& Parameters)
{
	using namespace M1EncounterRules;
	TestEqual(TEXT("Five enemies use the minimum"), TurnLimit(5), 5);
	TestEqual(TEXT("Eleven enemies round up"), TurnLimit(11), 6);
	TestEqual(TEXT("Max roster"), TurnLimit(30), 15);
	TestTrue(TEXT("Both factions remain before the deadline"),
		Evaluate(true, true, false) == EM1EncounterResult::Ongoing);
	TestTrue(TEXT("Last enemy defeated on the final turn wins"),
		Evaluate(true, false, true) == EM1EncounterResult::Victory);
	TestTrue(TEXT("No allies remain on the final turn"),
		Evaluate(false, true, true) == EM1EncounterResult::Defeat);
	TestTrue(TEXT("Both factions survive the final turn and allies retreat"),
		Evaluate(true, true, true) == EM1EncounterResult::Retreat);
	TestTrue(TEXT("Holding through the defense goal wins"),
		Evaluate(true, true, true, true) == EM1EncounterResult::Victory);
	TestTrue(TEXT("Losing the garrison on the defense goal is a defeat"),
		Evaluate(false, true, true, true) == EM1EncounterResult::Defeat);
	return true;
}

#endif
