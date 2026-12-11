#include "Outpost/ExpeditionShipyard.h"

#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Production/ResourceInventoryComponent.h"

AExpeditionShipyard::AExpeditionShipyard()
{
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ShipyardReadout"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24);
}

void AExpeditionShipyard::BeginPlay()
{
	Super::BeginPlay();
	RestoreConstruction(CompletionTick);
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.AddUObject(this, &AExpeditionShipyard::RefreshConstruction);
	}
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::J, IE_Pressed, this, &AExpeditionShipyard::StartFromInput);
		}
	}
}

void AExpeditionShipyard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool AExpeditionShipyard::TryStartConstruction()
{
	if (bStarting || CompletionTick != INDEX_NONE || !IsValid(Clock) || Clock->IsRunClockStopped()
		|| !IsValid(StockOwner) || ConstructionCost.IsEmpty() || ConstructionTicks <= 0)
	{
		return false;
	}
	const int64 StartTick = Clock->GetElapsedTicks();
	if (StartTick > MAX_int64 - ConstructionTicks)
	{
		return false;
	}
	TGuardValue<bool> Starting(bStarting, true);
	UResourceInventoryComponent* Inventory = StockOwner->FindComponentByClass<UResourceInventoryComponent>();
	if (!Inventory || !Inventory->TryExchange(ConstructionCost, {}))
	{
		return false;
	}
	CompletionTick = StartTick + ConstructionTicks;
	RefreshConstruction();
	UE_LOG(LogMechaSRPG, Display, TEXT("Expedition construction started tick=%lld due=%lld"), StartTick, CompletionTick);
	return true;
}

bool AExpeditionShipyard::HasCompletedVessel() const
{
	return CompletionTick != INDEX_NONE && IsValid(Clock) && GetRemainingTicks() == 0;
}

int64 AExpeditionShipyard::GetRemainingTicks() const
{
	return FMath::Max<int64>(0, CompletionTick - Clock->GetElapsedTicks());
}

void AExpeditionShipyard::RefreshConstruction()
{
	if (CompletionTick == INDEX_NONE)
	{
		return;
	}
	const int64 Remaining = GetRemainingTicks();
	if (DisplayedRemaining == Remaining)
	{
		return;
	}
	DisplayedRemaining = Remaining;
	if (Remaining == 0)
	{
		Readout->SetText(FText::FromString(TEXT("Expedition vessel ready")));
		UE_LOG(LogMechaSRPG, Display, TEXT("Expedition construction completed tick=%lld"), Clock->GetElapsedTicks());
	}
	else
	{
		Readout->SetText(FText::FromString(FString::Printf(TEXT("Expedition vessel | %lld ticks remaining"), Remaining)));
	}
}

void AExpeditionShipyard::RestoreConstruction(int64 SavedCompletionTick)
{
	CompletionTick = SavedCompletionTick;
	DisplayedRemaining = INDEX_NONE;
	if (CompletionTick == INDEX_NONE)
	{
		Readout->SetText(FText::FromString(TEXT("Expedition shipyard | [J] Build vessel")));
	}
	RefreshConstruction();
}

void AExpeditionShipyard::StartFromInput()
{
	if (!TryStartConstruction() && CompletionTick == INDEX_NONE)
	{
		Readout->SetText(FText::FromString(TEXT("Vessel unavailable | Check materials")));
	}
}
