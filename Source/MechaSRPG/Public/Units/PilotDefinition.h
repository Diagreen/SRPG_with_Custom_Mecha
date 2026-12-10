#pragma once

#include "Engine/DataAsset.h"
#include "PilotDefinition.generated.h"

UCLASS(BlueprintType)
class MECHASRPG_API UPilotDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pilot")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pilot", meta = (ClampMin = "0"))
	int32 TurnActionPointBonus = 0;
};
