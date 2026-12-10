#pragma once

#include "Assembly/PartDefinition.h"
#include "UnitFrameDefinition.generated.h"

class UStaticMesh;

USTRUCT(BlueprintType)
struct FUnitFrameMount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	FName MountId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	EPartSlot Slot = EPartSlot::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	FName InterfaceId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	FTransform RelativeTransform;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	bool bRequired = true;
};

UCLASS(BlueprintType)
class MECHASRPG_API UUnitFrameDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	FName FrameId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	FTransform MeshTransform;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frame")
	TArray<FUnitFrameMount> Mounts;
};
