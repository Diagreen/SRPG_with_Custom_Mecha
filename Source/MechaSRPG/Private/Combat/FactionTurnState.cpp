#include "Combat/FactionTurnState.h"

bool FFactionTurnState::Start(bool bEnableEnemyCommand, int32 CommandPointsPerTurn)
{
	if (Phase != EFactionTurnPhase::Inactive || CommandPointsPerTurn < 0)
	{
		return false;
	}
	bEnemyCommandEnabled = bEnableEnemyCommand;
	BaseCommandPoints = CommandPointsPerTurn;
	RemainingCommandPoints = BaseCommandPoints;
	TurnNumber = 1;
	Phase = EFactionTurnPhase::AllyCommand;
	return true;
}

void FFactionTurnState::Stop()
{
	Phase = EFactionTurnPhase::Inactive;
	TurnNumber = 0;
	bEnemyCommandEnabled = false;
	BaseCommandPoints = 0;
	RemainingCommandPoints = 0.0;
	AllyCommands.Reset();
}

bool FFactionTurnState::TryIssueAllyCommand(FName UnitId)
{
	if (Phase != EFactionTurnPhase::AllyCommand || UnitId.IsNone() || RemainingCommandPoints < 1.0)
	{
		return false;
	}
	RemainingCommandPoints -= 1.0;
	++AllyCommands.FindOrAdd(UnitId);
	return true;
}

double FFactionTurnState::GetCommandedMovementMultiplier(FName UnitId) const
{
	const int32 Issued = AllyCommands.FindRef(UnitId);
	return Issued > 0 ? FMath::Pow(0.5, static_cast<double>(Issued - 1)) : 1.0;
}

bool FFactionTurnState::TryCompletePhase(EFactionTurnPhase ExpectedPhase, int32 ExpectedTurnNumber)
{
	if (Phase != ExpectedPhase || TurnNumber != ExpectedTurnNumber)
	{
		return false;
	}

	switch (Phase)
	{
	case EFactionTurnPhase::AllyCommand:
		Phase = EFactionTurnPhase::AllyAutomatic;
		return true;
	case EFactionTurnPhase::AllyAutomatic:
		Phase = bEnemyCommandEnabled ? EFactionTurnPhase::EnemyCommand : EFactionTurnPhase::EnemyAutomatic;
		return true;
	case EFactionTurnPhase::EnemyCommand:
		Phase = EFactionTurnPhase::EnemyAutomatic;
		return true;
	case EFactionTurnPhase::EnemyAutomatic:
		if (TurnNumber == MAX_int32)
		{
			return false;
		}
		++TurnNumber;
		RemainingCommandPoints = BaseCommandPoints + RemainingCommandPoints * 0.5;
		AllyCommands.Reset();
		Phase = EFactionTurnPhase::AllyCommand;
		return true;
	case EFactionTurnPhase::Inactive:
		return false;
	}
	return false;
}
