#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "HangarSortie.generated.h"

class UAssemblyDefinition;
class UWorld;

UCLASS()
class MECHASRPG_API UHangarSortie : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	bool Queue(UWorld& Home, const TSoftObjectPtr<UWorld>& Destination, const UAssemblyDefinition& Assembly);
	const UAssemblyDefinition* Consume(UWorld& Destination, FName& OutReturnMap);

private:
	UPROPERTY(Transient)
	TObjectPtr<UAssemblyDefinition> PendingAssembly;

	FName PendingDestination;
	FName PendingReturnMap;
};
