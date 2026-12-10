#pragma once

#include "Combat/CombatTurnManager.h"
#include "CombatTurnTraining.generated.h"

class APartDamageTarget;
class UCurveFloat;
class UTextRenderComponent;

UCLASS()
class MECHASRPG_API ACombatTurnTraining : public ACombatTurnManager
{
	GENERATED_BODY()

public:
	ACombatTurnTraining();

	// Returns true when an attack was attempted, even if the shot missed.
	UFUNCTION(BlueprintCallable, Category = "Training")
	bool TryAttackMount(FName Mount);

	UFUNCTION(BlueprintCallable, Category = "Training")
	bool TryMoveDirection(FVector2D Direction);

	UFUNCTION(BlueprintCallable, Category = "Training")
	void FinishTrainingTurn();

protected:
	virtual void BeginPlay() override;

private:
	void AttackLeft();
	void AttackRight();
	void MoveByDirection(FVector2D Direction);
	void UpdateReadout(const TCHAR* Feedback = TEXT(""));

	UPROPERTY(EditInstanceOnly, Category = "Training")
	TObjectPtr<APartDamageTarget> UnitA;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	TObjectPtr<APartDamageTarget> UnitB;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1"))
	int32 AttackCost = 1;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1"))
	int32 DamagePerHit = 10;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1", Units = "cm"))
	float AttackRange = 600.0f;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "0", ClampMax = "1"))
	float BaseHitChance = 1.0f;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	TObjectPtr<UCurveFloat> ElevationHitPenalty;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1"))
	int32 MoveCost = 1;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1", Units = "cm"))
	float MoveDistance = 150.0f;

	UPROPERTY(VisibleAnywhere, Category = "Training")
	TObjectPtr<UTextRenderComponent> Readout;
};
