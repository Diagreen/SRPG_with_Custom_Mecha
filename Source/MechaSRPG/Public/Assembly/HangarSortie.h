#pragma once

#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HangarSortie.generated.h"

class ACombatUnit;
class UAssemblyDefinition;
class UPilotDefinition;
class UWorld;

USTRUCT()
struct FHangarMember
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UAssemblyDefinition> Assembly;

	UPROPERTY()
	TObjectPtr<UPilotDefinition> Pilot;

	int32 PresetIndex = INDEX_NONE;
};

USTRUCT()
struct FHangarSavedMember
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<uint8> Loadout;

	UPROPERTY()
	TSoftObjectPtr<UPilotDefinition> Pilot;
};

UCLASS()
class MECHASRPG_API UHangarRosterSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FHangarSavedMember> Members;
};

UCLASS()
class MECHASRPG_API UHangarSortie : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 MemberCount = 5;

	static bool ApplySavedRoster(AActor& Owner, const TArray<uint8>& Data, const TArray<TObjectPtr<ACombatUnit>>& Units);

	bool Queue(UWorld& Home, const TSoftObjectPtr<UWorld>& Destination, const TArray<FHangarMember>& Members);
	TArray<FHangarMember> Consume(UWorld& Destination, FName& OutReturnMap);

private:
	UPROPERTY(Transient)
	TArray<FHangarMember> PendingMembers;

	FName PendingDestination;
	FName PendingReturnMap;
};
