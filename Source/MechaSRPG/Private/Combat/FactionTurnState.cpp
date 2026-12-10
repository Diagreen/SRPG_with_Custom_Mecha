#include "Combat/FactionTurnState.h"

bool FFactionTurnState::Start(bool bEnableEnemyCommand)
{
	if (Phase != EFactionTurnPhase::Inactive)
	{
		return false;
	}
	bEnemyCommandEnabled = bEnableEnemyCommand;
	TurnNumber = 1;
	Phase = EFactionTurnPhase::AllyCommand;
	return true;
}

void FFactionTurnState::Stop()
{
	Phase = EFactionTurnPhase::Inactive;
	TurnNumber = 0;
	bEnemyCommandEnabled = false;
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
		Phase = EFactionTurnPhase::AllyCommand;
		return true;
	case EFactionTurnPhase::Inactive:
		return false;
	}
	return false;
}
