#pragma once

#include "Engine/DataAsset.h"
#include "M1CommandSet.generated.h"

UENUM(BlueprintType)
enum class EM1CommandAction : uint8
{
	ApproachAndFire,
	HoldAndFire,
	WithdrawAndFire,
	MoveToPointAndFire,
	Wait
};

UENUM(BlueprintType)
enum class EM1CommandCondition : uint8
{
	HasTarget,
	CanFire,
	NeedsDistance,
	HasDestination
};

struct FM1CommandContext
{
	bool bHasTarget = false;
	bool bCanFire = false;
	bool bNeedsDistance = false;
	bool bHasDestination = false;

	bool Matches(EM1CommandCondition Condition) const
	{
		switch (Condition)
		{
		case EM1CommandCondition::HasTarget: return bHasTarget;
		case EM1CommandCondition::CanFire: return bCanFire;
		case EM1CommandCondition::NeedsDistance: return bNeedsDistance;
		case EM1CommandCondition::HasDestination: return bHasDestination;
		}
		return false;
	}
};

USTRUCT(BlueprintType)
struct FM1CommandChunk
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Command")
	TArray<EM1CommandCondition> Required;

	UPROPERTY(EditAnywhere, Category = "Command")
	TArray<EM1CommandCondition> Preferred;

	UPROPERTY(EditAnywhere, Category = "Command")
	EM1CommandAction Action = EM1CommandAction::Wait;
};

UCLASS(BlueprintType)
class MECHASRPG_API UM1CommandSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Command")
	TArray<FM1CommandChunk> Rules;

	UPROPERTY(EditAnywhere, Category = "Command")
	FVector Destination = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Command")
	bool bHasDestination = false;

	EM1CommandAction Choose(const FM1CommandContext& Context) const
	{
		const FM1CommandChunk* FirstQualified = nullptr;
		for (const FM1CommandChunk& Rule : Rules)
		{
			if (Rule.Required.Num() + Rule.Preferred.Num() > 2
				|| Rule.Required.ContainsByPredicate([&](EM1CommandCondition Value) { return !Context.Matches(Value); }))
			{
				continue;
			}
			if (Rule.Required.IsEmpty() && Rule.Preferred.IsEmpty())
			{
				return FirstQualified ? FirstQualified->Action : Rule.Action;
			}
			if (!Rule.Preferred.ContainsByPredicate([&](EM1CommandCondition Value) { return !Context.Matches(Value); }))
			{
				return Rule.Action;
			}
			if (!FirstQualified)
			{
				FirstQualified = &Rule;
			}
		}
		return FirstQualified ? FirstQualified->Action : EM1CommandAction::Wait;
	}
};
