#pragma once

#include "Engine/DataAsset.h"
#include "FactoryConstructionPlan.generated.h"

class UProductionRecipe;

UCLASS(BlueprintType)
class MECHASRPG_API UFactoryConstructionPlan : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction")
	TMap<FName, int32> Cost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction")
	TObjectPtr<UProductionRecipe> Recipe;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction")
	bool bRepeatProduction = true;
};
