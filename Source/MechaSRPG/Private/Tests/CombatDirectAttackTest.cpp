#if WITH_DEV_AUTOMATION_TESTS
#include "Combat/CombatTurnManager.h"
#include "Combat/DestructibleCover.h"
#include "Components/BoxComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/PartDamageTarget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDirectAttackTest, "MechaSRPG.Combat.DirectAttack.RangeAndCover",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombatDirectAttackTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ACombatTurnManager* Manager = World->SpawnActor<ACombatTurnManager>();
	APartDamageTarget* Attacker = World->SpawnActor<APartDamageTarget>(FVector::ZeroVector, FRotator::ZeroRotator);
	APartDamageTarget* Defender = World->SpawnActor<APartDamageTarget>(FVector(300, 0, 0), FRotator::ZeroRotator);
	AActor* Cover = World->SpawnActor<AActor>();
	if (!Manager || !Attacker || !Defender || !Cover)
	{
		AddError(TEXT("Could not spawn the direct attack fixture"));
		return false;
	}

	UBoxComponent* Blocker = NewObject<UBoxComponent>(Cover);
	Cover->SetRootComponent(Blocker);
	Blocker->SetBoxExtent(FVector(15, 150, 150));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Blocker->SetWorldLocation(FVector(150, 0, 70));
	Blocker->RegisterComponent();

	TestTrue(TEXT("Attack fixture starts"), Manager->StartCombat({{Attacker, 2}, {Defender, 2}}));
	const FName Mount = APartDamageTarget::LeftMount;
	TestEqual(TEXT("Range checked before LOS"), Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 299), EDirectAttackResult::OutOfRange);
	TestEqual(TEXT("Opaque geometry blocks direct attacks"), Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 300), EDirectAttackResult::Blocked);
	TestEqual(TEXT("Refused attacks keep AP"), Attacker->GetActionPoints(), 2);
	int32 HP = 0;
	TestTrue(TEXT("Defender has the selected mount"), Defender->GetPartHealth(Mount, HP));
	TestEqual(TEXT("Refused attacks keep HP"), HP, 30);

	Blocker->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	TestEqual(TEXT("A clear attack can hit at exact range"), Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 300), EDirectAttackResult::Hit);
	TestEqual(TEXT("A hit spends AP exactly once"), Attacker->GetActionPoints(), 1);
	TestTrue(TEXT("Damaged mount is queryable"), Defender->GetPartHealth(Mount, HP));
	TestEqual(TEXT("A hit applies damage"), HP, 20);
	TestEqual(TEXT("Inactive units cannot attack"), Manager->TryDirectAttack(Defender, Attacker, Mount, 1, 10, 300), EDirectAttackResult::InvalidAttack);
	TestEqual(TEXT("Invalid mount cannot spend AP"), Manager->TryDirectAttack(Attacker, Defender, NAME_None, 1, 10, 300), EDirectAttackResult::InvalidMount);
	TestEqual(TEXT("Unaffordable attack is rejected"), Manager->TryDirectAttack(Attacker, Defender, Mount, 2, 10, 300), EDirectAttackResult::InsufficientActionPoints);
	TestEqual(TEXT("Rejected attacks keep remaining AP"), Attacker->GetActionPoints(), 1);
	TestEqual(TEXT("A valid attack with zero hit chance misses"), Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 300, 0), EDirectAttackResult::Miss);
	TestEqual(TEXT("A miss still spends AP"), Attacker->GetActionPoints(), 0);
	TestTrue(TEXT("Missed mount remains queryable"), Defender->GetPartHealth(Mount, HP));
	TestEqual(TEXT("A miss leaves HP unchanged"), HP, 20);

	UCurveFloat* Penalty = NewObject<UCurveFloat>(Manager);
	Penalty->FloatCurve.AddKey(0, 0);
	Penalty->FloatCurve.AddKey(100, 0.25f);
	TestEqual(TEXT("An uphill shot subtracts the authored penalty"),
		ACombatTurnManager::CalculateDirectHitChance(0.75f, 100, Penalty), 0.5f);
	TestEqual(TEXT("A downhill shot keeps base accuracy"),
		ACombatTurnManager::CalculateDirectHitChance(0.75f, -100, Penalty), 0.75f);
	TestEqual(TEXT("The penalty cannot make accuracy negative"),
		ACombatTurnManager::CalculateDirectHitChance(0.1f, 100, Penalty), 0.0f);
	TestEqual(TEXT("Accuracy is clamped to one"),
		ACombatTurnManager::CalculateDirectHitChance(1.25f, 100, nullptr), 1.0f);
	TestTrue(TEXT("Defender takes their turn"), Manager->AdvanceTurn());
	TestTrue(TEXT("Attacker gets a fresh turn"), Manager->AdvanceTurn());
	TestTrue(TEXT("Defender occupies higher ground"), Defender->SetActorLocation(FVector(300, 0, 100)));
	TestEqual(TEXT("A configured uphill penalty can cause a guaranteed miss"),
		Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 400, 0.25f, Penalty), EDirectAttackResult::Miss);
	TestEqual(TEXT("An uphill miss spends AP"), Attacker->GetActionPoints(), 1);
	TestTrue(TEXT("Uphill target remains queryable"), Defender->GetPartHealth(Mount, HP));
	TestEqual(TEXT("An uphill miss leaves HP unchanged"), HP, 20);
	TestTrue(TEXT("Defender returns to level ground"), Defender->SetActorLocation(FVector(300, 0, 0)));
	ADestructibleCover* Destructible = World->SpawnActor<ADestructibleCover>(FVector(150, 0, 65), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Destructible cover spawned"), Destructible))
	{
		return false;
	}
	TestEqual(TEXT("Intact destructible cover blocks the target"), Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 400), EDirectAttackResult::Blocked);
	TestEqual(TEXT("An attack can target the cover itself"), Manager->TryDirectAttackCover(Attacker, Destructible, 0, 10, 400), EDirectAttackResult::Hit);
	TestEqual(TEXT("Damaged cover retains health"), Destructible->GetCoverHealth(), 10);
	TestEqual(TEXT("A final shot destroys the cover"), Manager->TryDirectAttackCover(Attacker, Destructible, 0, 10, 400), EDirectAttackResult::Hit);
	TestEqual(TEXT("Destroyed cover stays at zero HP"), Destructible->GetCoverHealth(), 0);
	TestEqual(TEXT("Cleared line of sight allows a shot"), Manager->TryDirectAttack(Attacker, Defender, Mount, 1, 10, 400), EDirectAttackResult::Hit);
	TestEqual(TEXT("Destroyed cover is no longer targetable"), Manager->TryDirectAttackCover(Attacker, Destructible, 0, 10, 400), EDirectAttackResult::InvalidAttack);
	return true;
}
#endif
