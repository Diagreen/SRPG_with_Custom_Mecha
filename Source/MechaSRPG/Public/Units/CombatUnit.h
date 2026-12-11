#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatUnit.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UAssemblyDefinition;
class UPartDefinition;
class UPilotDefinition;
class ACombatUnit;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCombatUnitDisabledSignature, ACombatUnit*, Unit);

UCLASS(Blueprintable)
class MECHASRPG_API ACombatUnit : public AActor
{
	GENERATED_BODY()

public:
	ACombatUnit();

	// The turn controller supplies the calculated budget for this unit.
	void BeginTurn(int32 ActionPointBudget);

	int32 GetTurnActionPointBudget(int32 BaseBudget) const;
	const UPilotDefinition* GetPilot() const { return Pilot.Get(); }
	bool TryAssignPilot(UPilotDefinition* NewPilot);

	// A loadout can only be replaced before this unit enters combat or takes damage.
	bool TryEquipAssembly(const UAssemblyDefinition* Assembly);
	const UPartDefinition* GetEquippedPart(FName MountId) const { return EquippedParts.FindRef(MountId).Get(); }

	void ResetForTraining();

	UFUNCTION(BlueprintPure, Category = "Combat|Action Points")
	int32 GetActionPoints() const { return ActionPoints; }

	// A zero cost succeeds without spending points. Negative costs are invalid.
	UFUNCTION(BlueprintCallable, Category = "Combat|Action Points")
	bool TrySpendActionPoints(int32 Cost);

	// Returns false for a part that is not mounted.
	UFUNCTION(BlueprintPure, Category = "Combat|Parts")
	bool GetPartHealth(FName PartId, int32& CurrentHP) const;

	TArray<FName> GetLiveMountIds() const;
	FBox GetLiveMountVisualBounds(FName MountId) const;

	// Returns the actual HP removed. Zero means the hit made no change.
	UFUNCTION(BlueprintCallable, Category = "Combat|Parts")
	int32 ApplyPartDamage(FName PartId, int32 Damage);

	UFUNCTION(BlueprintPure, Category = "Combat|Parts")
	bool IsCombatDisabled() const;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Parts")
	FCombatUnitDisabledSignature OnCombatDisabled;

protected:
	virtual void PostInitializeComponents() override;
	virtual void OnAssemblyChanged() {}
	bool HasFrameVisual() const { return FrameVisual != nullptr; }
	bool HasMountVisual(FName MountId) const { return MountVisuals.Contains(MountId); }

	// Called after a hit removes HP, including the hit that destroys a part.
	virtual void OnPartHealthChanged(FName PartId, int32 CurrentHP) {}

	// Use a distinct mount ID for each part, including left and right arms.
	UPROPERTY(EditAnywhere, Category = "Combat|Parts", meta = (ClampMin = "1"))
	TMap<FName, int32> StartingPartHealth;

	UPROPERTY(EditAnywhere, Category = "Combat|Parts")
	TObjectPtr<UAssemblyDefinition> StartingAssembly;

	UPROPERTY(EditAnywhere, Category = "Combat|Pilot")
	TObjectPtr<UPilotDefinition> Pilot;

	// Leave unset for targets that are not removed from combat by mount damage.
	UPROPERTY(EditAnywhere, Category = "Combat|Parts")
	FName CriticalMount;

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Parts")
	void K2_OnPartDestroyed(FName PartId);

private:
	void RebuildAssemblyVisuals(const UAssemblyDefinition* Assembly);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FrameVisual;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UStaticMeshComponent>> MountVisuals;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<USceneComponent> UnitRoot;

	UPROPERTY(Transient)
	TMap<FName, int32> PartHealth;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UPartDefinition>> EquippedParts;

	UPROPERTY(Transient)
	int32 ActionPoints = 0;

	bool bAssemblyLocked = false;
};
