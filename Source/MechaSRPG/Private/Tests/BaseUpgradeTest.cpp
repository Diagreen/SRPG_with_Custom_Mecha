#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/BaseConstructionSave.h"
#include "Outpost/BaseFacilityDefinition.h"
#include "Production/ResourceInventoryComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseUpgradeTest, "MechaSRPG.Base.Upgrade.MaterialsAndUnlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseUpgradeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ABaseConstructionCoordinator* Base = World->SpawnActor<ABaseConstructionCoordinator>();
	const FArrayProperty* LevelsProperty = FindFProperty<FArrayProperty>(Base->GetClass(), TEXT("UpgradeLevels"));
	if (!TestNotNull(TEXT("Tier data property"), LevelsProperty))
	{
		return false;
	}
	auto& Levels = *LevelsProperty->ContainerPtrToValuePtr<TArray<FBaseUpgradeLevel>>(Base);
	Levels.SetNum(3);
	const FName Alloy(TEXT("Alloy"));
	const FName Research(TEXT("ImprovedPower"));
	Levels[1].InfrastructureGradeCap = 2;
	Levels[1].MaterialCost.Add(Alloy, 2);
	Levels[1].UnlockedResearch.Add(Research);
	Levels[2].InfrastructureGradeCap = 3;
	Levels[2].MaterialCost.Add(Alloy, 3);
	UResourceInventoryComponent* Stock = NewObject<UResourceInventoryComponent>(Base);
	UBaseFacilityDefinition* Facility = NewObject<UBaseFacilityDefinition>();
	Facility->InfrastructureGrade = 2;

	TestFalse(TEXT("Grade two blocked at level one"), Base->RegisterFacility(FGuid::NewGuid(), Facility));
	TestFalse(TEXT("Research locked before upgrade"), Base->IsResearchUnlocked(Research));
	TestTrue(TEXT("Seed one alloy"), Stock->RestoreStock({{Alloy, 1}}));
	TestFalse(TEXT("Insufficient alloy blocks upgrade"), Base->TryUpgrade(Stock));
	TestEqual(TEXT("Failed upgrade preserves stock"), Stock->GetStock(Alloy), 1);
	TestEqual(TEXT("Failed upgrade preserves level"), Base->GetBaseLevel(), 1);
	TestTrue(TEXT("Seed five alloy"), Stock->RestoreStock({{Alloy, 5}}));
	TestTrue(TEXT("Upgrade to level two"), Base->TryUpgrade(Stock));
	TestEqual(TEXT("Upgrade consumes two alloy"), Stock->GetStock(Alloy), 3);
	TestEqual(TEXT("Grade cap rises"), Base->GetInfrastructureGradeCap(), 2);
	TestTrue(TEXT("Research becomes available"), Base->IsResearchUnlocked(Research));

	UBaseConstructionSave* Save = NewObject<UBaseConstructionSave>();
	TestTrue(TEXT("Capture level two"), Base->CaptureConstruction(*Save));
	TestEqual(TEXT("Level stored"), Save->BaseLevel, 2);
	TestTrue(TEXT("Upgrade to level three"), Base->TryUpgrade(Stock));
	TestFalse(TEXT("No fourth level"), Base->TryUpgrade(Stock));
	TestTrue(TEXT("Restore level two"), Base->RestoreConstruction(*Save));
	TestEqual(TEXT("Restored grade cap"), Base->GetInfrastructureGradeCap(), 2);
	TestTrue(TEXT("Grade two can now be registered"), Base->RegisterFacility(FGuid::NewGuid(), Facility));
	return true;
}
#endif
