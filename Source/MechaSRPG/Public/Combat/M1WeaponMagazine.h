#pragma once

#include "CoreMinimal.h"

struct FM1WeaponMagazine
{
	explicit FM1WeaponMagazine(int32 Capacity = 0)
		: Ammo(FMath::Max(0, Capacity))
	{
	}

	int32 GetAmmo() const { return Ammo; }
	int32 GetShotsUsed(int32 Turn) const { return Turn == LastShotTurn ? ShotsUsed : 0; }

	bool TryFireReaction()
	{
		if (Ammo <= 0)
		{
			return false;
		}
		--Ammo;
		return true;
	}

	bool TryFire(int32 Turn, int32 MaxShotsPerTurn)
	{
		if (Turn <= 0 || Ammo <= 0 || GetShotsUsed(Turn) >= MaxShotsPerTurn)
		{
			return false;
		}

		ShotsUsed = GetShotsUsed(Turn) + 1;
		LastShotTurn = Turn;
		--Ammo;
		return true;
	}

private:
	int32 Ammo;
	int32 LastShotTurn = 0;
	int32 ShotsUsed = 0;
};
