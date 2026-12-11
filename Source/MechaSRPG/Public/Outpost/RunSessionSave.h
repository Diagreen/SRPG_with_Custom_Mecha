#pragma once

#include "GameFramework/SaveGame.h"
#include "RunSessionSave.generated.h"

UCLASS()
class MECHASRPG_API URunSessionSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	static FString GetSessionSlot(const FString& Profile);
	static FString ScopeSlot(const FString& Slot, const FGuid& ActiveRunId);
	static FGuid GetCheckpointRunId(const FString& Profile, const FGuid& ActiveRunId);
	static bool TryLoadActiveId(const FString& Profile, FGuid& ActiveRunId);
	static FString ResolveSlot(const FString& Slot, const FString& Profile, FGuid& CheckpointRunId);

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	FGuid RunId;
};
