#if WITH_DEV_AUTOMATION_TESTS
#include "Combat/CombatTurnManager.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/CombatUnit.h"
#include "Units/PartDamageTarget.h"
#include "Units/PilotDefinition.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTurnOrderTest, "MechaSRPG.Combat.TurnOrder.ActionPointHandoff",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombatTurnOrderTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ACombatTurnManager* Manager = World->SpawnActor<ACombatTurnManager>();
	APartDamageTarget* First = World->SpawnActor<APartDamageTarget>();
	ACombatUnit* Second = World->SpawnActor<ACombatUnit>();
	ACombatUnit* Third = World->SpawnActor<ACombatUnit>();
	if (!Manager || !First || !Second || !Third)
	{
		AddError(TEXT("Could not spawn the turn manager and three combat units"));
		return false;
	}

	TestFalse(TEXT("An empty roster does not start combat"), Manager->StartCombat({}));
	TestFalse(TEXT("Turns cannot advance before combat starts"), Manager->AdvanceTurn());
	const TArray<FCombatTurnEntry> Roster{{First, 4}, {nullptr, 50}, {First, 99}, {Second, 2}, {Third, 5}};
	TestTrue(TEXT("The roster starts combat"), Manager->StartCombat(Roster));
	TestTrue(TEXT("First valid participant starts"), Manager->GetActiveUnit() == First);
	TestEqual(TEXT("First unit receives its budget"), First->GetActionPoints(), 4);
	TestEqual(TEXT("Waiting unit has no AP"), Second->GetActionPoints(), 0);
	TestFalse(TEXT("A waiting unit cannot spend through the manager"), Manager->TrySpendActiveUnitActionPoints(Second, 0));
	TestTrue(TEXT("Active unit can spend AP"), Manager->TrySpendActiveUnitActionPoints(First, 1));
	TestFalse(TEXT("Restart does not refill AP mid-turn"), Manager->StartCombat(Roster));
	TestEqual(TEXT("First unit has three AP left"), First->GetActionPoints(), 3);
	TestTrue(TEXT("Advance skips missing and duplicate roster slots"), Manager->AdvanceTurn());
	TestTrue(TEXT("Second unit is now active"), Manager->GetActiveUnit() == Second);
	TestEqual(TEXT("Previous unit forfeits remaining AP"), First->GetActionPoints(), 0);
	TestEqual(TEXT("Second unit receives its own budget"), Second->GetActionPoints(), 2);
	Third->Destroy();
	TestTrue(TEXT("Advance skips removed units and wraps"), Manager->AdvanceTurn());
	TestTrue(TEXT("The first participant starts again"), Manager->GetActiveUnit() == First);
	TestEqual(TEXT("Next turn restores the first budget"), First->GetActionPoints(), 4);
	const FNameProperty* CriticalMount = FindFProperty<FNameProperty>(ACombatUnit::StaticClass(), TEXT("CriticalMount"));
	if (!TestNotNull(TEXT("Critical mount can be authored on a unit instance"), CriticalMount))
	{
		return false;
	}
	CriticalMount->SetPropertyValue_InContainer(First, APartDamageTarget::LeftMount);
	TestEqual(TEXT("Damage can destroy the authored critical mount"), First->ApplyPartDamage(APartDamageTarget::LeftMount, 30), 30);
	TestTrue(TEXT("Critical mount destruction disables the unit"), First->IsCombatDisabled());
	TestEqual(TEXT("The disabled unit loses its remaining AP"), First->GetActionPoints(), 0);
	TestFalse(TEXT("A disabled unit cannot perform even a free action"), First->TrySpendActionPoints(0));
	TestNull(TEXT("A disabled active unit is never returned"), Manager->GetActiveUnit());
	TestTrue(TEXT("Turn advance skips the disabled unit"), Manager->AdvanceTurn());
	TestTrue(TEXT("The remaining combatant can still act"), Manager->GetActiveUnit() == Second);
	Manager->EndCombat();
	TestEqual(TEXT("Ending combat clears the active budget"), Second->GetActionPoints(), 0);
	TestNull(TEXT("Ending combat clears the active unit"), Manager->GetActiveUnit());
	const FObjectProperty* PilotProperty = FindFProperty<FObjectProperty>(ACombatUnit::StaticClass(), TEXT("Pilot"));
	if (!TestNotNull(TEXT("A pilot can be authored on a combat unit"), PilotProperty))
	{
		return false;
	}
	UPilotDefinition* Pilot = NewObject<UPilotDefinition>(Second);
	Pilot->TurnActionPointBonus = 1;
	PilotProperty->SetObjectPropertyValue_InContainer(Second, Pilot);
	TestTrue(TEXT("A new roster can start after combat ends"), Manager->StartCombat({{Second, 3}}));
	TestEqual(TEXT("Pilot bonus is applied on turn start"), Second->GetActionPoints(), 4);
	TestTrue(TEXT("The pilot unit can spend AP"), Second->TrySpendActionPoints(1));
	TestTrue(TEXT("The next turn starts"), Manager->AdvanceTurn());
	TestEqual(TEXT("Pilot bonus is applied once per turn"), Second->GetActionPoints(), 4);
	TestEqual(TEXT("The bonus cannot overflow the budget"), Second->GetTurnActionPointBudget(MAX_int32), MAX_int32);
	Manager->EndCombat();
	TestEqual(TEXT("The pilot bonus does not preserve AP off turn"), Second->GetActionPoints(), 0);
	TestTrue(TEXT("The pilot unit can start another combat"), Manager->StartCombat({{Second, 3}}));
	Second->Destroy();
	TestFalse(TEXT("A roster without remaining units stops"), Manager->AdvanceTurn());
	TestNull(TEXT("Removed active unit is never returned"), Manager->GetActiveUnit());
	return true;
}
#endif
