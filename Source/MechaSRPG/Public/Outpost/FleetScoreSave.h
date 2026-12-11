#pragma once

#include "GameFramework/SaveGame.h"
#include "FleetScoreSave.generated.h"

UCLASS()
class MECHASRPG_API UFleetScoreSave : public USaveGame
{
	GENERATED_BODY()

public:
	static FString GetScoreSlot(const FString& RunProfile);
	static bool TryCreditResult(const FString& RunProfile, const FString& ResultId, int64 Score, int64& Total);

private:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	TMap<FString, int64> ResultScores;
};
