#pragma once

#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "UObject/SoftObjectPath.h"
#include "OutpostSurveyDock.generated.h"

class AFactoryStation;
class UResourceInventoryComponent;
class USurveyRegion;
class USurveyVesselPlan;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS(Blueprintable)
class MECHASRPG_API AOutpostSurveyDock : public AActor
{
	GENERATED_BODY()

public:
	AOutpostSurveyDock();

	UFUNCTION(BlueprintCallable, Category = "Survey")
	bool TryBuildVessel();

	UFUNCTION(BlueprintCallable, Category = "Survey")
	bool TryDispatchSurvey();

	UFUNCTION(BlueprintCallable, Category = "Survey")
	bool TrySetAutoSurveyEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Survey")
	bool IsAutoSurveyEnabled() const { return bAutoSurveyEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Survey")
	bool TryDevelopRegion();

	UFUNCTION(BlueprintCallable, Category = "Survey")
	bool TrySelectSurveyRegion(USurveyRegion* NewRegion);

	UFUNCTION(BlueprintPure, Category = "Survey")
	bool HasDevelopedRegion() const;
	bool HasDevelopedPrimaryRegion() const;

	FSimpleMulticastDelegate OnRegionChanged;

	UFUNCTION(BlueprintPure, Category = "Survey")
	bool HasBuiltVessel() const { return bVesselBuilt; }

	UFUNCTION(BlueprintPure, Category = "Survey")
	bool IsSurveying() const;

	bool HasSurveyedRegion() const;
	FSoftObjectPath GetSelectedRegionPath() const;
	const TSet<FSoftObjectPath>& GetSurveyedRegions() const { return SurveyedRegions; }
	const TSet<FSoftObjectPath>& GetDevelopedRegions() const { return DevelopedRegions; }
	bool CanRestoreRegions(const FSoftObjectPath& Selection, const TSet<FSoftObjectPath>& Surveyed,
		const TSet<FSoftObjectPath>& Developed, bool bBuilt) const;
	void RestoreRegions(const FSoftObjectPath& Selection, const TSet<FSoftObjectPath>& Surveyed,
		const TSet<FSoftObjectPath>& Developed);
	bool CaptureCargoProgress(TMap<FName, int32>& OutCargo, float& OutSecondsRemaining) const;
	bool CanRestoreProgress(bool bBuilt, bool bSurveyed, bool bDeveloped,
		const TMap<FName, int32>& Cargo, float SecondsRemaining, const FSoftObjectPath& Selection = {}) const;
	void RestoreProgress(bool bBuilt, bool bSurveyed, bool bDeveloped, const TMap<FName, int32>& Cargo, float SecondsRemaining);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UResourceInventoryComponent* GetInventory() const;
	void BuildFromInput();
	void DispatchFromInput();
	void ToggleAutoSurveyFromInput();
	void DevelopFromInput();
	void SelectNextRegionFromInput();
	const USurveyRegion* GetCurrentRegion() const;
	USurveyRegion* FindConfiguredRegion(const FSoftObjectPath& Path) const;
	const TMap<FName, int32>& GetSurveyYield() const;
	void CompleteSurvey();
	void BeginSurveyTimer(float Seconds);
	bool TryUnloadCargo();
	void UpdateReadout(const TCHAR* Status);

	UPROPERTY(VisibleAnywhere, Category = "Survey")
	TObjectPtr<UStaticMeshComponent> VesselMesh;

	UPROPERTY(VisibleAnywhere, Category = "Survey")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(EditInstanceOnly, Category = "Survey")
	TObjectPtr<USurveyVesselPlan> Plan;

	UPROPERTY(EditInstanceOnly, Category = "Survey")
	TObjectPtr<USurveyRegion> Region;

	UPROPERTY(EditInstanceOnly, Category = "Survey")
	TObjectPtr<USurveyRegion> AlternateRegion;

	UPROPERTY(Transient)
	TObjectPtr<USurveyRegion> SelectedRegion;

	UPROPERTY(EditInstanceOnly, Category = "Survey")
	TObjectPtr<AFactoryStation> StockSource;

	UPROPERTY(EditInstanceOnly, Category = "Survey")
	bool bAllowAutoSurvey = false;

	UPROPERTY(Transient)
	TMap<FName, int32> PendingCargo;

	FTimerHandle SurveyTimer;
	bool bVesselBuilt = false;
	bool bAutoSurveyEnabled = false;
	bool bUnloadingCargo = false;
	TSet<FSoftObjectPath> SurveyedRegions;
	TSet<FSoftObjectPath> DevelopedRegions;
};
