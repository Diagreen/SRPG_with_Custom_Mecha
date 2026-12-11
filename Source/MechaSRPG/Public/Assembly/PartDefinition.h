#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PartDefinition.generated.h"

class UStaticMesh;

UENUM(BlueprintType)
enum class EPartSlot : uint8
{
	Head,
	Body,
	Arm,
	Leg,
	Thruster,
	Weapon
};

UCLASS(BlueprintType)
class MECHASRPG_API UPartDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	FName PartId;

	// Zero marks assets whose mass has not been authored.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly", meta = (ClampMin = "0", Units = "kg"))
	float MassKg = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	TArray<FName> CompatibleInterfaces;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly")
	EPartSlot Slot = EPartSlot::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly", meta = (ClampMin = "1"))
	int32 MaxHealth = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assembly|M1", meta = (ClampMin = "0", Units = "cm"))
	float M1SensorRangeCm = 720.0f;
};
