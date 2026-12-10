#pragma once

#include "CoreMinimal.h"

enum class EFactionTurnPhase : uint8
{
	Inactive,
	AllyCommand,
	AllyAutomatic,
	EnemyCommand,
	EnemyAutomatic
};

class MECHASRPG_API FFactionTurnState
{
public:
	bool Start(bool bEnableEnemyCommand = false);
	void Stop();
	bool TryCompletePhase(EFactionTurnPhase ExpectedPhase, int32 ExpectedTurnNumber);

	EFactionTurnPhase GetPhase() const { return Phase; }
	int32 GetTurnNumber() const { return TurnNumber; }

private:
	EFactionTurnPhase Phase = EFactionTurnPhase::Inactive;
	int32 TurnNumber = 0;
	bool bEnemyCommandEnabled = false;
};
