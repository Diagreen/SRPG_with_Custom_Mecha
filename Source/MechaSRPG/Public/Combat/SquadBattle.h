#pragma once

#include "Combat/CombatTurnManager.h"
#include "Engine/TimerHandle.h"
#include "SquadBattle.generated.h"

class ADestructibleCover;
class AFactoryStation;
class SWidget;
class ULocalPlayer;
class UTextRenderComponent;
class UOutpostSortie;

UENUM(BlueprintType)
enum class ESquadBattleResult : uint8
{
	InProgress,
	AlliesWin,
	EnemiesWin,
	Draw
};

UCLASS()
class MECHASRPG_API ASquadBattle : public ACombatTurnManager
{
	GENERATED_BODY()

public:
	ASquadBattle();

	UFUNCTION(BlueprintPure, Category = "Squad Combat")
	ESquadBattleResult GetBattleResult() const { return Result; }

	UFUNCTION(BlueprintPure, Category = "Squad Combat")
	ACombatUnit* GetSelectedTarget() const;

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool SelectNextTarget();

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool SelectNextAlly();

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool TryPlayerAttack(FName Mount);

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool TryPlayerAttackCover();

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool TryPlayerReserveReaction();

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool TryPlayerMove(FVector2D Direction);

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool TryEndPlayerTurn();

	UFUNCTION(BlueprintCallable, Category = "Squad Combat")
	bool TryReturnToOutpost();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual bool ShouldStartCombatOnBeginPlay() const override { return false; }

private:
	UFUNCTION()
	void HandleUnitDisabled(ACombatUnit* Unit);

	void EnterActiveTurn();
	void ExecuteEnemyTurn();
	bool TryEnemyApproach(ACombatUnit& Active, const ACombatUnit* Target = nullptr);
	bool AdvanceSquadTurn();
	bool CheckBattleResult();
	void ShowBattleResult(const TCHAR* ReturnInstruction, bool bRewardsDelivered = false);
	bool IsPlayerTurn() const;
	void AttachReadout(ULocalPlayer* LocalPlayer);
	void UpdateReadout(const TCHAR* Status = TEXT(""));
	void CycleTargetFromInput();
	void CycleAllyFromInput();
	UOutpostSortie* GetOutpostSortie() const;
	void EndTurnFromInput();
	void AttackLeft();
	void AttackRight();
	void AttackBody();
	void AttackCover();
	void AttackWeapon();
	void ReserveReactionFromInput();
	void MoveFromInput(FVector2D Direction);

	UPROPERTY(EditInstanceOnly, Category = "Squad Combat")
	TArray<FCombatTurnEntry> Allies;

	UPROPERTY(EditInstanceOnly, Category = "Squad Combat")
	TArray<FCombatTurnEntry> Enemies;

	UPROPERTY(EditInstanceOnly, Category = "Squad Combat")
	TObjectPtr<ADestructibleCover> BattlefieldCover;

	UPROPERTY(EditInstanceOnly, Category = "Squad Combat|Rewards")
	TObjectPtr<AFactoryStation> RewardStation;

	UPROPERTY(EditInstanceOnly, Category = "Squad Combat|Rewards")
	TMap<FName, int32> VictoryRewards;

	UPROPERTY(EditInstanceOnly, Category = "Squad Combat")
	FText MissionTitle;

	UPROPERTY(VisibleAnywhere, Category = "Squad Combat")
	TObjectPtr<UTextRenderComponent> Readout;

	TWeakObjectPtr<ULocalPlayer> ReadoutPlayer;
	TSharedPtr<SWidget> ViewportReadout;
	FTimerHandle EnemyTimer;
	int32 SelectedEnemyIndex = INDEX_NONE;
	ESquadBattleResult Result = ESquadBattleResult::InProgress;
};
