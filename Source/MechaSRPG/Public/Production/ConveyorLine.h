#pragma once

#include "GameFramework/Actor.h"
#include "Production/ConveyorNetwork.h"
#include "TimerManager.h"
#include "ConveyorLine.generated.h"

class UInstancedStaticMeshComponent;
class UResourceInventoryComponent;
class UTextRenderComponent;

USTRUCT(BlueprintType)
struct FConveyorCellPlacement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Conveyor")
	FIntPoint Cell = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, Category = "Conveyor")
	FIntPoint Incoming = FIntPoint(1, 0);

	UPROPERTY(EditAnywhere, Category = "Conveyor")
	FIntPoint Outgoing = FIntPoint(1, 0);

	UPROPERTY(EditAnywhere, Category = "Conveyor")
	FIntPoint OtherIncoming = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, Category = "Conveyor")
	FIntPoint OtherOutgoing = FIntPoint::ZeroValue;
};

UCLASS()
class MECHASRPG_API AConveyorLine : public AActor
{
	GENERATED_BODY()

public:
	AConveyorLine();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class AConveyorCheckpoint;
	void AdvanceLine();
	bool UpdateItems();
	void UpdateDiagnostics(const UResourceInventoryComponent* Supply, const UResourceInventoryComponent* Delivery,
		bool bHasItems);
	FVector CellCenter(FIntPoint Cell) const;
	UResourceInventoryComponent* FindPortInventory(AActor* Facility, FIntPoint Cell, bool bSupply) const;

	UPROPERTY(VisibleAnywhere, Category = "Conveyor")
	TObjectPtr<UInstancedStaticMeshComponent> BeltMesh;

	UPROPERTY(VisibleAnywhere, Category = "Conveyor")
	TObjectPtr<UInstancedStaticMeshComponent> ItemMesh;

	UPROPERTY(VisibleAnywhere, Category = "Conveyor")
	TObjectPtr<UTextRenderComponent> Readout;

	UPROPERTY(VisibleAnywhere, Category = "Conveyor")
	TObjectPtr<UTextRenderComponent> InputWarning;

	UPROPERTY(VisibleAnywhere, Category = "Conveyor")
	TObjectPtr<UTextRenderComponent> OutputWarning;

	UPROPERTY(VisibleAnywhere, Category = "Conveyor")
	TObjectPtr<UTextRenderComponent> BeltWarning;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	TArray<FConveyorCellPlacement> Layout;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	TObjectPtr<AActor> SupplyPort;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	TObjectPtr<AActor> DeliveryPort;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	FIntPoint EntryCell = FIntPoint::ZeroValue;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	FIntPoint ExitCell = FIntPoint::ZeroValue;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	FName Resource;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor", meta = (ClampMin = "0.02"))
	float StepSeconds = 0.25f;

	UPROPERTY(EditInstanceOnly, Category = "Conveyor")
	FName InitialFillResource;

	FTimerHandle ConveyorTimer;
	FConveyorNetwork Network;
	TSet<FIntPoint> PreviouslyBlocked;
	bool bInputEmptyLastStep = false;
	bool bAdvancingLine = false;
	bool bFacilityPortsExpected = true;
};
