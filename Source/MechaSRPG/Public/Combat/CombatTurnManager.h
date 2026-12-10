#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatTurnManager.generated.h"

class ACombatUnit;
class UCurveFloat;

UENUM(BlueprintType)
enum class EDirectAttackResult : uint8
{
	Hit,
	InvalidAttack,
	InvalidMount,
	OutOfRange,
	Blocked,
	InsufficientActionPoints,
	Miss
};

UENUM(BlueprintType)
enum class ECombatMoveResult : uint8
{
	Moved,
	InvalidMove,
	OutOfRange,
	Blocked,
	Unsupported,
	InsufficientActionPoints
};

USTRUCT(BlueprintType)
struct FCombatTurnEntry
{
	GENERATED_BODY()

	FCombatTurnEntry() = default;
	FCombatTurnEntry(ACombatUnit* InUnit, int32 InActionPointBudget)
		: Unit(InUnit), ActionPointBudget(InActionPointBudget)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Turns")
	TObjectPtr<ACombatUnit> Unit = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Turns", meta = (ClampMin = "0"))
	int32 ActionPointBudget = 0;
};

UCLASS(Blueprintable)
class MECHASRPG_API ACombatTurnManager : public AActor
{
	GENERATED_BODY()

public:
	ACombatTurnManager();

	// Entries are activated in authoring order. The first occurrence of a unit wins.
	UFUNCTION(BlueprintCallable, Category = "Combat|Turns")
	bool StartCombat(const TArray<FCombatTurnEntry>& Roster);

	UFUNCTION(BlueprintPure, Category = "Combat|Turns")
	ACombatUnit* GetActiveUnit() const;

	UFUNCTION(BlueprintCallable, Category = "Combat|Turns")
	bool TrySpendActiveUnitActionPoints(ACombatUnit* Unit, int32 Cost);

	// Range is measured between actor origins in world units. Visibility-blocking geometry stops the attack.
	UFUNCTION(BlueprintCallable, Category = "Combat|Attacks")
	EDirectAttackResult TryDirectAttack(ACombatUnit* Attacker, ACombatUnit* Defender, FName Mount, int32 Cost, int32 Damage,
		float MaxRange, float BaseHitChance = 1.0f, const UCurveFloat* ElevationPenalty = nullptr);

	// The curve maps positive defender height above the attacker (cm) to an absolute penalty in [0, 1].
	UFUNCTION(BlueprintPure, Category = "Combat|Attacks")
	static float CalculateDirectHitChance(float BaseHitChance, float TargetHeightDelta, const UCurveFloat* ElevationPenalty);

	// Moves along a straight, level path. The destination must have supporting ground.
	UFUNCTION(BlueprintCallable, Category = "Combat|Movement")
	ECombatMoveResult TryMoveUnit(ACombatUnit* Unit, FVector Destination, int32 Cost, float MaxDistance);

	UFUNCTION(BlueprintCallable, Category = "Combat|Turns")
	bool AdvanceTurn();

	UFUNCTION(BlueprintCallable, Category = "Combat|Turns")
	void EndCombat();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// A placed scenario can start combat by filling this array in the editor.
	UPROPERTY(EditInstanceOnly, Category = "Combat|Turns")
	TArray<FCombatTurnEntry> StartingRoster;

	UPROPERTY(Transient)
	TArray<FCombatTurnEntry> TurnOrder;

	int32 ActiveIndex = INDEX_NONE;
};
