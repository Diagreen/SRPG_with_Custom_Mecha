#pragma once

#include "GameFramework/Actor.h"
#include "BasePlacedFacility.generated.h"

class UBaseFacilityDefinition;
class UBoxComponent;
class UStaticMeshComponent;

UCLASS()
class MECHASRPG_API ABasePlacedFacility : public AActor
{
	GENERATED_BODY()

public:
	ABasePlacedFacility();

	// The actor origin is the center of the facility footprint at ground level.
	bool SetDefinition(UBaseFacilityDefinition* NewDefinition);
	UBaseFacilityDefinition* GetDefinition() const { return Definition.Get(); }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	friend class ABaseConstructionCoordinator;

	void ApplyDefinition();

	UPROPERTY(VisibleAnywhere, Category = "Facility")
	TObjectPtr<UBoxComponent> Footprint;

	UPROPERTY(VisibleAnywhere, Category = "Facility")
	TObjectPtr<UStaticMeshComponent> FacilityMesh;

	UPROPERTY(EditInstanceOnly, Category = "Facility")
	TObjectPtr<UBaseFacilityDefinition> Definition;

	bool bDefinitionLocked = false;
};
