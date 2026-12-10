#if WITH_DEV_AUTOMATION_TESTS
#include "Combat/FactionTurnState.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFactionTurnSequenceTest, "MechaSRPG.Combat.FactionTurn.Sequence",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFactionTurnSequenceTest::RunTest(const FString& Parameters)
{
	FFactionTurnState Turns;
	TestFalse(TEXT("Idle battle cannot complete a phase"), Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, 0));
	TestTrue(TEXT("M1 battle starts"), Turns.Start());
	TestEqual(TEXT("First turn starts at one"), Turns.GetTurnNumber(), 1);
	TestTrue(TEXT("Allies command first"), Turns.GetPhase() == EFactionTurnPhase::AllyCommand);
	TestFalse(TEXT("Start cannot reset an active turn"), Turns.Start(true));
	TestFalse(TEXT("An incorrect phase cannot advance combat"), Turns.TryCompletePhase(EFactionTurnPhase::AllyAutomatic, 1));
	TestTrue(TEXT("Ally commands lead to ally automatic actions"), Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, 1));
	TestTrue(TEXT("Ally automatic phase is active"), Turns.GetPhase() == EFactionTurnPhase::AllyAutomatic);
	TestTrue(TEXT("Ally automation completes"), Turns.TryCompletePhase(EFactionTurnPhase::AllyAutomatic, 1));
	TestTrue(TEXT("M1 skips enemy command"), Turns.GetPhase() == EFactionTurnPhase::EnemyAutomatic);
	TestEqual(TEXT("The turn is still one before enemy automation ends"), Turns.GetTurnNumber(), 1);
	TestTrue(TEXT("Enemy automation completes the turn"), Turns.TryCompletePhase(EFactionTurnPhase::EnemyAutomatic, 1));
	TestTrue(TEXT("The next turn starts with ally commands"), Turns.GetPhase() == EFactionTurnPhase::AllyCommand);
	TestEqual(TEXT("Exactly one turn elapsed"), Turns.GetTurnNumber(), 2);
	TestFalse(TEXT("Late completion from turn one cannot advance turn two"), Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, 1));

	Turns.Stop();
	TestTrue(TEXT("Stopping returns to the idle phase"), Turns.GetPhase() == EFactionTurnPhase::Inactive);
	TestEqual(TEXT("Stopping clears the active turn number"), Turns.GetTurnNumber(), 0);
	TestTrue(TEXT("A future battle may opt into the enemy command phase"), Turns.Start(true));
	TestTrue(TEXT("Ally commands complete"), Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, 1));
	TestTrue(TEXT("Ally automation completes"), Turns.TryCompletePhase(EFactionTurnPhase::AllyAutomatic, 1));
	TestTrue(TEXT("Optional enemy command follows ally automation"), Turns.GetPhase() == EFactionTurnPhase::EnemyCommand);
	TestTrue(TEXT("Enemy commands complete"), Turns.TryCompletePhase(EFactionTurnPhase::EnemyCommand, 1));
	TestTrue(TEXT("Enemy automation still concludes the turn"), Turns.GetPhase() == EFactionTurnPhase::EnemyAutomatic);
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFactionCommandPointsTest, "MechaSRPG.Combat.FactionTurn.CommandPoints",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFactionCommandPointsTest::RunTest(const FString& Parameters)
{
	FFactionTurnState State;
	const FName Ally(TEXT("Ally1"));
	const FName OtherAlly(TEXT("Ally2"));
	TestFalse(TEXT("Idle state rejects commands"), State.TryIssueAllyCommand(Ally));
	TestTrue(TEXT("Start with three points"), State.Start(false, 3));
	TestEqual(TEXT("Initial points"), State.GetRemainingCommandPoints(), 3.0);
	TestFalse(TEXT("Invalid ally ID costs nothing"), State.TryIssueAllyCommand(NAME_None));
	TestTrue(TEXT("First command"), State.TryIssueAllyCommand(Ally));
	TestEqual(TEXT("First command keeps full movement"), State.GetCommandedMovementMultiplier(Ally), 1.0);
	TestTrue(TEXT("Repeat command"), State.TryIssueAllyCommand(Ally));
	TestEqual(TEXT("Repeat halves movement"), State.GetCommandedMovementMultiplier(Ally), 0.5);
	TestEqual(TEXT("Other ally retains full movement"), State.GetCommandedMovementMultiplier(OtherAlly), 1.0);
	TestEqual(TEXT("Two commands cost two points"), State.GetRemainingCommandPoints(), 1.0);
	State.TryCompletePhase(EFactionTurnPhase::AllyCommand, 1);
	TestFalse(TEXT("Automatic phase rejects player commands"), State.TryIssueAllyCommand(OtherAlly));
	State.TryCompletePhase(EFactionTurnPhase::AllyAutomatic, 1);
	State.TryCompletePhase(EFactionTurnPhase::EnemyAutomatic, 1);
	TestEqual(TEXT("Half of odd remainder rolls over exactly"), State.GetRemainingCommandPoints(), 3.5);
	TestEqual(TEXT("Repeat penalty resets on the next turn"), State.GetCommandedMovementMultiplier(Ally), 1.0);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestTrue(TEXT("A full point can pay one command"), State.TryIssueAllyCommand(Ally));
	}
	TestEqual(TEXT("Third command halves the cap again"), State.GetCommandedMovementMultiplier(Ally), 0.25);
	TestFalse(TEXT("Half a point is insufficient"), State.TryIssueAllyCommand(OtherAlly));
	TestEqual(TEXT("Rejected command preserves remaining points"), State.GetRemainingCommandPoints(), 0.5);
	return true;
}
#endif
