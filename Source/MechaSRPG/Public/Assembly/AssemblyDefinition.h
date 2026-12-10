#pragma once

#include "Assembly/PartDefinition.h"
#include "AssemblyDefinition.generated.h"

class UUnitFrameDefinition;
class UWeaponPartDefinition;

struct FAssemblyPreviewStats
{
	int64 TotalPartHealth = 0;
	double MassKg = 0.0;
	int32 MissingMassCount = 0;
	const UPartDefinition* Sensor = nullptr;
	const UWeaponPartDefinition* Weapon = nullptr;
};

USTRUCT(BlueprintType)
struct FAssemblyMount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	FName MountId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	EPartSlot Slot = EPartSlot::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	TObjectPtr<UPartDefinition> Part;
};

UCLASS(BlueprintType)
class MECHASRPG_API UAssemblyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// The output is replaced only if the complete assembly is valid.
	UFUNCTION(BlueprintPure, Category = "Assembly")
	bool TryBuildStartingHealth(TMap<FName, int32>& OutHealth) const;

	bool TryBuildPreviewStats(FAssemblyPreviewStats& OutStats) const;

	FString DescribeMountIssue() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	TObjectPtr<UUnitFrameDefinition> Frame;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	TArray<FAssemblyMount> Mounts;

private:
	bool ValidateAndBuildStartingHealth(TMap<FName, int32>& OutHealth, FString* OutIssue) const;
};
