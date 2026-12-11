#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Outpost/ExpeditionTerrain.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExpeditionTerrainTest, "MechaSRPG.Expedition.SeededTerrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FExpeditionTerrainTest::RunTest(const FString& Parameters)
{
	const FExpeditionTerrain First(24);
	const FExpeditionTerrain SameSeed(24);
	const FExpeditionTerrain OtherSeed(-381);
	bool bHeightVariesWithSeed = false;
	bool bResourcesVaryWithSeed = false;
	bool bBasinFound = false;
	bool bRidgeFound = false;
	for (int32 Index = 0; Index <= 64; ++Index)
	{
		const FVector2D Point((Index % 9) / 8.0, (Index / 9) / 8.0);
		const FExpeditionTerrainSample Sample = First.Sample(Point);
		SameSeed.Sample(FVector2D(1.0, 1.0) - Point);
		const FExpeditionTerrainSample Replay = SameSeed.Sample(Point);
		const FExpeditionTerrainSample Other = OtherSeed.Sample(Point);
		TestTrue(TEXT("Same coordinate and seed reproduce all properties"),
			Sample.Elevation == Replay.Elevation && Sample.Resources == Replay.Resources && Sample.Terrain == Replay.Terrain);
		TestTrue(TEXT("Elevation and resource density are normalized"),
			Sample.Elevation >= 0.0 && Sample.Elevation <= 1.0 && Sample.Resources >= 0.0 && Sample.Resources <= 1.0);
		bHeightVariesWithSeed |= Sample.Elevation != Other.Elevation;
		bResourcesVaryWithSeed |= Sample.Resources != Other.Resources;
		bBasinFound |= Sample.Terrain == EExpeditionTerrain::Basin;
		bRidgeFound |= Sample.Terrain == EExpeditionTerrain::Ridge;
	}

	TestTrue(TEXT("A different seed changes elevation"), bHeightVariesWithSeed);
	TestTrue(TEXT("A different seed changes resources"), bResourcesVaryWithSeed);
	TestTrue(TEXT("Both arena terrain types occur"), bBasinFound && bRidgeFound);
	const FExpeditionTerrainSample LeftEdge = First.Sample(FVector2D(0.0, 0.5));
	TestEqual(TEXT("Samples outside the map clamp to its edge"), First.Sample(FVector2D(-10.0, 0.5)).Elevation, LeftEdge.Elevation);
	TestEqual(TEXT("Basin chooses the basin encounter"), ExpeditionEncounterMap(EExpeditionTerrain::Basin),
		FName(TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionBasin")));
	TestEqual(TEXT("Ridge chooses the ridge encounter"), ExpeditionEncounterMap(EExpeditionTerrain::Ridge),
		FName(TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionRidge")));
	const TConstArrayView<FExpeditionSite> Sites = GetExpeditionTestSites();
	TSet<FName> SiteIds;
	for (const FExpeditionSite& Site : Sites)
	{
		TestFalse(TEXT("Authored sites have unique IDs"), SiteIds.Contains(Site.Id));
		SiteIds.Add(Site.Id);
		TestTrue(TEXT("Authored sites lie inside the planet"), Site.Position.X >= 0.0 && Site.Position.X <= 1.0
			&& Site.Position.Y >= 0.0 && Site.Position.Y <= 1.0);
	}
	TestEqual(TEXT("The scenario contains five fixed sites"), Sites.Num(), 5);
	return true;
}
#endif
