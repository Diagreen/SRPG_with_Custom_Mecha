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
			InputComponent->BindKey(EKeys::K, IE_Pressed, this, &AOutpostSurveyDock::DevelopFromInput);
			if (IsValid(AlternateRegion))
			{
				InputComponent->BindKey(EKeys::U, IE_Pressed, this, &AOutpostSurveyDock::SelectNextRegionFromInput);
			}
			if (bAllowAutoSurvey)
			{
				InputComponent->BindKey(EKeys::Y, IE_Pressed, this, &AOutpostSurveyDock::ToggleAutoSurveyFromInput);
			}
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
	const USurveyRegion* Destination = GetCurrentRegion();
	if (!Inventory || !IsValid(Destination) || GetSurveyYield().IsEmpty() || !FMath::IsFinite(Destination->SurveySeconds)
		|| Destination->SurveySeconds < 0.05f || !Inventory->CanExchange({}, GetSurveyYield()))
	{
		UpdateReadout(TEXT("Survey unavailable"));
		return false;
	}

	PendingCargo = GetSurveyYield();
	BeginSurveyTimer(Destination->SurveySeconds);
	return true;
}

void AOutpostSurveyDock::BeginSurveyTimer(float Seconds)
{
	GetWorldTimerManager().SetTimer(SurveyTimer, this, &AOutpostSurveyDock::CompleteSurvey, Seconds, false);
	VesselMesh->SetVisibility(false);
	UpdateReadout(TEXT("Survey in progress"));
}

const TMap<FName, int32>& AOutpostSurveyDock::GetSurveyYield() const
{
	const USurveyRegion* Destination = GetCurrentRegion();
	return HasDevelopedRegion() ? Destination->DevelopedSurveyYield : Destination->SurveyYield;
}

const USurveyRegion* AOutpostSurveyDock::GetCurrentRegion() const
{
	return SelectedRegion ? SelectedRegion.Get() : Region.Get();
}

FSoftObjectPath AOutpostSurveyDock::GetSelectedRegionPath() const
{
	return FSoftObjectPath(GetCurrentRegion());
}

bool AOutpostSurveyDock::HasSurveyedRegion() const
{
	return SurveyedRegions.Contains(GetSelectedRegionPath());
}

bool AOutpostSurveyDock::HasDevelopedRegion() const
{
	return DevelopedRegions.Contains(GetSelectedRegionPath());
}

bool AOutpostSurveyDock::HasDevelopedPrimaryRegion() const
{
	return DevelopedRegions.Contains(FSoftObjectPath(Region.Get()));
}

USurveyRegion* AOutpostSurveyDock::FindConfiguredRegion(const FSoftObjectPath& Path) const
{
	if (IsValid(Region) && (Path.IsNull() || Path == FSoftObjectPath(Region.Get())))
	{
		return Region.Get();
	}
	return IsValid(AlternateRegion) && Path == FSoftObjectPath(AlternateRegion.Get()) ? AlternateRegion.Get() : nullptr;
}

bool AOutpostSurveyDock::TrySelectSurveyRegion(USurveyRegion* NewRegion)
{
	if (!IsValid(NewRegion) || (NewRegion != Region && NewRegion != AlternateRegion)
		|| IsSurveying() || bUnloadingCargo || !PendingCargo.IsEmpty())
	{
		return false;
	}
	SelectedRegion = NewRegion;
	OnRegionChanged.Broadcast();
	UpdateReadout(bVesselBuilt ? TEXT("Vessel ready") : TEXT("Ready to build"));
	return true;
}

bool AOutpostSurveyDock::TrySetAutoSurveyEnabled(bool bEnabled)
{
	if (!bAllowAutoSurvey || !bVesselBuilt || bUnloadingCargo || (bEnabled && !IsSurveying() && !PendingCargo.IsEmpty()))
	{
		return false;
	}
	if (bAutoSurveyEnabled == bEnabled)
	{
		return true;
	}
	bAutoSurveyEnabled = bEnabled;
	if (IsSurveying())
	{
		UpdateReadout(TEXT("Survey in progress"));
		return true;
	}
	if (!bEnabled)
	{
		UpdateReadout(TEXT("Vessel ready"));
		return true;
	}
	if (TryDispatchSurvey())
	{
		return true;
	}
	bAutoSurveyEnabled = false;
	UpdateReadout(TEXT("Auto survey unavailable"));
	return false;
}

