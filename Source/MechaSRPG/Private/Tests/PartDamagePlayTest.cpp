#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Units/PartDamageTarget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPartDamagePlayTest, "MechaSRPG.Combat.PartDamage.PlayWorld",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPartDamagePlayTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.World() && Context.World()->IsGameWorld() && Context.World()->HasBegunPlay())
		{
			World = Context.World();
			break;
		}
	}
	if (!TestNotNull(TEXT("Run in a playing PIE or standalone world"), World)) return false;
	APartDamageTarget* Target = World->SpawnActor<APartDamageTarget>();
	if (!TestNotNull(TEXT("Training target spawned"), Target)) return false;
	const FName Left(TEXT("Arm_Left"));
	const FName Right(TEXT("Arm_Right"));
	int32 HP = 0;
	TestTrue(TEXT("Left mount exists"), Target->GetPartHealth(Left, HP));
	TestEqual(TEXT("Initial left HP"), HP, 30);
	TestEqual(TEXT("Negative damage ignored"), Target->ApplyPartDamage(Left, -1), 0);
	TestEqual(TEXT("Hit on missing mount ignored"), Target->ApplyPartDamage(NAME_None, 10), 0);
	TestEqual(TEXT("Ordinary hit"), Target->ApplyPartDamage(Left, 10), 10);
	TestEqual(TEXT("Overkill is capped"), Target->ApplyPartDamage(Left, 100), 20);
	TestEqual(TEXT("Destroyed arm ignores later hits"), Target->ApplyPartDamage(Left, 10), 0);
	TestTrue(TEXT("Right mount exists"), Target->GetPartHealth(Right, HP));
	TestEqual(TEXT("Other arm remains intact"), HP, 30);
	Target->Destroy();
	return true;
}
#endif
