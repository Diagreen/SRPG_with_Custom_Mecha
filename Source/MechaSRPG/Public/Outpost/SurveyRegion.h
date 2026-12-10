#pragma once

#include "Engine/DataAsset.h"
#include "SurveyRegion.generated.h"

UCLASS(BlueprintType)
class MECHASRPG_API USurveyRegion : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	TMap<FName, int32> SurveyYield;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Development")
	TMap<FName, int32> DevelopmentCost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Development")
	TMap<FName, int32> DevelopedSurveyYield;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "0.05", Units = "s"))
	float SurveySeconds = 2.0f;
};