bool AOutpostSurveyDock::TryDevelopRegion()
{
	if (HasDevelopedRegion() || IsSurveying() || bUnloadingCargo || !PendingCargo.IsEmpty())
	{
		return false;
	}
	if (!HasSurveyedRegion())
	{
		UpdateReadout(TEXT("Deliver survey cargo first"));
		return false;
	}
	UResourceInventoryComponent* Inventory = GetInventory();
	const USurveyRegion* Destination = GetCurrentRegion();
	if (!Inventory || !IsValid(Destination) || Destination->DevelopmentCost.IsEmpty() || Destination->DevelopedSurveyYield.IsEmpty())
	{
		UpdateReadout(TEXT("Development unavailable"));
		return false;
	}
	for (const TPair<FName, int32>& Cargo : Destination->DevelopedSurveyYield)
	{
		if (Cargo.Key.IsNone() || Cargo.Value <= 0)
		{
			UpdateReadout(TEXT("Development unavailable"));
			return false;
		}
	}
	const FSoftObjectPath RegionPath(Destination);
	DevelopedRegions.Add(RegionPath);
	if (!Inventory->TryExchange(Destination->DevelopmentCost, {}))
	{
		DevelopedRegions.Remove(RegionPath);
		UpdateReadout(TEXT("Not enough development materials"));
		return false;
	}
	OnRegionChanged.Broadcast();
	UpdateReadout(TEXT("Region developed"));
	return true;
}

bool AOutpostSurveyDock::IsSurveying() const
{
	return GetWorldTimerManager().IsTimerActive(SurveyTimer);
}

bool AOutpostSurveyDock::CaptureCargoProgress(TMap<FName, int32>& OutCargo, float& OutSecondsRemaining) const
{
	if (bUnloadingCargo)
	{
		return false;
	}
	OutCargo = PendingCargo;
	OutSecondsRemaining = IsSurveying() ? FMath::Max(0.001f, GetWorldTimerManager().GetTimerRemaining(SurveyTimer)) : 0.0f;
	return true;
}

bool AOutpostSurveyDock::CanRestoreProgress(bool bBuilt, bool bSurveyed, bool bDeveloped,
	const TMap<FName, int32>& Cargo, float SecondsRemaining, const FSoftObjectPath& Selection) const
{
	const USurveyRegion* Destination = FindConfiguredRegion(Selection);
	if (!FMath::IsFinite(SecondsRemaining) || SecondsRemaining < 0.0f
		|| (Cargo.IsEmpty() ? SecondsRemaining > 0.0f : !bBuilt || !IsValid(Destination)))
	{
		return false;
	}
	for (const TPair<FName, int32>& Entry : Cargo)
	{
		if (Entry.Key.IsNone() || Entry.Value <= 0)
		{
			return false;
		}
	}
	return (!bBuilt || (IsValid(Plan) && Plan->HasValidAssembly()))
		&& (!bSurveyed || (bBuilt && IsValid(Destination)))
		&& (!bDeveloped || (bSurveyed && !Destination->DevelopedSurveyYield.IsEmpty()));
}

