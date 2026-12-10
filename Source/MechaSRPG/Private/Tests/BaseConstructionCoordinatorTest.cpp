#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseFacilityDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseConstructionCoordinatorTest, "MechaSRPG.Base.ConstructionClock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseConstructionCoordinatorTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Temporary construction world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	World->InitializeActorsForPlay(FURL());
	ABaseConstructionCoordinator* Construction = World->SpawnActor<ABaseConstructionCoordinator>();
	if (!TestNotNull(TEXT("Base construction coordinator"), Construction))
	{
		return false;
	}

	UBaseFacilityDefinition* Workshop = NewObject<UBaseFacilityDefinition>();
	Workshop->RequiredWorkerTicks = 1;
	Workshop->PowerDemand = 5;
	UBaseFacilityDefinition* Generator = NewObject<UBaseFacilityDefinition>();
	Generator->RequiredWorkerTicks = 3;
	Generator->PowerGeneration = 10;
	const FGuid WorkshopId = FGuid::NewGuid();
	const FGuid GeneratorId = FGuid::NewGuid();
	TestTrue(TEXT("Register the workshop"), Construction->RegisterFacility(WorkshopId, Workshop));
	TestFalse(TEXT("Duplicate facility ID is rejected"), Construction->RegisterFacility(WorkshopId, Generator));
	TestTrue(TEXT("Register the generator"), Construction->RegisterFacility(GeneratorId, Generator));

	int32 Work = 0;
	EBaseFacilityOperation Operation = EBaseFacilityOperation::UnderConstruction;
	Construction->SetConstructionWorkers(0);
	Construction->OnConstructionChanged.AddLambda([&]
	{
		switch (Construction->GetElapsedTicks())
		{
		case 1:
			Construction->TryGetFacility(WorkshopId, Work, Operation);
			TestEqual(TEXT("No allocation causes no work"), Work, 0);
			Construction->SetConstructionWorkers(2);
			break;
		case 2:
			Construction->TryGetFacility(WorkshopId, Work, Operation);
			TestTrue(TEXT("Workshop completes without power"), Operation == EBaseFacilityOperation::OfflineInsufficientPower);
			Construction->TryGetFacility(GeneratorId, Work, Operation);
			TestEqual(TEXT("Workshop uses one of two allocated workers"), Work, 1);
			break;
		case 3:
			Construction->TryGetFacility(WorkshopId, Work, Operation);
			TestTrue(TEXT("Workshop starts when the generator completes"), Operation == EBaseFacilityOperation::Operating);
			break;
		}
	});

	World->GetTimerManager().Tick(0.0f);
	Construction->DispatchBeginPlay();
	{
		// Give the isolated world's timer manager a distinct frame after registering the repeating timer.
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(600.01f);
	}
	TestEqual(TEXT("Ten minutes produce 60 construction ticks"), Construction->GetElapsedTicks(), int64{60});
	TestEqual(TEXT("60 ticks produce one day"), Construction->GetElapsedDays(), int64{1});
	TestTrue(TEXT("Generator demolition removes it"), Construction->RemoveFacility(GeneratorId));
	Construction->TryGetFacility(WorkshopId, Work, Operation);
	TestTrue(TEXT("Demolition stops the unpowered workshop"), Operation == EBaseFacilityOperation::OfflineInsufficientPower);
	Construction->OnConstructionChanged.Clear();
	return true;
}

#endif
