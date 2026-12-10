#pragma once

#include "Engine/DataAsset.h"
#include "CombatCommandSet.generated.h"

UENUM(BlueprintType)
enum class ETrainingOpponentCommand : uint8
{
	AttackBody,
	ApproachOpponent,
	ReserveReaction,
	AttackLeftArm
};

UENUM(BlueprintType)
enum class ECombatCommandCondition : uint8
{
	Always,
	TargetMountHealthAtMost
};

USTRUCT(BlueprintType)
struct FCombatCommandRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command")
	ECombatCommandCondition Condition = ECombatCommandCondition::Always;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command")
	FName TargetMount;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command", meta = (ClampMin = "1"))
	int32 HealthThreshold = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command")
	ETrainingOpponentCommand Action = ETrainingOpponentCommand::AttackBody;
};

UCLASS(BlueprintType)
class MECHASRPG_API UCombatCommandSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commands")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commands")
	TArray<FCombatCommandRule> Rules;
};
