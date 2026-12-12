#pragma once

#include "GameFramework/SaveGame.h"
#include "RunCheckpointSave.generated.h"

USTRUCT()
struct FRunCheckpointSection
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<uint8> Data;
};

UCLASS()
class MECHASRPG_API URunCheckpointSave : public USaveGame
{
	GENERATED_BODY()

public:
	static FString GetRunSlot(const FGuid& RunId);
	static bool HasSection(const FString& Slot, const FGuid& RunId);
	static USaveGame* LoadSection(const FString& Slot, const FGuid& RunId);
	static bool SaveSection(USaveGame* Section, const FString& Slot, const FGuid& RunId);

private:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	TMap<FString, FRunCheckpointSection> Sections;
};
