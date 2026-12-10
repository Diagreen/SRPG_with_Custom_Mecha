#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "FactoryConstructionSite.generated.h"

class AFactoryStation;
class UFactoryConstructionPlan;
class UTextRenderComponent;

UCLASS(Blueprintable)
class MECHASRPG_API AFactoryConstructionSite : public AActor
{
	GENERATED_BODY()

public:
	AFactoryConstructionSite();

	UFUNCTION(BlueprintCallable, Category = "Construction")
	bool TryConstructStation();

	UFUNCTION(BlueprintPure, Category = "Construction")
	AFactoryStation* GetBuiltStation() const { return BuiltStation; }

	bool RestoreBuiltStation();

protected:
	virtual void BeginPlay() override;

private:
	bool TryBuildStation(bool bChargeMaterials);
	void BuildFromInput();
	void UpdateReadout(const TCHAR* Status);

	UPROPERTY(VisibleAnywhere, Category = "Construction")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Construction")
	TObjectPtr<UFactoryConstructionPlan> Plan;

	UPROPERTY(EditInstanceOnly, Category = "Construction")
	TObjectPtr<AFactoryStation> StockSource;

	UPROPERTY(EditInstanceOnly, Category = "Construction")
	FKey BuildKey = EKeys::B;

	UPROPERTY(EditInstanceOnly, Category = "Construction")
	FKey StationToggleKey = EKeys::G;

	UPROPERTY(Transient)
	TObjectPtr<AFactoryStation> BuiltStation;

	bool bConstructionInProgress = false;
};
