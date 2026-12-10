#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "PlanetResearchSubsystem.generated.h"

class UResourceInventoryComponent;
class ABaseConstructionCoordinator;

USTRUCT(BlueprintType)
struct FPlanetResearchProject
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Research")
	FName ResearchId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Research")
	TMap<FName, int32> MaterialCost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Research", meta = (ClampMin = "1"))
	int32 RequiredWorkerTicks = 1;
};

UCLASS()
class MECHASRPG_API UPlanetResearchSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	bool TryStart(const FPlanetResearchProject& Project, const ABaseConstructionCoordinator& Base,
		UResourceInventoryComponent* Inventory);
	void ApplyWorkerTicks(int32 WorkerTicks);

	UFUNCTION(BlueprintPure, Category = "Research")
	bool IsCompleted(FName ResearchId) const;

	UFUNCTION(BlueprintPure, Category = "Research")
	FName GetActiveResearch() const { return ActiveResearch; }

	UFUNCTION(BlueprintPure, Category = "Research")
	int32 GetRemainingWorkerTicks() const { return RemainingWorkerTicks; }

private:
	TSet<FName> CompletedResearch;
	FName ActiveResearch;
	int32 RemainingWorkerTicks = 0;
	bool bStartingProject = false;
};
