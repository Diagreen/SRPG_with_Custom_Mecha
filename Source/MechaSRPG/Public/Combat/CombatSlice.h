#pragma once

#include "Combat/FactionTurnState.h"
#include "Combat/M1WeaponMagazine.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "CombatSlice.generated.h"

class UTextRenderComponent;
class ULineBatchComponent;
class ACombatUnit;
class UWeaponPartDefinition;
class UM1CommandSet;
class STextBlock;
class SWidget;
struct FKey;

UCLASS()
class MECHASRPG_API ACombatSlice : public AActor
{
	GENERATED_BODY()

public:
	ACombatSlice();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FNativeOrganCombatTest;
	friend class FNativeOrganApproachTest;
#endif

	void EndAllyCommand();
	void IssueAllyCommand(FKey Key);
	void MoveSelectedAlly();
	void SelectNextEnemy();
	void CycleTargetMount();
	void FireSelectedAlly();
	const UWeaponPartDefinition* FindReadyWeapon(const ACombatUnit& Shooter, const ACombatUnit& Target) const;
	void ResolveReactions(ACombatUnit& Mover, const TArray<TObjectPtr<ACombatUnit>>& Opponents);
	int32 ResolveShotDamage(const ACombatUnit& Shooter, ACombatUnit& Target, const UWeaponPartDefinition& Weapon, FName TargetMount = FName(TEXT("Body"))) const;
	void StopMovement();
	void BeginAutomaticPhase();
	void RunNextAutomaticUnit();
	void FinishAutomaticUnit();
	void ScheduleAutomaticUnit();
	ACombatUnit* FindAutomaticTarget(const ACombatUnit& Unit, bool bRequireShot) const;
	const TArray<TObjectPtr<ACombatUnit>>& GetAutomaticOpponents() const;
	void ShowPhase();
	void CreateCombatHud();
	void SetCombatHudText(const FText& Text);

	TSharedPtr<SWidget> CombatHud;
	TSharedPtr<STextBlock> CombatHudText;
	int32 RefreshReactionPreview();
	double GetLiveSensorRange(const ACombatUnit& Shooter) const;
	bool UpdateEncounterResult(bool bTurnEnded = false);

	UPROPERTY(VisibleAnywhere, Category = "Combat Slice")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(VisibleAnywhere, Category = "Combat Slice")
	TObjectPtr<ULineBatchComponent> ReactionPreview;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0.1"))
	float PreviewPhaseSeconds = 0.8f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0"))
	int32 CommandPointsPerTurn = 3;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice")
	TArray<TObjectPtr<ACombatUnit>> Allies;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice|Expedition")
	TObjectPtr<ACombatUnit> ExpeditionCarrier;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice")
	TArray<TObjectPtr<ACombatUnit>> Enemies;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice")
	TObjectPtr<UM1CommandSet> AllyCommands;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice")
	TObjectPtr<UM1CommandSet> EnemyCommands;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0.01", ClampMax = "1"))
	float AutomaticAllyEffectiveness = 0.8f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "1"))
	float BaseMovementCm = 600.0f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "1"))
	float MovementSpeedCmPerSecond = 280.0f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0", Units = "cm"))
	float FallbackSensorRangeCm = 720.0f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0"))
	float UphillPenaltyPerMeter = 0.1f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0"))
	float DownhillBonusPerMeter = 0.1f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0"))
	int32 DefenseTargetTurns = 0;

	FFactionTurnState Turns;
	int32 EncounterTurnLimit = 5;
	FName HangarReturnMap;
	FName PendingExpeditionVictory;
	bool bPendingExpeditionRetreat = false;
	bool TrySaveExpeditionResult();
	bool bHangarResultReady = false;
	FTimerHandle PhaseTimer;
	TWeakObjectPtr<ACombatUnit> SelectedAlly;
	TWeakObjectPtr<ACombatUnit> AutomaticUnit;
	TArray<TWeakObjectPtr<ACombatUnit>> AutomaticQueue;
	int32 AutomaticIndex = 0;
	TSet<TWeakObjectPtr<ACombatUnit>> HoldingUnits;
	FVector MoveDestination = FVector::ZeroVector;
	double MovementRemainingCm = 0.0;
	bool bApproachingForShot = false;
	int32 SelectedEnemyIndex = 0;
	FName SelectedTargetMount = TEXT("Body");
	TMap<TWeakObjectPtr<ACombatUnit>, FM1WeaponMagazine> Magazines;
	TMap<TWeakObjectPtr<ACombatUnit>, int32> MovementReactionCounts;
	TSet<TWeakObjectPtr<ACombatUnit>> ObservingMovers;
};
