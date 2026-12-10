#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/CombatUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatActionPointsTest, "MechaSRPG.Combat.ActionPoints.TurnBudget",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombatActionPointsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	ACombatUnit* Unit = World->SpawnActor<ACombatUnit>();
	ACombatUnit* OtherUnit = World->SpawnActor<ACombatUnit>();
	if (!TestNotNull(TEXT("Combat unit spawned"), Unit)
		|| !TestNotNull(TEXT("Second combat unit spawned"), OtherUnit))
	{
		return false;
	}

	TestEqual(TEXT("Units start without a turn budget"), Unit->GetActionPoints(), 0);
	TestFalse(TEXT("Fixed-cost action cannot spend before allocation"), Unit->TrySpendActionPoints(1));
	Unit->BeginTurn(5);
	TestTrue(TEXT("An affordable cost is paid"), Unit->TrySpendActionPoints(2));
	TestEqual(TEXT("Payment subtracts the full cost"), Unit->GetActionPoints(), 3);
	TestEqual(TEXT("Payment leaves other units unchanged"), OtherUnit->GetActionPoints(), 0);
	TestFalse(TEXT("A cost above the balance is rejected"), Unit->TrySpendActionPoints(4));
	TestFalse(TEXT("Negative costs do not grant points"), Unit->TrySpendActionPoints(-1));
	TestTrue(TEXT("A free action needs no points"), Unit->TrySpendActionPoints(0));
	TestEqual(TEXT("Rejected and free actions leave the budget unchanged"), Unit->GetActionPoints(), 3);
	TestTrue(TEXT("An action can spend the exact remaining balance"), Unit->TrySpendActionPoints(3));
	TestEqual(TEXT("The budget stops at zero"), Unit->GetActionPoints(), 0);
	Unit->BeginTurn(5);
	Unit->BeginTurn(2);
	TestEqual(TEXT("New turn budget replaces the previous balance"), Unit->GetActionPoints(), 2);
	Unit->BeginTurn(-1);
	TestEqual(TEXT("A negative allocation is treated as zero"), Unit->GetActionPoints(), 0);
	return true;
}
#endif
