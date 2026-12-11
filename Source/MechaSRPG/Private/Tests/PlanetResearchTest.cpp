#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Outpost/BaseConstructionSave.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/PlanetResearchSubsystem.h"
#include "Production/ResourceInventoryComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetResearchTest, "MechaSRPG.Research.PlanetProject",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlanetResearchTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Planet world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UPlanetResearchSubsystem* Research = World->GetSubsystem<UPlanetResearchSubsystem>();
	ABaseConstructionCoordinator* Base = World->SpawnActor<ABaseConstructionCoordinator>();
	ABaseConstructionCoordinator* OtherBase = World->SpawnActor<ABaseConstructionCoordinator>();
	const FArrayProperty* LevelsProperty = FindFProperty<FArrayProperty>(ABaseConstructionCoordinator::StaticClass(),
		TEXT("UpgradeLevels"));
	if (!TestNotNull(TEXT("World research"), Research) || !TestNotNull(TEXT("Base"), Base)
		|| !TestNotNull(TEXT("Other base"), OtherBase) || !TestNotNull(TEXT("Level property"), LevelsProperty))
	{
		return false;
	}
	FPlanetResearchProject Project;
	Project.ResearchId = TEXT("ImprovedPower");
	Project.RequiredWorkerTicks = 4;
	const FName Alloy(TEXT("Alloy"));
	Project.MaterialCost.Add(Alloy, 2);
	UResourceInventoryComponent* Stock = NewObject<UResourceInventoryComponent>(Base);
	Stock->RestoreStock({{Alloy, 2}});

	TestFalse(TEXT("A locked project cannot spend materials"), Research->TryStart(Project, *Base, Stock));
	TestEqual(TEXT("Locked project preserves materials"), Stock->GetStock(Alloy), 2);
	auto& Levels = *LevelsProperty->ContainerPtrToValuePtr<TArray<FBaseUpgradeLevel>>(Base);
	Levels.AddDefaulted_GetRef().UnlockedResearch.Add(Project.ResearchId);
	Stock->RestoreStock({{Alloy, 1}});
	TestFalse(TEXT("Insufficient materials prevent starting"), Research->TryStart(Project, *Base, Stock));
	Stock->RestoreStock({{Alloy, 2}});
	TestTrue(TEXT("Unlocked affordable project starts"), Research->TryStart(Project, *Base, Stock));
	TestEqual(TEXT("Project consumes the materials"), Stock->GetStock(Alloy), 0);
	TestEqual(TEXT("The other base sees the same project"),
		OtherBase->GetWorld()->GetSubsystem<UPlanetResearchSubsystem>()->GetActiveResearch(), Project.ResearchId);

	Research->ApplyWorkerTicks(0);
	TestEqual(TEXT("No assigned workers means no progress"), Research->GetRemainingWorkerTicks(), 4);
	Research->ApplyWorkerTicks(3);
	TestFalse(TEXT("Partial work does not complete the project"), Research->IsCompleted(Project.ResearchId));
	const FStructProperty* ConfiguredProject = FindFProperty<FStructProperty>(Base->GetClass(), TEXT("ResearchProject"));
	if (!TestNotNull(TEXT("Configured project property"), ConfiguredProject))
	{
		return false;
	}
	*ConfiguredProject->ContainerPtrToValuePtr<FPlanetResearchProject>(Base) = Project;
	UBaseConstructionSave* Midway = NewObject<UBaseConstructionSave>();
	TArray<uint8> Bytes;
	TestTrue(TEXT("Capture the active project"), Base->CaptureConstruction(*Midway));
	TestTrue(TEXT("Serialize the active project"), UGameplayStatics::SaveGameToMemory(Midway, Bytes));
	Research->ApplyWorkerTicks(1);
	const UBaseConstructionSave* Reopened = Cast<UBaseConstructionSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (!TestNotNull(TEXT("Reopen the serialized checkpoint"), Reopened))
	{
		return false;
	}
	Midway->PlanetResearch.RemainingWorkerTicks = 0;
	TestFalse(TEXT("An active project without work rejects the checkpoint"), Base->RestoreConstruction(*Midway));
	TestTrue(TEXT("Malformed checkpoint leaves completed research intact"), Research->IsCompleted(Project.ResearchId));
	TestTrue(TEXT("Reopen a checkpoint with one worker tick left"), Base->RestoreConstruction(*Reopened));
	TestEqual(TEXT("Resume uses the original remaining work"), Research->GetRemainingWorkerTicks(), 1);
	TestFalse(TEXT("Completion was not yet present in the snapshot"), Research->IsCompleted(Project.ResearchId));
	TestEqual(TEXT("Restoring does not charge materials again"), Stock->GetStock(Alloy), 0);
	Research->ApplyWorkerTicks(1);
	UBaseConstructionSave* Completed = NewObject<UBaseConstructionSave>();
	TestTrue(TEXT("Capture completed research"), Base->CaptureConstruction(*Completed));
	TestTrue(TEXT("Rewind to the active project again"), Base->RestoreConstruction(*Reopened));
	TestTrue(TEXT("Restore the completed project"), Base->RestoreConstruction(*Completed));
	TestTrue(TEXT("The other base sees completion"),
		OtherBase->GetWorld()->GetSubsystem<UPlanetResearchSubsystem>()->IsCompleted(Project.ResearchId));
	Stock->RestoreStock({{Alloy, 2}});
	TestFalse(TEXT("Completed projects cannot be purchased again"), Research->TryStart(Project, *Base, Stock));
	TestEqual(TEXT("Duplicate request preserves stock"), Stock->GetStock(Alloy), 2);
	return true;
}
#endif
