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
	bool Start(bool bEnableEnemyCommand = false, int32 CommandPointsPerTurn = 3);
	void Stop();
	bool TryCompletePhase(EFactionTurnPhase ExpectedPhase, int32 ExpectedTurnNumber);
	bool TryIssueAllyCommand(FName UnitId);
	double GetRemainingCommandPoints() const { return RemainingCommandPoints; }
	double GetCommandedMovementMultiplier(FName UnitId) const;
	bool HasIssuedCommand(FName UnitId) const { return AllyCommands.Contains(UnitId); }

	EFactionTurnPhase GetPhase() const { return Phase; }
	int32 GetTurnNumber() const { return TurnNumber; }

private:
	EFactionTurnPhase Phase = EFactionTurnPhase::Inactive;
	int32 TurnNumber = 0;
	bool bEnemyCommandEnabled = false;
	int32 BaseCommandPoints = 0;
	double RemainingCommandPoints = 0.0;
	TMap<FName, int32> AllyCommands;
};
