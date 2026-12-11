#include "MechaSRPGGameModeBase.h"
#include "MechaSRPG.h"
#include "Assembly/HangarSortie.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Outpost/RunCheckpointSave.h"
#include "Outpost/RunSessionSave.h"
#include "Production/ConveyorCheckpointSave.h"
#include "Units/PartDamageTarget.h"

AMechaSRPGGameModeBase::AMechaSRPGGameModeBase()
{
}

void AMechaSRPGGameModeBase::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogMechaSRPG, Log, TEXT("MechaSRPG game mode started."));
	const FString Site = UGameplayStatics::ParseOption(OptionsString, TEXT("SettlementSite"));
	if (Site.IsEmpty() || !UGameplayStatics::GetCurrentLevelName(this).Equals(TEXT("L_Test_ExpeditionSettlement")))
	{
		return;
	}

	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AMechaSRPGGameModeBase::ReturnToExpeditionShipyard);
			InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &AMechaSRPGGameModeBase::OpenSettlementDefense);
		}
	}

	FGuid RunId;
	const FString Slot = URunSessionSave::ResolveSlot(TEXT("BaseBuildLogistics"), TEXT("BaseBuildRunResult"), RunId);
	const UConveyorCheckpointSave* Checkpoint = Cast<UConveyorCheckpointSave>(URunCheckpointSave::LoadSection(Slot, RunId));
	const FExpeditionSettlement* Settlement = Checkpoint ? Checkpoint->ExpeditionSettlements.Find(FName(*Site)) : nullptr;
	TArray<TObjectPtr<ACombatUnit>> Units;
	for (TActorIterator<APartDamageTarget> Unit(GetWorld()); Unit; ++Unit)
	{
		Units.Add(*Unit);
	}
	Units.Sort([](const ACombatUnit& Left, const ACombatUnit& Right)
	{
		return Left.GetActorLocation().Y < Right.GetActorLocation().Y;
	});
	if (Settlement && UHangarSortie::ApplySavedRoster(*this, Settlement->Garrison, Units))
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Settlement garrison deployed site=%s units=%d"), *Site, Units.Num());
		return;
	}
	for (ACombatUnit* Unit : Units)
	{
		Unit->SetActorHiddenInGame(true);
		Unit->SetActorEnableCollision(false);
	}
	UE_LOG(LogMechaSRPG, Warning, TEXT("Settlement garrison unavailable site=%s"), *Site);
}

void AMechaSRPGGameModeBase::ReturnToExpeditionShipyard()
{
	UGameplayStatics::OpenLevel(this, TEXT("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild"));
}

void AMechaSRPGGameModeBase::OpenSettlementDefense()
{
	UGameplayStatics::OpenLevel(this, TEXT("/Game/MechaSRPG/Maps/Test/L_Test_ExpeditionSettlementDefense"),
		true, TEXT("SettlementSite=") + UGameplayStatics::ParseOption(OptionsString, TEXT("SettlementSite")));
}
