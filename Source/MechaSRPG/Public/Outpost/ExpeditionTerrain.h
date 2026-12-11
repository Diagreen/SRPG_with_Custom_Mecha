#pragma once

#include "CoreMinimal.h"

enum class EExpeditionTerrain : uint8
{
	Basin,
	Ridge
};

struct FExpeditionTerrainSample
{
	double Elevation = 0.0;
	double Resources = 0.0;
	EExpeditionTerrain Terrain = EExpeditionTerrain::Basin;
};

// Coordinates are normalized planet positions. The caller chooses where to sample.
class MECHASRPG_API FExpeditionTerrain
{
public:
	explicit FExpeditionTerrain(int32 InSeed) : Seed(InSeed) {}
	FExpeditionTerrainSample Sample(const FVector2D& Position) const;

private:
	int32 Seed;
};

enum class EExpeditionSiteKind : uint8
{
	MainBase,
	Settlement,
	Encounter
};

struct FExpeditionSite
{
	FName Id;
	FVector2D Position;
	EExpeditionSiteKind Kind;
};

// The first expedition scenario uses authored sites independently of the planet seed.
MECHASRPG_API TConstArrayView<FExpeditionSite> GetExpeditionTestSites();

MECHASRPG_API FName ExpeditionEncounterMap(EExpeditionTerrain Terrain);
MECHASRPG_API bool IsExpeditionEncounterSite(FName SiteId);
