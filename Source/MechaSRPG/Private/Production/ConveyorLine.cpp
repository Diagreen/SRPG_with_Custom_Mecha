#include "Production/ConveyorLine.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "MechaSRPG.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Production/ConveyorCheckpointSave.h"
#include "Production/ConveyorProcessor.h"
#include "Production/FactoryStation.h"
#include "Production/ResourceInventoryComponent.h"

CSV_DEFINE_CATEGORY(MechaLogistics, true);

namespace
{
	constexpr double CellSize = 120.0;
	constexpr double ItemHeight = 27.0;

	void ShowWarning(UTextRenderComponent& Label, const TCHAR* Message, const FVector& Location, FColor Color)
	{
		const bool bWasVisible = Label.IsVisible();
		Label.SetVisibility(Message != nullptr);
		if (Message)
		{
			Label.SetRelativeLocation(Location);
			Label.SetTextRenderColor(Color);
			if (!bWasVisible || Label.Text.ToString() != Message)
			{
				Label.SetText(FText::FromString(Message));
				UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor diagnostic: %s at %s"), Message,
					*Label.GetComponentLocation().ToCompactString());
			}
		}
	}
}

AConveyorLine::AConveyorLine()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ConveyorOrigin")));
	BeltMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BeltMesh"));
	BeltMesh->SetupAttachment(RootComponent);
	BeltMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeltMesh->SetCanEverAffectNavigation(false);
	ItemMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(RootComponent);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemMesh->SetCanEverAffectNavigation(false);
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Readout"));
	Readout->SetupAttachment(RootComponent);
	Readout->SetRelativeLocation(FVector(0, 0, 165));
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(18.0f);

	InputWarning = CreateDefaultSubobject<UTextRenderComponent>(TEXT("InputWarning"));
	OutputWarning = CreateDefaultSubobject<UTextRenderComponent>(TEXT("OutputWarning"));
	BeltWarning = CreateDefaultSubobject<UTextRenderComponent>(TEXT("BeltWarning"));
	for (UTextRenderComponent* Warning : {InputWarning.Get(), OutputWarning.Get(), BeltWarning.Get()})
	{
		Warning->SetupAttachment(RootComponent);
		Warning->SetHorizontalAlignment(EHTA_Center);
		Warning->SetWorldSize(24.0f);
		Warning->SetVisibility(false);
	}
}

void AConveyorLine::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BeltMesh->ClearInstances();
	for (const FConveyorCellPlacement& Tile : Layout)
	{
		BeltMesh->AddInstance(FTransform(FQuat::Identity, CellCenter(Tile.Cell) + FVector(0, 0, 8),
			FVector(1.16, 1.16, 0.16)));
	}
}

void AConveyorLine::BeginPlay()
{
	Super::BeginPlay();
	for (const FConveyorCellPlacement& Tile : Layout)
	{
		if (!Network.AddCell(Tile.Cell, Tile.Incoming, Tile.Outgoing, Tile.OtherIncoming, Tile.OtherOutgoing))
		{
			Readout->SetText(FText::FromString(TEXT("Invalid belt layout")));
			return;
		}
	}
	bFacilityPortsExpected = SupplyPort || DeliveryPort || Layout.IsEmpty()
		|| Layout.ContainsByPredicate([this](const FConveyorCellPlacement& Tile)
		{
			return Network.IsExternalPort(Tile.Cell, true) || Network.IsExternalPort(Tile.Cell, false);
		});
	if (!InitialFillResource.IsNone())
	{
		TArray<FConveyorSavedCell> InitialCells;
		Network.CaptureCells(InitialCells);
		for (FConveyorSavedCell& Cell : InitialCells)
		{
			for (FConveyorSavedSlot& Slot : Cell.Slots)
			{
				Slot = {InitialFillResource, Cell.Incoming[0]};
			}
		}
		if (!Network.RestoreCells(InitialCells))
		{
			UE_LOG(LogMechaSRPG, Error, TEXT("Could not seed conveyor cargo"));
			return;
		}
		UpdateItems();
	}
	GetWorldTimerManager().SetTimer(ConveyorTimer, this, &AConveyorLine::AdvanceLine, FMath::Max(0.02f, StepSeconds), true);
}

void AConveyorLine::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ConveyorTimer);
	Super::EndPlay(EndPlayReason);
}

void AConveyorLine::AdvanceLine()
{
	TGuardValue<bool> Advancing(bAdvancingLine, true);
	UResourceInventoryComponent* Supply = FindPortInventory(SupplyPort, EntryCell, true);
	UResourceInventoryComponent* Delivery = FindPortInventory(DeliveryPort, ExitCell, false);

	const bool bDelivered = Delivery && Network.TryUnloadInto(ExitCell, *Delivery);
	{
		CSV_SCOPED_TIMING_STAT(MechaLogistics, ConveyorStep);
		[[maybe_unused]] const int32 MovedItems = Network.Advance();
		CSV_CUSTOM_STAT(MechaLogistics, MovedItems, MovedItems, ECsvCustomStatOp::Accumulate);
		CSV_CUSTOM_STAT(MechaLogistics, TickCount, 1, ECsvCustomStatOp::Accumulate);
	}
	if (Supply)
	{
		Network.TryLoadFrom(EntryCell, Resource, *Supply);
	}
	const bool bHasItems = UpdateItems();

	const int32 InputStock = Supply ? Supply->GetStock(Resource) : 0;
	const int32 OutputStock = Delivery ? Delivery->GetStock(Resource) : 0;
	Readout->SetText(FText::FromString(FString::Printf(TEXT("Source stock %d | Destination stock %d"), InputStock, OutputStock)));
	UpdateDiagnostics(Supply, Delivery, bHasItems);
	if (bDelivered)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Conveyor delivered resource=%s stock=%d"), *Resource.ToString(), OutputStock);
	}
}

