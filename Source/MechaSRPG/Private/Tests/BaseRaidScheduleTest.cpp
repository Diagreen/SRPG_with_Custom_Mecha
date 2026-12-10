#if WITH_DEV_AUTOMATION_TESTS
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "Outpost/BaseRaidReadout.h"
#include "Outpost/BaseRaidSchedule.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseRaidScheduleTest, "MechaSRPG.Raid.ClockSchedule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseRaidScheduleTest::RunTest(const FString& Parameters)
{
	constexpr int64 Day = ABaseConstructionCoordinator::TicksPerDay;
	using EPhase = EBaseRaidSchedulePhase;
	TestTrue(TEXT("Day zero is not a raid"), FBaseRaidSchedule::FromClockTicks(0).Phase == EPhase::Waiting);
	TestTrue(TEXT("Day 20 warning starts at its first tick"), FBaseRaidSchedule::FromClockTicks(20 * Day).Phase == EPhase::Warning);
	TestTrue(TEXT("The previous tick has no warning"), FBaseRaidSchedule::FromClockTicks(20 * Day - 1).Phase == EPhase::Waiting);
	TestTrue(TEXT("Research can warn ten days ahead"), FBaseRaidSchedule::FromClockTicks(15 * Day, 10).Phase == EPhase::Warning);
	TestTrue(TEXT("Warning cannot extend beyond ten days"), FBaseRaidSchedule::FromClockTicks(14 * Day, 11).Phase == EPhase::Waiting);
	TestTrue(TEXT("Second raid arrives on day 50"), FBaseRaidSchedule::FromClockTicks(50 * Day).Phase == EPhase::Arrival);
	TestEqual(TEXT("Day 26 points to the following raid"), FBaseRaidSchedule::FromClockTicks(26 * Day).RaidDay, int64(50));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ABaseConstructionCoordinator* Clock = World->SpawnActor<ABaseConstructionCoordinator>();
	ABaseRaidReadout* Display = World->SpawnActorDeferred<ABaseRaidReadout>(
		ABaseRaidReadout::StaticClass(), FTransform::Identity);
	const FObjectPropertyBase* ClockProperty = FindFProperty<FObjectPropertyBase>(ABaseRaidReadout::StaticClass(), TEXT("Clock"));
	if (!TestNotNull(TEXT("Clock created"), Clock) || !TestNotNull(TEXT("Display created"), Display)
		|| !TestNotNull(TEXT("Clock binding exists"), ClockProperty))
	{
		return false;
	}
	ClockProperty->SetObjectPropertyValue_InContainer(Display, Clock);
	Display->FinishSpawning(FTransform::Identity);
	World->GetTimerManager().Tick(0.0f);
	Clock->DispatchBeginPlay();
	Display->DispatchBeginPlay();

	const UTextRenderComponent* Label = Display->FindComponentByClass<UTextRenderComponent>();
	if (!TestNotNull(TEXT("Raid label created"), Label))
	{
		return false;
	}
	UBaseConstructionSave* Save = NewObject<UBaseConstructionSave>();
	TestTrue(TEXT("Live clock state captured"), Clock->CaptureConstruction(*Save));
	Save->ElapsedTicks = 20 * Day;
	TestTrue(TEXT("Loaded day 20"), Clock->RestoreConstruction(*Save));
	TestEqual(TEXT("Restoring a clock updates the warning"), Label->Text.ToString(),
		FString(TEXT("Raid warning | 5 day(s) left | Day 25\n00:00 | 1x")));
	Save->ElapsedTicks = 25 * Day - 1;
	TestTrue(TEXT("Loaded the tick before day 25"), Clock->RestoreConstruction(*Save));
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(ABaseConstructionCoordinator::TickSeconds + 0.01f);
	}
	TestEqual(TEXT("Day 25 reports arrival"), Label->Text.ToString(), FString(TEXT("Raid arrival | Day 25\n00:00 | 1x")));

	TestFalse(TEXT("Unsupported speed is rejected"), Clock->SetClockRate(3));
	TestTrue(TEXT("Configured fast-forward is accepted"), Clock->SetClockRate(20));
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 2);
		World->GetTimerManager().Tick(0.0f);
	}
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(0.25f);
	}
	TestEqual(TEXT("Half a tick does not advance the clock"), Clock->GetElapsedTicks(), 25 * Day);
	Clock->SetClockPaused(true);
	TestTrue(TEXT("Paused timer can still be captured"), Clock->CaptureConstruction(*Save));
	TestTrue(TEXT("Capture retains normal-speed seconds remaining"), FMath::IsNearlyEqual(Save->SecondsUntilNextTick, 5.0f, 0.05f));
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(50.0f);
	}
	TestEqual(TEXT("Paused clock does not advance"), Clock->GetElapsedTicks(), 25 * Day);
	TestTrue(TEXT("Rate can change while paused"), Clock->SetClockRate(5));
	Clock->SetClockPaused(false);
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 3);
		World->GetTimerManager().Tick(0.0f);
	}
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(1.01f);
	}
	TestEqual(TEXT("Resume preserves the remaining fraction at the new rate"), Clock->GetElapsedTicks(), 25 * Day + 1);
	TestTrue(TEXT("24-hour readout shows 24 minutes after one tick"), Label->Text.ToString().Contains(TEXT("00:24 | 5x")));
	return true;
}
#endif
