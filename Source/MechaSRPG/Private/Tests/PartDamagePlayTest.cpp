#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Units/PartDamageTarget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPartDamagePlayTest, "MechaSRPG.Combat.PartDamage.PlayWorld",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPartDamagePlayTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Transient combat test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	World->InitializeActorsForPlay(FURL());
	APartDamageTarget* Target = World->SpawnActor<APartDamageTarget>();
	if (!TestNotNull(TEXT("Training target spawned"), Target))
	{
		return false;
	}
	World->GetWorldSettings()->NotifyBeginPlay();
	TestTrue(TEXT("Training target entered play"), Target->HasActorBegunPlay());
	const UStaticMeshComponent* LeftArm = FindObjectFast<UStaticMeshComponent>(Target, TEXT("LeftArm"));
	const UStaticMeshComponent* RightArm = FindObjectFast<UStaticMeshComponent>(Target, TEXT("RightArm"));
	const UTextRenderComponent* Readout = Target->FindComponentByClass<UTextRenderComponent>();
	if (!TestNotNull(TEXT("Left arm mesh exists"), LeftArm)
		|| !TestNotNull(TEXT("Right arm mesh exists"), RightArm)
		|| !TestNotNull(TEXT("HP readout exists"), Readout))
	{
		return false;
	}
	const FName Left(TEXT("Arm_Left"));
	const FName Right(TEXT("Arm_Right"));
	int32 HP = 0;
	TestTrue(TEXT("Left mount exists"), Target->GetPartHealth(Left, HP));
	TestEqual(TEXT("Initial left HP"), HP, 30);
	TestTrue(TEXT("Left arm starts visible"), LeftArm->IsVisible());
	TestTrue(TEXT("Right arm starts visible"), RightArm->IsVisible());
	TestEqual(TEXT("Readout shows initial HP"), Readout->Text.ToString(), FString(TEXT("[1] L: 30     [2] R: 30")));
	TestEqual(TEXT("Negative damage ignored"), Target->ApplyPartDamage(Left, -1), 0);
	TestEqual(TEXT("Hit on missing mount ignored"), Target->ApplyPartDamage(NAME_None, 10), 0);
	TestEqual(TEXT("Rejected hits preserve the readout"), Readout->Text.ToString(), FString(TEXT("[1] L: 30     [2] R: 30")));
	TestEqual(TEXT("Ordinary hit"), Target->ApplyPartDamage(Left, 10), 10);
	TestTrue(TEXT("Damaged arm remains visible"), LeftArm->IsVisible());
	TestEqual(TEXT("Readout shows ordinary damage"), Readout->Text.ToString(), FString(TEXT("[1] L: 20     [2] R: 30")));
	TestEqual(TEXT("Overkill is capped"), Target->ApplyPartDamage(Left, 100), 20);
	TestTrue(TEXT("Destroyed mount remains queryable"), Target->GetPartHealth(Left, HP));
	TestEqual(TEXT("Destroyed arm HP"), HP, 0);
	TestEqual(TEXT("Destroyed arm ignores later hits"), Target->ApplyPartDamage(Left, 10), 0);
	TestTrue(TEXT("Right mount exists"), Target->GetPartHealth(Right, HP));
	TestEqual(TEXT("Other arm remains intact"), HP, 30);
	TestFalse(TEXT("Destroyed arm mesh is hidden"), LeftArm->IsVisible());
	TestTrue(TEXT("Other arm mesh remains visible"), RightArm->IsVisible());
	TestEqual(TEXT("Readout shows the destroyed arm"), Readout->Text.ToString(), FString(TEXT("[1] L: 0     [2] R: 30")));
	return true;
}
#endif
