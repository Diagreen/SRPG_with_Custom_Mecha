#pragma once

#include "Engine/DataAsset.h"
#include "ProductionRecipe.generated.h"

UCLASS(BlueprintType)
class MECHASRPG_API UProductionRecipe : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production")
	TMap<FName, int32> Inputs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production")
	TMap<FName, int32> Outputs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production", meta = (ClampMin = "0.05", Units = "s"))
	float CycleSeconds = 1.0f;
};
