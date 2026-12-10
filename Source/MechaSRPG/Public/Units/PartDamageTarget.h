#pragma once

#include "Units/CombatUnit.h"
#include "PartDamageTarget.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

// Place one target in a test map, or summon it during standalone play.
UCLASS()
class MECHASRPG_API APartDamageTarget : public ACombatUnit
{
	GENERATED_BODY()

public:
	APartDamageTarget();
	static const FName LeftMount;
	static const FName RightMount;
	static const FName BodyMount;
	static FName ResolveTrainingMount(const ACombatUnit* Target, FName Mount);

protected:
	virtual void BeginPlay() override;
	virtual void OnAssemblyChanged() override;
	virtual void OnPartHealthChanged(FName PartId, int32 CurrentHP) override;

private:
	void HitLeft();
	void HitRight();
	void FireAt(FName Mount);
	void UpdateDisplay();

	UPROPERTY(VisibleAnywhere, Category = "Training")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category="Training")
	TObjectPtr<UStaticMeshComponent> LeftArm;

	UPROPERTY(VisibleAnywhere, Category="Training")
	TObjectPtr<UStaticMeshComponent> RightArm;

	UPROPERTY(VisibleAnywhere, Category="Training")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditDefaultsOnly, Category="Training", meta=(ClampMin="1"))
	int32 DamagePerHit = 10;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	bool bEnableDirectTrainingInput = true;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	FName LeftTrainingMount;

	UPROPERTY(EditInstanceOnly, Category = "Training")
	FName RightTrainingMount;
};
