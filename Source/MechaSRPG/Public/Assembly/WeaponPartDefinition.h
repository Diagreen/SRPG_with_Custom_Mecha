#pragma once

#include "Assembly/PartDefinition.h"
#include "WeaponPartDefinition.generated.h"

USTRUCT(BlueprintType)
struct FWeaponAttackStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 ActionPointCost = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 Damage = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1", Units = "cm"))
	float Range = 600.0f;
};

UCLASS(BlueprintType)
class MECHASRPG_API UWeaponPartDefinition : public UPartDefinition
{
	GENERATED_BODY()

public:
	UWeaponPartDefinition() { Slot = EPartSlot::Weapon; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FWeaponAttackStats AttackStats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0"))
	int32 M1AmmoCapacity = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0"))
	int32 M1ShotsPerTurn = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0"))
	int32 M1ReactionsPerMovement = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0", Units = "cm"))
	float M1SuppressionCm = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1")
	bool bM1IndirectFire = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0", ClampMax = "90"))
	float M1MaxElevationDegrees = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0", Units = "cm"))
	float M1ArcRiseCm = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|M1", meta = (ClampMin = "0", ClampMax = "1"))
	float M1BaseHitChance = 0.85f;
};
