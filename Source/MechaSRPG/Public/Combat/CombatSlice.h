#pragma once

#include "Combat/FactionTurnState.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "CombatSlice.generated.h"

class UTextRenderComponent;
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

private:
	void EndAllyCommand();
	void IssuePreviewCommand(FKey Key);
	void CompleteAutomaticPhase(EFactionTurnPhase ExpectedPhase, int32 ExpectedTurn);
	void ShowPhase();

	UPROPERTY(VisibleAnywhere, Category = "Combat Slice")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0.1"))
	float PreviewPhaseSeconds = 0.8f;

	UPROPERTY(EditInstanceOnly, Category = "Combat Slice", meta = (ClampMin = "0"))
	int32 CommandPointsPerTurn = 3;

	FFactionTurnState Turns;
	FTimerHandle PhaseTimer;
};
