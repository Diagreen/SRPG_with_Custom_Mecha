#include "Outpost/RunResultDisplay.h"

#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/FleetScoreSave.h"
#include "Outpost/RunSessionSave.h"
#include "Production/ConveyorCheckpoint.h"
#include "Production/ResourceInventoryComponent.h"
#include "TimerManager.h"

namespace
{
	constexpr float CoreDepartureSeconds = 2.0f;
	constexpr double CoreDepartureHeightCm = 700.0;
}

ARunResultDisplay::ARunResultDisplay()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("RunResult"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24);
	Readout->SetText(FText::GetEmpty());
}

void ARunResultDisplay::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(Clock) || !IsValid(Core) || ResultSaveSlot.IsEmpty())
	{
		return;
	}
	if (!URunSessionSave::TryLoadActiveId(ResultSaveSlot, ActiveRunId))
	{
		bRunFinished = true;
		Readout->SetText(FText::FromString(TEXT("Run session unavailable")));
		return;
	}
	if (IsValid(Checkpoint))
	{
		Checkpoint->ConfigureRunCheckpoint(ResultSaveSlot, ActiveRunId);
		if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
		{
			EnableInput(Player);
			if (InputComponent)
			{
				InputComponent->BindKey(EKeys::N, IE_Pressed, this, &ARunResultDisplay::StartNextRunFromInput);
			}
		}
	}
	const FString ResultSlot = GetResultSlot();
	if (UGameplayStatics::DoesSaveGameExist(ResultSlot, 0))
	{
		const URunResultSave* Saved = Cast<URunResultSave>(UGameplayStatics::LoadGameFromSlot(ResultSlot, 0));
		if (Saved && Saved->Version == URunResultSave::CurrentVersion)
		{
			ShowResult(*Saved, false);
		}
		else
		{
			bRunFinished = true;
			Readout->SetText(FText::FromString(TEXT("Run result unavailable")));
		}
		return;
	}
	Clock->OnConstructionChanged.AddUObject(this, &ARunResultDisplay::RefreshAtDeadline);
	GetWorldTimerManager().SetTimerForNextTick(this, &ARunResultDisplay::RestoreActiveCheckpoint);
}

FString ARunResultDisplay::GetResultSlot() const
{
	return URunSessionSave::ScopeSlot(ResultSaveSlot, ActiveRunId);
}

FString ARunResultDisplay::GetSessionSlot() const
{
	return URunSessionSave::GetSessionSlot(ResultSaveSlot);
}

void ARunResultDisplay::RestoreActiveCheckpoint()
{
	if (IsValid(Checkpoint) && Checkpoint->HasCheckpoint() && !Checkpoint->RestoreLogistics())
	{
		UE_LOG(LogMechaSRPG, Warning, TEXT("Could not restore the active run checkpoint"));
	}
	RefreshAtDeadline();
}

bool ARunResultDisplay::StartNextRun()
{
	if (!bCanStartNextRun)
	{
		return false;
	}
	URunSessionSave* Session = NewObject<URunSessionSave>();
	Session->RunId = FGuid::NewGuid();
	if (!UGameplayStatics::SaveGameToSlot(Session, GetSessionSlot(), 0))
	{
		return false;
	}
	bCanStartNextRun = false;
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
	return true;
}

void ARunResultDisplay::StartNextRunFromInput()
{
	StartNextRun();
}

void ARunResultDisplay::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.RemoveAll(this);
	}
	if (ResultPanel)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(ResultPanel.ToSharedRef());
		}
		ResultPanel.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ARunResultDisplay::RefreshAtDeadline()
{
	if (bCoreLossReported || Clock->GetElapsedDays() >= FRunOutcome::DeadlineDays)
	{
		ResolveAndSave(bCoreLossReported);
	}
}

bool ARunResultDisplay::ReportCoreLoss()
{
	if (bRunFinished || !IsValid(Clock) || !IsValid(Core) || ResultSaveSlot.IsEmpty())
	{
		return false;
	}
	bCoreLossReported = true;
	return ResolveAndSave(true);
}

