#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "Outpost/FleetScoreSave.h"
#include "Outpost/RunOutcome.h"
#include "Outpost/RunResultDisplay.h"
#include "Outpost/RunSessionSave.h"
#include "Outpost/RunCheckpointSave.h"
#include "Outpost/OutpostCheckpoint.h"
#include "Production/ResourceInventoryComponent.h"
#include "UObject/UnrealType.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunResultDisplayTest, "MechaSRPG.Run.ResultSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunResultDisplayTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Run test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());

	ABaseConstructionCoordinator* Clock = World->SpawnActor<ABaseConstructionCoordinator>();
	AActor* Core = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Run clock"), Clock) || !TestNotNull(TEXT("Run core"), Core))
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = NewObject<UResourceInventoryComponent>(Core);
	Core->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	USceneComponent* CoreRoot = NewObject<USceneComponent>(Core);
	Core->AddInstanceComponent(CoreRoot);
	Core->SetRootComponent(CoreRoot);
	CoreRoot->RegisterComponent();
	const FName Alloy(TEXT("Alloy"));
	TestTrue(TEXT("Core carries seven alloy"), Inventory->RestoreStock({{Alloy, 7}}));

	const FString Slot = TEXT("RunResultTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(UFleetScoreSave::GetScoreSlot(Slot), 0);
	};
	const auto SpawnDisplay = [&]()
	{
		ARunResultDisplay* Display = World->SpawnActorDeferred<ARunResultDisplay>(ARunResultDisplay::StaticClass(), FTransform::Identity);
		const UClass* Type = ARunResultDisplay::StaticClass();
		FindFProperty<FObjectPropertyBase>(Type, TEXT("Clock"))->SetObjectPropertyValue_InContainer(Display, Clock);
		FindFProperty<FObjectPropertyBase>(Type, TEXT("Core"))->SetObjectPropertyValue_InContainer(Display, Core);
		FindFProperty<FStrProperty>(Type, TEXT("ResultSaveSlot"))->SetPropertyValue_InContainer(Display, Slot);
		FindFProperty<FMapProperty>(Type, TEXT("ScorePerUnit"))
			->ContainerPtrToValuePtr<TMap<FName, int32>>(Display)->Add(Alloy, 2);
		Display->FinishSpawning(FTransform::Identity);
		Display->DispatchBeginPlay();
		return Display;
	};

	World->GetTimerManager().Tick(0.0f);
	Clock->DispatchBeginPlay();
	UBaseConstructionSave* Construction = NewObject<UBaseConstructionSave>();
	if (!TestTrue(TEXT("Capture base checkpoint"), Clock->CaptureConstruction(*Construction)))
	{
		return false;
	}
	Construction->ElapsedTicks = FRunOutcome::DeadlineDays * ABaseConstructionCoordinator::TicksPerDay - 1;
	TestTrue(TEXT("Restore one tick before the deadline"), Clock->RestoreConstruction(*Construction));
	ARunResultDisplay* Display = SpawnDisplay();
	TestFalse(TEXT("Active run has no result file"), UGameplayStatics::DoesSaveGameExist(Slot, 0));
	const uint64 FirstFrame = GFrameCounter + 1;
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, FirstFrame);
		World->GetTimerManager().Tick(0.0f);
	}
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, FirstFrame + 1);
		World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds + 0.01f);
	}
	const URunResultSave* Saved = Cast<URunResultSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	if (!TestNotNull(TEXT("The deadline wrote a separate result save"), Saved))
	{
		return false;
	}
	TestTrue(TEXT("The result pauses the base clock"), Clock->IsClockPaused());
	Clock->SetClockPaused(false);
	TestTrue(TEXT("An ended run cannot resume its clock"), Clock->IsClockPaused());
	TestEqual(TEXT("The saved result records day 100"), Saved->CompletedDays, int64(100));
	TestEqual(TEXT("The saved score uses core stock"), Saved->Score, int64(14));
	const UTextRenderComponent* FirstLabel = Display->FindComponentByClass<UTextRenderComponent>();
	TestTrue(TEXT("The result lists the recovered stock"), FirstLabel && FirstLabel->Text.ToString().Contains(TEXT("Recovered: Alloy x7")));
	TestFalse(TEXT("An already finished run cannot be resolved as a loss"), Display->ReportCoreLoss());
	const double GroundHeight = Core->GetActorLocation().Z;
	TestTrue(TEXT("A new successful return starts the departure"), Display->IsActorTickEnabled());
	Display->TickActor(1.0f, LEVELTICK_All, Display->PrimaryActorTick);
	TestTrue(TEXT("The core climbs during departure"), Core->GetActorLocation().Z > GroundHeight && !Core->IsHidden());
	Display->TickActor(1.0f, LEVELTICK_All, Display->PrimaryActorTick);
	TestTrue(TEXT("The departed core is hidden and the animation ends"), Core->IsHidden() && !Display->IsActorTickEnabled());
	Display->Destroy();

	Core->SetActorHiddenInGame(false);
	TestTrue(TEXT("Change the core stock before reopening the results"), Inventory->RestoreStock({{Alloy, 1}}));
	const ARunResultDisplay* Reopened = SpawnDisplay();
	const UTextRenderComponent* Label = Reopened->FindComponentByClass<UTextRenderComponent>();
	TestTrue(TEXT("Reopening shows the persisted outcome and score"),
			Label && Label->Text.ToString().Contains(TEXT("Score 14")));
	TestTrue(TEXT("Reopening uses saved recovery quantities instead of current inventory"),
		Label && Label->Text.ToString().Contains(TEXT("Recovered: Alloy x7")));
	TestTrue(TEXT("Reopening does not credit the result twice"),
		Label && Label->Text.ToString().Contains(TEXT("Fleet score 14")));
	TestTrue(TEXT("A restored return shows the core already departed"),
		Core->IsHidden() && !Reopened->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFleetScoreSaveTest, "MechaSRPG.Run.FleetScore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFleetScoreSaveTest::RunTest(const FString& Parameters)
{
	const FString Profile = TEXT("FleetScoreTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString Slot = UFleetScoreSave::GetScoreSlot(Profile);
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	int64 Total = 0;
	TestTrue(TEXT("The first run receives its points"), UFleetScoreSave::TryCreditResult(Profile, TEXT("First"), 14, Total));
	TestEqual(TEXT("Total after the first run"), Total, int64(14));
	TestTrue(TEXT("The second run adds points"), UFleetScoreSave::TryCreditResult(Profile, TEXT("Second"), 6, Total));
	TestEqual(TEXT("Total includes both results"), Total, int64(20));
	TestTrue(TEXT("Loading the original result again is safe"), UFleetScoreSave::TryCreditResult(Profile, TEXT("First"), 14, Total));
	TestEqual(TEXT("The original result is counted only once"), Total, int64(20));
	TestFalse(TEXT("Changing a recorded result is rejected"), UFleetScoreSave::TryCreditResult(Profile, TEXT("First"), 99, Total));
	TestEqual(TEXT("A rejected result leaves the total untouched"), Total, int64(20));
	TestFalse(TEXT("Overflow is rejected"), UFleetScoreSave::TryCreditResult(Profile, TEXT("Overflow"), MAX_int64, Total));
	TestTrue(TEXT("Fleet points survive independently of the run results"), UGameplayStatics::DoesSaveGameExist(Slot, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunSessionScopeTest, "MechaSRPG.Run.CheckpointScope",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunSessionScopeTest::RunTest(const FString& Parameters)
{
	const FString Profile = TEXT("RunScopeTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString SessionSlot = URunSessionSave::GetSessionSlot(Profile);
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(SessionSlot, 0); };
	const FString Hangar = TEXT("HangarSortie");
	const FString Outpost = TEXT("OutpostDeployment");
	FGuid ActiveRunId;
	TestEqual(TEXT("Before starting a new run, the legacy slots remain readable"),
		URunSessionSave::ResolveSlot(Hangar, Profile, ActiveRunId), Hangar);
	const FGuid FirstRunId = ActiveRunId;
	TestTrue(TEXT("The first run has a shared checkpoint ID"), FirstRunId.IsValid());
	TestEqual(TEXT("The first outpost keeps its previous section name"),
		URunSessionSave::ResolveSlot(Outpost, Profile, ActiveRunId), Outpost);
	TestTrue(TEXT("Both maps use the same first-run checkpoint"), ActiveRunId == FirstRunId);
	TestFalse(TEXT("Unrelated profiles have different first-run checkpoints"),
		URunSessionSave::GetCheckpointRunId(Profile + TEXT("_Other"), FGuid()) == FirstRunId);

	URunSessionSave* Session = NewObject<URunSessionSave>();
	Session->RunId = FGuid::NewGuid();
	TestTrue(TEXT("Write the active run"), UGameplayStatics::SaveGameToSlot(Session, SessionSlot, 0));
	const FString Suffix = TEXT("_") + Session->RunId.ToString(EGuidFormats::Digits);
	TestEqual(TEXT("Hangar uses the active run ID"), URunSessionSave::ResolveSlot(Hangar, Profile, ActiveRunId), Hangar + Suffix);
	TestEqual(TEXT("Outpost uses the same active run ID"), URunSessionSave::ResolveSlot(Outpost, Profile, ActiveRunId), Outpost + Suffix);
	TestEqual(TEXT("Independent maps keep their slot"), URunSessionSave::ResolveSlot(Hangar, FString(), ActiveRunId), Hangar);
	TestTrue(TEXT("A disabled checkpoint stays disabled"), URunSessionSave::ResolveSlot(FString(), Profile, ActiveRunId).IsEmpty());

	++Session->Version;
	TestTrue(TEXT("Write an unsupported format"), UGameplayStatics::SaveGameToSlot(Session, SessionSlot, 0));
	TestTrue(TEXT("An unreadable run cannot overwrite the legacy slot"),
		URunSessionSave::ResolveSlot(Hangar, Profile, ActiveRunId).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunCheckpointFileTest, "MechaSRPG.Run.UnifiedCheckpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunCheckpointFileTest::RunTest(const FString& Parameters)
{
	const FGuid RunId = FGuid::NewGuid();
	const FString File = URunCheckpointSave::GetRunSlot(RunId);
	const FString BaseSlot = File + TEXT("_Base");
	const FString OutpostSlot = File + TEXT("_Outpost");
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(File, 0);
		UGameplayStatics::DeleteGameInSlot(OutpostSlot, 0);
	};
	UOutpostCheckpointSave* Previous = NewObject<UOutpostCheckpointSave>();
	Previous->SquadVictories = 5;
	TestTrue(TEXT("Save the previous-format outpost file"), UGameplayStatics::SaveGameToSlot(Previous, OutpostSlot, 0));
	UBaseConstructionSave* Base = NewObject<UBaseConstructionSave>();
	Base->ElapsedTicks = 75;
	TestTrue(TEXT("Save the base section"), URunCheckpointSave::SaveSection(Base, BaseSlot, RunId));
	TestFalse(TEXT("The base did not create a standalone file"), UGameplayStatics::DoesSaveGameExist(BaseSlot, 0));
	const UOutpostCheckpointSave* Legacy = Cast<UOutpostCheckpointSave>(URunCheckpointSave::LoadSection(OutpostSlot, RunId));
	TestTrue(TEXT("A section can still read a previous-format file"), Legacy && Legacy->SquadVictories == 5);
	Previous->SquadVictories = 6;
	TestTrue(TEXT("Update the outpost section"), URunCheckpointSave::SaveSection(Previous, OutpostSlot, RunId));
	const UOutpostCheckpointSave* SavedOutpost = Cast<UOutpostCheckpointSave>(URunCheckpointSave::LoadSection(OutpostSlot, RunId));
	const UBaseConstructionSave* SavedBase = Cast<UBaseConstructionSave>(URunCheckpointSave::LoadSection(BaseSlot, RunId));
	TestTrue(TEXT("The new section takes precedence"), SavedOutpost && SavedOutpost->SquadVictories == 6);
	TestTrue(TEXT("The other section is preserved"), SavedBase && SavedBase->ElapsedTicks == 75);
	const UOutpostCheckpointSave* Unchanged = Cast<UOutpostCheckpointSave>(UGameplayStatics::LoadGameFromSlot(OutpostSlot, 0));
	TestTrue(TEXT("The previous file remains unchanged"), Unchanged && Unchanged->SquadVictories == 5);
	return true;
}
#endif
