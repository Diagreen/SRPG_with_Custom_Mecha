#if WITH_DEV_AUTOMATION_TESTS
#include "Combat/CombatTurnManager.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/PartDamageTarget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMovementTest, "MechaSRPG.Combat.Movement.PathAndBudget",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombatMovementTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ACombatTurnManager* Manager = World->SpawnActor<ACombatTurnManager>();
	APartDamageTarget* Unit = World->SpawnActor<APartDamageTarget>();
	APartDamageTarget* Other = World->SpawnActor<APartDamageTarget>(FVector(300, 0, 0), FRotator::ZeroRotator);
	if (!Manager || !Unit || !Other)
	{
		AddError(TEXT("Could not spawn the movement fixture"));
		return false;
	}

	auto PlaceBlocker = [World](FVector Location, FVector Extent)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Box->SetWorldLocation(Location);
		Box->RegisterComponent();
		return Box;
	};
	PlaceBlocker(FVector(0, 0, -20), FVector(600, 600, 20));
	UBoxComponent* Wall = PlaceBlocker(FVector(150, 0, 75), FVector(10, 100, 75));

	TestTrue(TEXT("Movement fixture starts"), Manager->StartCombat({{Unit, 2}, {Other, 2}}));
	TestEqual(TEXT("Inactive unit cannot move"), Manager->TryMoveUnit(Other, FVector(400, 0, 0), 1, 150), ECombatMoveResult::InvalidMove);
	TestEqual(TEXT("Move cannot change elevation"), Manager->TryMoveUnit(Unit, FVector(0, 0, 100), 1, 150), ECombatMoveResult::InvalidMove);
	TestEqual(TEXT("A wall blocks movement"), Manager->TryMoveUnit(Unit, FVector(250, 0, 0), 1, 300), ECombatMoveResult::Blocked);
	TestEqual(TEXT("Blocked move keeps position"), Unit->GetActorLocation(), FVector::ZeroVector);
	TestEqual(TEXT("Blocked move keeps AP"), Unit->GetActionPoints(), 2);
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestEqual(TEXT("Another unit occupies the path"), Manager->TryMoveUnit(Unit, FVector(400, 0, 0), 1, 450), ECombatMoveResult::Blocked);
	TestEqual(TEXT("Distance limit is enforced"), Manager->TryMoveUnit(Unit, FVector(0, 200, 0), 1, 150), ECombatMoveResult::OutOfRange);
	TestEqual(TEXT("Moves need ground at the destination"), Manager->TryMoveUnit(Unit, FVector(0, 650, 0), 1, 700), ECombatMoveResult::Unsupported);
	TestEqual(TEXT("A move cannot exceed available AP"), Manager->TryMoveUnit(Unit, FVector(0, 150, 0), 3, 150), ECombatMoveResult::InsufficientActionPoints);
	TestEqual(TEXT("Clear move at exact range succeeds"), Manager->TryMoveUnit(Unit, FVector(0, 150, 0), 1, 150), ECombatMoveResult::Moved);
	TestEqual(TEXT("A move reaches the selected point"), Unit->GetActorLocation(), FVector(0, 150, 0));
	TestEqual(TEXT("A move spends AP exactly once"), Unit->GetActionPoints(), 1);

	const FName Mount = APartDamageTarget::LeftMount;
	TestTrue(TEXT("Active unit can reserve AP for a reaction"), Manager->ReserveDirectReaction(Unit, Other, Mount, 1, 10, 320));
	TestEqual(TEXT("Reaction AP is paid on reservation"), Unit->GetActionPoints(), 0);
	TestFalse(TEXT("A unit cannot stack reservations"), Manager->ReserveDirectReaction(Unit, Other, Mount, 1, 10, 320));
	TestTrue(TEXT("Target becomes active"), Manager->AdvanceTurn());
	TestEqual(TEXT("Movement away remains valid"), Manager->TryMoveUnit(Other, FVector(300, -150, 0), 1, 150), ECombatMoveResult::Moved);
	TestTrue(TEXT("Out-of-range move keeps the reservation"), Manager->HasDirectReaction(Unit));
	TestEqual(TEXT("Movement into range triggers the reaction"), Manager->TryMoveUnit(Other, FVector(300, 150, 0), 1, 300), ECombatMoveResult::Moved);
	int32 HP = 0;
	TestTrue(TEXT("Target mount remains queryable"), Other->GetPartHealth(Mount, HP));
	TestEqual(TEXT("Reaction damages the moving target"), HP, 20);
	TestFalse(TEXT("Firing consumes the reservation"), Manager->HasDirectReaction(Unit));
	TestEqual(TEXT("Reaction does not add a second movement cost"), Other->GetActionPoints(), 0);
	TestEqual(TEXT("Third move still resolves"), Manager->TryMoveUnit(Other, FVector(300, 200, 0), 0, 150), ECombatMoveResult::Moved);
	TestTrue(TEXT("Target mount remains queryable after a third move"), Other->GetPartHealth(Mount, HP));
	TestEqual(TEXT("An expended reaction does not fire again"), HP, 20);
	TestTrue(TEXT("Shooter starts another turn"), Manager->AdvanceTurn());
	TestTrue(TEXT("Shooter can reserve again"), Manager->ReserveDirectReaction(Unit, Other, Mount, 1, 10, 320));
	TestTrue(TEXT("Target can pass without moving"), Manager->AdvanceTurn());
	TestTrue(TEXT("Shooter gets their next turn"), Manager->AdvanceTurn());
	TestFalse(TEXT("Unused reservation expires at the next turn"), Manager->HasDirectReaction(Unit));
	return true;
}
#endif