UResourceInventoryComponent* AConveyorLine::FindPortInventory(AActor* Facility, FIntPoint Cell, bool bSupply) const
{
	if (!IsValid(Facility) || !Network.IsExternalPort(Cell, bSupply))
	{
		return nullptr;
	}
	const FConveyorCellPlacement* Tile = Layout.FindByPredicate([&](const FConveyorCellPlacement& Candidate)
	{
		return Candidate.Cell == Cell;
	});
	if (!Tile)
	{
		return nullptr;
	}
	const FIntPoint PortCell = Cell + (bSupply ? Tile->Incoming * -1 : Tile->Outgoing);
	const FVector PortLocation = GetActorTransform().TransformPosition(CellCenter(PortCell));
	if (FVector::DistSquared2D(PortLocation, Facility->GetActorLocation()) > 1.0)
	{
		return nullptr;
	}
	if (AConveyorProcessor* Processor = Cast<AConveyorProcessor>(Facility))
	{
		return bSupply ? Processor->GetOutputInventory() : Processor->GetInputInventory();
	}
	if (AFactoryStation* Station = Cast<AFactoryStation>(Facility))
	{
		return Station->GetProductionInventory();
	}
	return Facility->FindComponentByClass<UResourceInventoryComponent>();
}

void AConveyorLine::UpdateDiagnostics(const UResourceInventoryComponent* Supply, const UResourceInventoryComponent* Delivery,
	bool bHasItems)
{
	const FColor Disconnected(255, 100, 95);
	const FColor Waiting(255, 197, 92);
	const FVector MarkerHeight(0, 0, 95);

	const bool bInputEmpty = Supply && Supply->GetStock(Resource) <= 0 && !bHasItems;
	const TCHAR* InputIssue = !Supply && bFacilityPortsExpected ? TEXT("Input port disconnected")
		: bInputEmpty && bInputEmptyLastStep ? TEXT("Waiting for material") : nullptr;
	bInputEmptyLastStep = bInputEmpty;
	ShowWarning(*InputWarning, InputIssue, CellCenter(EntryCell) + MarkerHeight, Supply ? Waiting : Disconnected);

	const FName ExitItem = Network.GetItem(ExitCell, FConveyorNetwork::SlotsPerCell - 1);
	const TCHAR* OutputIssue = !Delivery && bFacilityPortsExpected ? TEXT("Output port disconnected")
		: Delivery && !ExitItem.IsNone() && !Delivery->CanExchange({}, {{ExitItem, 1}}) ? TEXT("Output full") : nullptr;
	const FVector OutputHeight = EntryCell == ExitCell ? FVector(0, 0, 135) : MarkerHeight;
	ShowWarning(*OutputWarning, OutputIssue, CellCenter(ExitCell) + OutputHeight, Delivery ? Waiting : Disconnected);

	const TCHAR* BeltIssue = nullptr;
	FVector BeltIssueLocation = FVector::ZeroVector;
	FColor BeltIssueColor = Waiting;
	TSet<FIntPoint> BlockedNow;
	for (int32 Index = Layout.Num() - 1; Index >= 0; --Index)
	{
		const FIntPoint Cell = Layout[Index].Cell;
		if (bFacilityPortsExpected && Cell == ExitCell)
		{
			continue;
		}
		const EConveyorOutputState State = Network.GetOutputState(Cell);
		if (State == EConveyorOutputState::Blocked)
		{
			BlockedNow.Add(Cell);
		}
		const bool bDisconnected = State == EConveyorOutputState::Unconnected
			|| State == EConveyorOutputState::PartiallyConnected;
		if (bDisconnected && BeltIssueColor != Disconnected)
		{
			BeltIssue = State == EConveyorOutputState::PartiallyConnected
				? TEXT("Branch disconnected") : TEXT("Belt output disconnected");
			BeltIssueLocation = CellCenter(Cell) + FVector(0, 0, 65);
			BeltIssueColor = Disconnected;
		}
		else if (!BeltIssue && State == EConveyorOutputState::Blocked && PreviouslyBlocked.Contains(Cell))
		{
			BeltIssue = TEXT("Belt backed up");
			BeltIssueLocation = CellCenter(Cell) + FVector(0, 0, 65);
		}
	}
	PreviouslyBlocked = MoveTemp(BlockedNow);
	ShowWarning(*BeltWarning, BeltIssue, BeltIssueLocation, BeltIssueColor);
}

FVector AConveyorLine::CellCenter(FIntPoint Cell) const
{
	return FVector(Cell.X * CellSize, Cell.Y * CellSize, 0.0);
}

bool AConveyorLine::UpdateItems()
{
	TArray<FTransform> Transforms;
	for (const FConveyorCellPlacement& Tile : Layout)
	{
		for (int32 Slot = 0; Slot < FConveyorNetwork::SlotsPerCell; ++Slot)
		{
			if (Network.GetItem(Tile.Cell, Slot).IsNone())
			{
				continue;
			}
			const double Along = ((Slot + 0.5) / FConveyorNetwork::SlotsPerCell - 0.5) * CellSize;
			const FIntPoint Direction = Network.GetItemDirection(Tile.Cell, Slot);
			const FVector Position = CellCenter(Tile.Cell) + FVector(Direction.X * Along, Direction.Y * Along, ItemHeight);
			Transforms.Emplace(FQuat::Identity, Position, FVector(0.22));
		}
	}
	ItemMesh->ClearInstances();
	ItemMesh->AddInstances(Transforms, false, false, false);
	return !Transforms.IsEmpty();
}
