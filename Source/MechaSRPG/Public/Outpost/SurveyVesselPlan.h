#pragma once

#include "Engine/DataAsset.h"
#include "SurveyVesselPlan.generated.h"

class UAssemblyDefinition;

UCLASS(BlueprintType)
class MECHASRPG_API USurveyVesselPlan : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vessel")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vessel")
	TMap<FName, int32> ConstructionCost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vessel")
	TObjectPtr<UAssemblyDefinition> Assembly;

	bool HasValidAssembly() const;
};
