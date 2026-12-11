#include "Outpost/RunResultDisplay.h"

#include "Components/TextRenderComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Production/ResourceInventoryComponent.h"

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
	if (UGameplayStatics::DoesSaveGameExist(ResultSaveSlot, 0))
	{
		const URunResultSave* Saved = Cast<URunResultSave>(UGameplayStatics::LoadGameFromSlot(ResultSaveSlot, 0));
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
	RefreshAtDeadline();
}

void ARunResultDisplay::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.RemoveAll(this);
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
	if (!UGameplayStatics::SaveGameToSlot(Save, ResultSaveSlot, 0))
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
	Readout->SetText(FText::FromString(FString::Printf(TEXT("%s\nDay %lld | Score %lld"),
		Result.bCoreLost ? TEXT("Core lost") : TEXT("Return complete"), Result.CompletedDays, Result.Score)));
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
