#include "MechaSRPGGameModeBase.h"
#include "MechaSRPG.h"

AMechaSRPGGameModeBase::AMechaSRPGGameModeBase()
{
}

void AMechaSRPGGameModeBase::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogMechaSRPG, Log, TEXT("MechaSRPG game mode started."));
}