bool ARunResultDisplay::ResolveAndSave(bool bCoreLost)
{
	if (bRunFinished || bResolving || !IsValid(Core))
	{
		return false;
	}
	TGuardValue<bool> Resolving(bResolving, true);
	const UResourceInventoryComponent* Inventory = Core->FindComponentByClass<UResourceInventoryComponent>();
	FRunOutcome Outcome;
	if (!Inventory || !FRunOutcome::TryResolve(Clock->GetElapsedTicks(), bCoreLost,
		Inventory->GetStockSnapshot(), ScorePerUnit, Outcome))
	{
		Readout->SetText(FText::FromString(TEXT("Run result unavailable")));
		return false;
	}
	URunResultSave* Save = NewObject<URunResultSave>();
	Save->bCoreLost = Outcome.End == ERunEnd::CoreLost;
	Save->CompletedDays = Outcome.CompletedDays;
	Save->Score = Outcome.Score;
	Save->Recovered = MoveTemp(Outcome.Recovered);
	if (!UGameplayStatics::SaveGameToSlot(Save, GetResultSlot(), 0))
	{
		Readout->SetText(FText::FromString(TEXT("Run result could not be saved")));
		return false;
	}
	ShowResult(*Save, true);
	return true;
}

void ARunResultDisplay::ShowResult(const URunResultSave& Result, bool bPlayDeparture)
{
	bRunFinished = true;
	Clock->StopClockForRunEnd();
	int64 FleetTotal = 0;
	const bool bScoreRecorded = UFleetScoreSave::TryCreditResult(ResultSaveSlot, GetResultSlot(), Result.Score, FleetTotal);
	bCanStartNextRun = bScoreRecorded && IsValid(Checkpoint);
	const FString FleetScore = bScoreRecorded ? FString::Printf(TEXT("Fleet score %lld"), FleetTotal)
		: TEXT("Fleet score unavailable | Reload to retry");
	TArray<FName> Resources;
	Result.Recovered.GetKeys(Resources);
	Resources.Sort(FNameLexicalLess());
	TArray<FString> RecoveryItems;
	for (const FName Resource : Resources)
	{
		const int32 Quantity = Result.Recovered.FindChecked(Resource);
		if (Quantity > 0)
		{
			RecoveryItems.Add(FString::Printf(TEXT("%s x%d"), *Resource.ToString(), Quantity));
		}
	}
	const FString Recovery = RecoveryItems.IsEmpty() ? TEXT("None") : FString::Join(RecoveryItems, TEXT(" | "));
	const FText Summary = FText::FromString(FString::Printf(TEXT("%s\nDay %lld | Score %lld\nRecovered: %s\n%s%s"),
		Result.bCoreLost ? TEXT("Core lost") : TEXT("Return complete"), Result.CompletedDays, Result.Score,
		*Recovery, *FleetScore, bCanStartNextRun ? TEXT("\n[N] Start next run") : TEXT("")));
	Readout->SetText(Summary);
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			ResultPanel = SNew(SBox)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.Visibility(EVisibility::HitTestInvisible)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(FLinearColor(0.015f, 0.025f, 0.035f, 1.0f))
					.Padding(FMargin(32.0f, 22.0f))
					[
						SNew(STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 16))
						.Text(Summary)
					]
				];
			Viewport->AddViewportWidgetContent(ResultPanel.ToSharedRef(), 30);
			Readout->SetVisibility(false);
		}
	}
	UE_LOG(LogMechaSRPG, Display, TEXT("Run result day=%lld score=%lld coreLost=%d"),
		Result.CompletedDays, Result.Score, Result.bCoreLost);
	if (!Result.bCoreLost)
	{
		if (bPlayDeparture)
		{
			DepartureOrigin = Core->GetActorLocation();
			DepartureElapsed = 0.0f;
			Core->SetActorEnableCollision(false);
			SetActorTickEnabled(true);
		}
		else
		{
			CompleteDeparture();
		}
	}
}

void ARunResultDisplay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsValid(Core))
	{
		SetActorTickEnabled(false);
		return;
	}
	DepartureElapsed += DeltaSeconds;
	const double Alpha = FMath::Clamp(DepartureElapsed / CoreDepartureSeconds, 0.0f, 1.0f);
	const FVector Offset(0.0, 0.0, CoreDepartureHeightCm * Alpha * Alpha);
	Core->SetActorLocation(DepartureOrigin + Offset);
	if (Alpha >= 1.0)
	{
		CompleteDeparture();
	}
}

void ARunResultDisplay::CompleteDeparture()
{
	SetActorTickEnabled(false);
	Core->SetActorHiddenInGame(true);
	Core->SetActorEnableCollision(false);
}
