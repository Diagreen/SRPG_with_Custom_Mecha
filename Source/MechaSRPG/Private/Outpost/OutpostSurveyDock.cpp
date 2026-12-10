#include "Outpost/OutpostSurveyDock.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Outpost/SurveyRegion.h"
#include "Outpost/SurveyVesselPlan.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AOutpostSurveyDock::AOutpostSurveyDock()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DockRoot")));

	VesselMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VesselMesh"));
	VesselMesh->SetupAttachment(RootComponent);
	VesselMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VesselMesh->SetRelativeLocation(FVector(0, 0, 40));
	VesselMesh->SetRelativeScale3D(FVector(1.5, 0.7, 0.45));
	VesselMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cube.Cube"));
	VesselMesh->SetStaticMesh(Shape.Object);

	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DockReadout"));
	Readout->SetupAttachment(RootComponent);
	Readout->SetRelativeLocation(FVector(80, 0, 125));
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18);
}

void AOutpostSurveyDock::BeginPlay()
{
	Super::BeginPlay();
	UpdateReadout(TEXT("Ready to build"));
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AOutpostSurveyDock::BuildFromInput);
			InputComponent->BindKey(EKeys::J, IE_Pressed, this, &AOutpostSurveyDock::DispatchFromInput);
		}
	}
}

void AOutpostSurveyDock::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(SurveyTimer);
	Super::EndPlay(EndPlayReason);
}

UResourceInventoryComponent* AOutpostSurveyDock::GetInventory() const
{
	return IsValid(StockSource) ? StockSource->GetProductionInventory() : nullptr;
}

bool AOutpostSurveyDock::TryBuildVessel()
{
	if (bVesselBuilt)
	{
		return false;
	}
	UResourceInventoryComponent* Inventory = GetInventory();
	if (!Inventory || !IsValid(Plan) || Plan->ConstructionCost.IsEmpty() || !Plan->HasValidAssembly())
	{
		UpdateReadout(TEXT("Vessel plan unavailable"));
		return false;
	}

	bVesselBuilt = true;
	if (!Inventory->TryExchange(Plan->ConstructionCost, {}))
	{
		bVesselBuilt = false;
		UpdateReadout(TEXT("Not enough materials"));
		return false;
	}
	VesselMesh->SetVisibility(true);
	UpdateReadout(TEXT("Vessel ready"));
	return true;
}

bool AOutpostSurveyDock::TryDispatchSurvey()
{
	if (!bVesselBuilt || IsSurveying() || bUnloadingCargo)
	{
		return false;
	}
	if (!PendingCargo.IsEmpty())
	{
		return TryUnloadCargo();
	}
	UResourceInventoryComponent* Inventory = GetInventory();
	if (!Inventory || !IsValid(Region) || Region->SurveyYield.IsEmpty() || !FMath::IsFinite(Region->SurveySeconds)
		|| Region->SurveySeconds < 0.05f || !Inventory->CanExchange({}, Region->SurveyYield))
	{
		UpdateReadout(TEXT("Survey unavailable"));
		return false;
	}

	PendingCargo = Region->SurveyYield;
	GetWorldTimerManager().SetTimer(SurveyTimer, this, &AOutpostSurveyDock::CompleteSurvey, Region->SurveySeconds, false);
	VesselMesh->SetVisibility(false);
	UpdateReadout(TEXT("Survey in progress"));
	return true;
}

bool AOutpostSurveyDock::IsSurveying() const
{
	return GetWorldTimerManager().IsTimerActive(SurveyTimer);
}

void AOutpostSurveyDock::CompleteSurvey()
{
	VesselMesh->SetVisibility(true);
	TryUnloadCargo();
}

bool AOutpostSurveyDock::TryUnloadCargo()
{
	TGuardValue<bool> Unloading(bUnloadingCargo, true);
	UResourceInventoryComponent* Inventory = GetInventory();
	if (!Inventory || !Inventory->TryExchange({}, PendingCargo))
	{
		UpdateReadout(TEXT("Cargo waiting: [J] Retry unload"));
		return false;
	}
	PendingCargo.Reset();
	UpdateReadout(TEXT("Survey cargo delivered"));
	return true;
}

void AOutpostSurveyDock::BuildFromInput()
{
	TryBuildVessel();
}

void AOutpostSurveyDock::DispatchFromInput()
{
	TryDispatchSurvey();
}

void AOutpostSurveyDock::UpdateReadout(const TCHAR* Status)
{
	const FString VesselName = Plan ? Plan->DisplayName.ToString() : TEXT("Survey dock");
	const FString RegionName = Region ? Region->DisplayName.ToString() : TEXT("No region");
	const TCHAR* Controls = bVesselBuilt ? TEXT("[J] Survey") : TEXT("[H] Build");
	FString Text = FString::Printf(TEXT("%s\n%s | %s\n%s"), *VesselName, Status, Controls, *RegionName);
	const TMap<FName, int32>* Resources = !bVesselBuilt && Plan ? &Plan->ConstructionCost : Region ? &Region->SurveyYield : nullptr;
	if (Resources)
	{
		TArray<FName> Names;
		Resources->GetKeys(Names);
		Names.Sort(FNameLexicalLess());
		for (FName Resource : Names)
		{
			Text += FString::Printf(TEXT("  %s: %d"), *Resource.ToString(), Resources->FindRef(Resource));
		}
	}
	Readout->SetText(FText::FromString(Text));
}