bool AOutpostSurveyDock::CanRestoreRegions(const FSoftObjectPath& Selection, const TSet<FSoftObjectPath>& Surveyed,
	const TSet<FSoftObjectPath>& Developed, bool bBuilt) const
{
	if ((!Selection.IsNull() && !FindConfiguredRegion(Selection)) || (!bBuilt && (!Surveyed.IsEmpty() || !Developed.IsEmpty())))
	{
		return false;
	}
	for (const FSoftObjectPath& Path : Surveyed)
	{
		if (Path.IsNull() || !FindConfiguredRegion(Path))
		{
			return false;
		}
	}
	for (const FSoftObjectPath& Path : Developed)
	{
		const USurveyRegion* Destination = FindConfiguredRegion(Path);
		if (!Surveyed.Contains(Path) || !IsValid(Destination) || Destination->DevelopedSurveyYield.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

void AOutpostSurveyDock::RestoreRegions(const FSoftObjectPath& Selection, const TSet<FSoftObjectPath>& Surveyed,
	const TSet<FSoftObjectPath>& Developed)
{
	SelectedRegion = FindConfiguredRegion(Selection);
	SurveyedRegions = Surveyed;
	DevelopedRegions = Developed;
}

void AOutpostSurveyDock::RestoreProgress(bool bBuilt, bool bSurveyed, bool bDeveloped,
	const TMap<FName, int32>& Cargo, float SecondsRemaining)
{
	GetWorldTimerManager().ClearTimer(SurveyTimer);
	bAutoSurveyEnabled = false;
	bVesselBuilt = bBuilt;
	if (bSurveyed)
	{
		SurveyedRegions.Add(GetSelectedRegionPath());
	}
	if (bDeveloped)
	{
		DevelopedRegions.Add(GetSelectedRegionPath());
	}
	PendingCargo = Cargo;
	if (SecondsRemaining > 0.0f)
	{
		BeginSurveyTimer(SecondsRemaining);
		return;
	}
	VesselMesh->SetVisibility(bVesselBuilt);
	if (!PendingCargo.IsEmpty())
	{
		UpdateReadout(TEXT("Cargo waiting: [J] Retry unload"));
	}
	else
	{
		UpdateReadout(HasDevelopedRegion() ? TEXT("Region developed")
			: bVesselBuilt ? TEXT("Vessel ready") : TEXT("Ready to build"));
	}
}

void AOutpostSurveyDock::CompleteSurvey()
{
	GetWorldTimerManager().ClearTimer(SurveyTimer);
	VesselMesh->SetVisibility(true);
	if (TryUnloadCargo() && bAutoSurveyEnabled && !TryDispatchSurvey())
	{
		bAutoSurveyEnabled = false;
		UpdateReadout(TEXT("Auto survey unavailable"));
	}
}

bool AOutpostSurveyDock::TryUnloadCargo()
{
	TGuardValue<bool> Unloading(bUnloadingCargo, true);
	UResourceInventoryComponent* Inventory = GetInventory();
	if (!Inventory || !Inventory->TryExchange({}, PendingCargo))
	{
		bAutoSurveyEnabled = false;
		UpdateReadout(TEXT("Cargo waiting: [J] Retry unload"));
		return false;
	}
	PendingCargo.Reset();
	SurveyedRegions.Add(GetSelectedRegionPath());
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

void AOutpostSurveyDock::ToggleAutoSurveyFromInput()
{
	TrySetAutoSurveyEnabled(!bAutoSurveyEnabled);
}

void AOutpostSurveyDock::DevelopFromInput()
{
	TryDevelopRegion();
}

void AOutpostSurveyDock::SelectNextRegionFromInput()
{
	TrySelectSurveyRegion(GetCurrentRegion() == AlternateRegion ? Region.Get() : AlternateRegion.Get());
}

void AOutpostSurveyDock::UpdateReadout(const TCHAR* Status)
{
	const FString VesselName = Plan ? Plan->DisplayName.ToString() : TEXT("Survey dock");
	const USurveyRegion* Destination = GetCurrentRegion();
	const FString RegionName = Destination ? Destination->DisplayName.ToString() : TEXT("No region");
	const bool bOfferDevelopment = HasSurveyedRegion() && !HasDevelopedRegion() && Destination && !Destination->DevelopmentCost.IsEmpty();
	const TCHAR* Controls = !bVesselBuilt ? TEXT("[H] Build") : bOfferDevelopment ? TEXT("[J] Survey  [K] Develop") : TEXT("[J] Survey");
	FString Text = FString::Printf(TEXT("%s\n%s | %s\n%s"), *VesselName, Status, Controls, *RegionName);
	if (HasDevelopedRegion())
	{
		Text += TEXT(" (Developed)");
	}
	const auto AppendResources = [&Text](const TMap<FName, int32>& Resources)
	{
		TArray<FName> Names;
		Resources.GetKeys(Names);
		Names.Sort(FNameLexicalLess());
		for (FName Resource : Names)
		{
			Text += FString::Printf(TEXT("  %s: %d"), *Resource.ToString(), Resources.FindRef(Resource));
		}
	};
	if (!bVesselBuilt && Plan)
	{
		AppendResources(Plan->ConstructionCost);
	}
	else if (Destination)
	{
		AppendResources(GetSurveyYield());
	}
	if (bOfferDevelopment)
	{
		Text += TEXT("\nDevelopment cost:");
		AppendResources(Destination->DevelopmentCost);
	}
	if (bAllowAutoSurvey && bVesselBuilt)
	{
		Text += bAutoSurveyEnabled ? TEXT("\n[Y] Stop auto survey") : TEXT("\n[Y] Start auto survey");
	}
	if (IsValid(AlternateRegion))
	{
		Text += TEXT("\n[U] Change region");
	}
	Readout->SetText(FText::FromString(Text));
}
