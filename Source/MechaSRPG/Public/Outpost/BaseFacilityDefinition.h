#pragma once

#include "Engine/DataAsset.h"
#include "BaseFacilityDefinition.generated.h"

class UStaticMesh;

UCLASS(BlueprintType)
class MECHASRPG_API UBaseFacilityDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facility")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction", meta = (ClampMin = "1"))
	int32 InfrastructureGrade = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facility")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facility", meta = (ClampMin = "1", Units = "cm"))
	FVector HalfExtent = FVector(50);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction", meta = (ClampMin = "1"))
	int32 RequiredWorkerTicks = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construction")
	TMap<FName, int32> MaterialCost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "0"))
	int32 PowerGeneration = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "0"))
	int32 PowerDemand = 0;
};
