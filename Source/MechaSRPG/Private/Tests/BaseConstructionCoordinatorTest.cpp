#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseConstructionSaveTest, "MechaSRPG.Base.ConstructionSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseConstructionSaveTest::RunTest(const FString& Parameters)
{
	const TCHAR* GeneratorPath = TEXT("/Game/MechaSRPG/Outpost/Facilities/DA_BaseFacility_Generator.DA_BaseFacility_Generator");
	const TCHAR* WorkshopPath = TEXT("/Game/MechaSRPG/Outpost/Facilities/DA_BaseFacility_Workshop.DA_BaseFacility_Workshop");
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Temporary save test world"), World))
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

	const FGuid Generator = FGuid::NewGuid();
	const FGuid Workshop = FGuid::NewGuid();
	UBaseConstructionSave* Input = NewObject<UBaseConstructionSave>();
	Input->ElapsedTicks = 59;
	Input->ConstructionWorkers = 2;
	Input->SecondsUntilNextTick = 2.0f;
	Input->Facilities = {
		{Generator, TSoftObjectPtr<UBaseFacilityDefinition>(FSoftObjectPath(GeneratorPath)), 3},
		{Workshop, TSoftObjectPtr<UBaseFacilityDefinition>(FSoftObjectPath(WorkshopPath)), 1}
	};

	if (!TestTrue(TEXT("Restore a partly built workshop"), Construction->RestoreConstruction(*Input)))
	{
		return false;
	}
	TestEqual(TEXT("Completed generator provides power"), Construction->GetPowerBalance().Generation, int64{10});
	TestEqual(TEXT("Unfinished workshop draws no power"), Construction->GetPowerBalance().Demand, int64{0});
	UBaseConstructionSave* Output = NewObject<UBaseConstructionSave>();
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Capture current construction"), Construction->CaptureConstruction(*Output))
		|| !TestTrue(TEXT("Serialize construction"), UGameplayStatics::SaveGameToMemory(Output, Bytes)))
	{
		return false;
	}
	UBaseConstructionSave* Loaded = Cast<UBaseConstructionSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (!TestNotNull(TEXT("Deserialize construction"), Loaded)
		|| !TestTrue(TEXT("Load serialized construction"), Construction->RestoreConstruction(*Loaded)))
	{
		return false;
	}
	TestEqual(TEXT("Elapsed ticks survive serialization"), Loaded->ElapsedTicks, int64{59});
	TestEqual(TEXT("Partial tick delay survives serialization"), Loaded->SecondsUntilNextTick, 2.0f);

	Loaded->Facilities[1].FacilityId = Generator;
	TestFalse(TEXT("Duplicate ID rejects the whole snapshot"), Construction->RestoreConstruction(*Loaded));
	int32 Work = 0;
	EBaseFacilityOperation Operation = EBaseFacilityOperation::Operating;
	TestTrue(TEXT("Rejected snapshot preserves the workshop"), Construction->TryGetFacility(Workshop, Work, Operation));
	TestEqual(TEXT("Rejected snapshot preserves construction progress"), Work, 1);
	TestEqual(TEXT("Rejected snapshot preserves generation"), Construction->GetPowerBalance().Generation, int64{10});

	UBaseConstructionSave* CallbackSave = NewObject<UBaseConstructionSave>();
	bool bCapturedDuringTick = false;
	const FDelegateHandle CaptureHandle = Construction->OnConstructionChanged.AddLambda([&]
	{
		bCapturedDuringTick = Construction->CaptureConstruction(*CallbackSave);
	});
	World->GetTimerManager().Tick(0.0f);
	Construction->DispatchBeginPlay();
	{
		TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
		World->GetTimerManager().Tick(1.99f);
	}
	TestEqual(TEXT("No work before the restored tick boundary"), Construction->GetElapsedTicks(), int64{59});
	{
		TGuardValue<uint64> FollowingFrame(GFrameCounter, GFrameCounter + 2);
		World->GetTimerManager().Tick(0.02f);
	}
	Construction->OnConstructionChanged.Remove(CaptureHandle);
	TestTrue(TEXT("A listener can capture on a tick boundary"), bCapturedDuringTick);
	TestEqual(TEXT("A save at a tick boundary resumes with the full delay"), CallbackSave->SecondsUntilNextTick, 10.0f);
	TestEqual(TEXT("Construction continues at the restored tick boundary"), Construction->GetElapsedDays(), int64{1});
	Construction->TryGetFacility(Workshop, Work, Operation);
	TestEqual(TEXT("Restored worker allocation resumes progress"), Work, 3);
	return true;
}

#endif
