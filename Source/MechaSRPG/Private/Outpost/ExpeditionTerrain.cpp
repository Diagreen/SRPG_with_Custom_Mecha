#include "Outpost/ExpeditionTerrain.h"

namespace
{
	double SampleVertex(uint32 Seed, uint32 X, uint32 Y)
	{
		uint32 Hash = Seed ^ (X * 0x9e3779b9u) ^ (Y * 0x85ebca6bu);
		Hash ^= Hash >> 16;
		Hash *= 0x7feb352du;
		Hash ^= Hash >> 15;
		Hash *= 0x846ca68bu;
		Hash ^= Hash >> 16;
		return static_cast<double>(Hash) / static_cast<double>(MAX_uint32);
	}

	double SampleField(uint32 Seed, const FVector2D& Position, int32 Frequency)
	{
		const FVector2D Scaled = Position * Frequency;
		const int32 X = FMath::FloorToInt(Scaled.X);
		const int32 Y = FMath::FloorToInt(Scaled.Y);
		const double AlphaX = FMath::SmoothStep(0.0, 1.0, Scaled.X - X);
		const double AlphaY = FMath::SmoothStep(0.0, 1.0, Scaled.Y - Y);
		const double Top = FMath::Lerp(SampleVertex(Seed, X, Y), SampleVertex(Seed, X + 1, Y), AlphaX);
		const double Bottom = FMath::Lerp(SampleVertex(Seed, X, Y + 1), SampleVertex(Seed, X + 1, Y + 1), AlphaX);
		return FMath::Lerp(Top, Bottom, AlphaY);
	}

	double Normalize(double Value)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.0, 1.0) : 0.0;
	}
}

FExpeditionTerrainSample FExpeditionTerrain::Sample(const FVector2D& Position) const
{
	const FVector2D Point(Normalize(Position.X), Normalize(Position.Y));
	const uint32 SeedBits = static_cast<uint32>(Seed);
	const double Elevation = FMath::Lerp(SampleField(SeedBits, Point, 6), SampleField(SeedBits ^ 0x3c6ef372u, Point, 17), 0.24);
	const double Resources = SampleField(SeedBits ^ 0xa54ff53au, Point, 11);
	const EExpeditionTerrain Terrain = Elevation >= 0.58 ? EExpeditionTerrain::Ridge : EExpeditionTerrain::Basin;
	return {Elevation, Resources, Terrain};
}


TConstArrayView<FExpeditionSite> GetExpeditionTestSites()
{
	static const FExpeditionSite Sites[] = {
		{TEXT("MainBase"), FVector2D(0.16, 0.76), EExpeditionSiteKind::MainBase},
		{TEXT("WestSettlement"), FVector2D(0.32, 0.21), EExpeditionSiteKind::Settlement},
		{TEXT("EastSettlement"), FVector2D(0.78, 0.36), EExpeditionSiteKind::Settlement},
		{TEXT("CentralEncounter"), FVector2D(0.48, 0.55), EExpeditionSiteKind::Encounter},
		{TEXT("NorthEncounter"), FVector2D(0.63, 0.26), EExpeditionSiteKind::Encounter},
	};
	return MakeArrayView(Sites);
}

FName ExpeditionEncounterMap(EExpeditionTerrain Terrain)
{
	return Terrain == EExpeditionTerrain::Ridge
		? FName(TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionRidge"))
		: FName(TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionBasin"));
}

bool IsExpeditionEncounterSite(FName SiteId)
{
	for (const FExpeditionSite& Site : GetExpeditionTestSites())
	{
		if (Site.Id == SiteId && Site.Kind == EExpeditionSiteKind::Encounter)
		{
			return true;
		}
	}
	return false;
}
