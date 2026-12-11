#pragma once

#include "Assembly/HangarSortie.h"
#include "Combat/CombatTurnManager.h"
#include "Combat/Chunks/CombatCommandSet.h"
#include "Engine/TimerHandle.h"
#include "CombatTurnTraining.generated.h"

class APartDamageTarget;
class AFactoryStation;
class AOutpostSurveyDock;
class UAssemblyDefinition;
class UAssemblyLoadoutSave;
class UCurveFloat;
class UPartDefinition;
class UPilotDefinition;
class UResourceInventoryComponent;
class UTextRenderComponent;
struct FWeaponAttackStats;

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
	bool TryAttackTrainingCover();

	UFUNCTION(BlueprintCallable, Category = "Training")
	bool TryMoveDirection(FVector2D Direction);

	UFUNCTION(BlueprintCallable, Category = "Training")
	bool TryReserveTrainingReaction();

	UFUNCTION(BlueprintCallable, Category = "Training")
	void FinishTrainingTurn();

	UFUNCTION(BlueprintCallable, Category = "Training|Assembly")
	bool TrySelectTrainingAssembly(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Training|Assembly")
	bool TrySelectTrainingPart(FName MountId, UPartDefinition* Part);

	UFUNCTION(BlueprintCallable, Category = "Training|Assembly")
	bool TryBeginTrainingCombat();

	UFUNCTION(BlueprintCallable, Category = "Training")
	bool TryPrepareNextSortie();

	UFUNCTION(BlueprintCallable, Category = "Training|Opponent")
	bool TryToggleOpponentTactics();

	bool CaptureTrainingLoadout(UAssemblyLoadoutSave& Save) const;
	bool TryRestoreTrainingLoadout(const UAssemblyLoadoutSave& Save);
	const UAssemblyDefinition* GetDeployableAssembly() const;
	UPilotDefinition* GetSortiePilot() const;
	UCombatCommandSet* GetSortieOpponentCommands() const;
	void RestoreSortieOpponentTactics(bool bAlternate);
	void RestoreSquadVictories(int64 Count);
	void SetSquadDestination(const FText& Destination);
	int64 GetSquadVictories() const { return SquadVictories; }

protected:
	virtual void BeginPlay() override;
	virtual bool ShouldStartCombatOnBeginPlay() const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnDirectReactionResolved(ACombatUnit* Shooter, ACombatUnit* Target, EDirectAttackResult Result) override;

private:
	bool IsAutomatedOpponentTurn() const;
	void ScheduleOpponentAction();
	void ExecuteOpponentAction();
	bool TryExecuteOpponentCommand(ETrainingOpponentCommand Command);
	bool MatchesOpponentRule(const FCombatCommandRule& Rule) const;
	void ToggleOpponentTacticsFromInput();
	bool TryApproachOpponent();
	void FinishPlayerTurn();
	static void DiscoverTrainingParts(const TArray<TObjectPtr<UAssemblyDefinition>>& Presets,
		TArray<TObjectPtr<UPartDefinition>>& Parts, bool bNativeCatalog);
	void InitializeHangarRoster();
	void CycleHangarMember();
	void CycleHangarPilot();
	void StoreHangarSelection();
	bool SaveHangarRoster();
	FString GetHangarStockIssue(const UAssemblyDefinition* Replacement = nullptr) const;
	void CycleTrainingAssembly(int32 Direction);
	void CycleTrainingMount(int32 Direction);
	void ToggleOpponentLoadout();
	void CycleOpponentFrame(int32 Direction);
	bool TryEquipOpponent(UAssemblyDefinition* Assembly);
	void CycleTrainingPart(int32 Direction);
	void RestoreTrainingAssembly();
	void RestoreOpponentAssembly(const UAssemblyLoadoutSave& Checkpoint);
	bool SaveTrainingAssembly() const;
	bool HasFabricatedParts(const UAssemblyDefinition& Assembly) const;
	bool IsDevelopedRegionPilotAvailable() const;
	void RefreshFabricatedPartReadout();
	APartDamageTarget* GetOpponent(const ACombatUnit* Unit) const;
	void AttackLeft();
	void AttackRight();
	void AttackBody();
	void AttackCover();
	void AttackWeapon();
	bool ResolveAttackStats(const ACombatUnit* Attacker, FWeaponAttackStats& OutStats, FName& OutWeaponMount);
	void ReserveReaction();
	void MoveByDirection(FVector2D Direction);
	void UpdateReadout(const TCHAR* Feedback = TEXT(""));
	bool ShowAttackResult(EDirectAttackResult Result, const TCHAR* HitFeedback = TEXT(""));

	UFUNCTION()
	void HandleTrainingDefeat(ACombatUnit* Unit);

	UPROPERTY(EditInstanceOnly, Category = "Training")
	TObjectPtr<APartDamageTarget> UnitA;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	TObjectPtr<APartDamageTarget> UnitB;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TArray<TObjectPtr<UAssemblyDefinition>> PlayerAssemblies;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TArray<TObjectPtr<UPartDefinition>> AvailableTrainingParts;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	FString LoadoutSaveSlot;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	FString RunSessionProfile;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	FString ExpeditionCheckpointSlot;

	FGuid ActiveRunId;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TSoftObjectPtr<UWorld> HangarCombatLevel;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TArray<TObjectPtr<UPilotDefinition>> HangarPilots;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TMap<FName, int32> HangarPartStock;

	UPROPERTY(Transient)
	TArray<FHangarMember> HangarRoster;

	int32 SelectedHangarMember = 0;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TObjectPtr<AFactoryStation> FabricatedPartStock;

	UPROPERTY(EditInstanceOnly, Category = "Training|Assembly")
	TArray<FName> FabricatedPartIds;

	UPROPERTY(EditInstanceOnly, Category = "Training|Pilot")
	TObjectPtr<AOutpostSurveyDock> PilotUnlockDock;

	UPROPERTY(EditInstanceOnly, Category = "Training|Pilot")
	TObjectPtr<UPilotDefinition> DevelopedRegionPilot;

	UPROPERTY(EditInstanceOnly, Category = "Training|Rewards")
	TMap<FName, int32> VictoryRewards;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	bool bAllowRepeatSorties = false;

	UPROPERTY(Transient)
	TObjectPtr<UAssemblyDefinition> SelectedAssembly;

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<UAssemblyDefinition>> AlliedDraftsByMemberAndPreset;

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UAssemblyDefinition>> OpponentDraftsByPreset;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	TObjectPtr<ADestructibleCover> TrainingCover;

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent")
	bool bAutomateUnitB = false;

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent")
	TObjectPtr<UCombatCommandSet> OpponentCommandSet;

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent")
	bool bAllowOpponentTacticsSelection = false;

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent")
	TArray<ETrainingOpponentCommand> OpponentCommands{
		ETrainingOpponentCommand::AttackBody,
		ETrainingOpponentCommand::ApproachOpponent,
		ETrainingOpponentCommand::ReserveReaction
	};

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent", meta = (ClampMin = "0.05", Units = "s"))
	float OpponentActionDelay = 0.35f;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1"))
	int32 AttackCost = 1;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1"))
	int32 DamagePerHit = 10;

	UPROPERTY(EditInstanceOnly, Category = "Training", meta = (ClampMin = "1", Units = "cm"))
	float AttackRange = 600.0f;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	FName TrainingWeaponMount;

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

	UPROPERTY(Transient)
	TObjectPtr<APartDamageTarget> Winner;

	bool bVictoryRewardsDeposited = false;
	FTransform UnitAStart;
	FTransform UnitBStart;

	EDirectAttackResult LastReactionResult = EDirectAttackResult::InvalidAttack;
	FTimerHandle OpponentActionTimer;
	bool bSelectingAssembly = false;
	bool bUseAlternateOpponentTactics = false;
	int64 SquadVictories = 0;
	FText SquadDestination;
	int32 SelectedAssemblyIndex = INDEX_NONE;
	int32 SelectedMountIndex = INDEX_NONE;

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent")
	TArray<TObjectPtr<UAssemblyDefinition>> OpponentFrames;

	UPROPERTY(EditInstanceOnly, Category = "Training|Opponent")
	TArray<TObjectPtr<UPartDefinition>> OpponentParts;

	UPROPERTY(Transient)
	TObjectPtr<UAssemblyDefinition> OpponentAssembly;

	int32 OpponentFrameIndex = INDEX_NONE;
	int32 OpponentMountIndex = 0;
	bool bEditingOpponent = false;
	TWeakObjectPtr<UResourceInventoryComponent> ObservedPartsStock;
};
