#pragma once

#include "CoreMinimal.h"
#include "ExpeditionSettlement.generated.h"

USTRUCT()
struct FExpeditionSettlement
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FName, int32> Supplies;

	UPROPERTY()
	TMap<FName, int32> ConstructionCargo;

	UPROPERTY()
	TArray<uint8> Garrison;
};
