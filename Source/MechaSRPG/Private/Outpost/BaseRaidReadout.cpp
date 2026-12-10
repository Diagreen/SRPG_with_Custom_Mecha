#include "Outpost/BaseRaidReadout.h"

#include "Components/TextRenderComponent.h"
#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"

ABaseRaidReadout::ABaseRaidReadout()
{
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("RaidSchedule"));
	SetRootComponent(Readout);
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(24);
}

void ABaseRaidReadout::BeginPlay()
{
	Super::BeginPlay();
	DisplayedDay = INDEX_NONE;
	if (!IsValid(Clock))
	{
		Readout->SetText(FText::FromString(TEXT("Raid clock unavailable")));
		return;
	}
	Clock->OnConstructionChanged.AddUObject(this, &ABaseRaidReadout::RefreshSchedule);
	RefreshSchedule();
}

void ABaseRaidReadout::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Clock))
	{
		Clock->OnConstructionChanged.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ABaseRaidReadout::RefreshSchedule()
{
	const int64 Tick = Clock->GetElapsedTicks();
	const int32 Rate = Clock->GetClockRate();
	const bool bPaused = Clock->IsClockPaused();
	if (Tick == DisplayedTick && Rate == DisplayedRate && bPaused == bDisplayedPaused)
	{
		return;
	}
	const FBaseRaidSchedule Schedule = FBaseRaidSchedule::FromClockTicks(Tick, WarningDays);
	const bool bDayChanged = Schedule.CurrentDay != DisplayedDay;
	DisplayedTick = Tick;
	DisplayedDay = Schedule.CurrentDay;
	DisplayedRate = Rate;
	bDisplayedPaused = bPaused;
	FString Text;
	switch (Schedule.Phase)
	{
	case EBaseRaidSchedulePhase::Waiting:
		Text = FString::Printf(TEXT("Day %lld | Next raid: day %lld"), Schedule.CurrentDay, Schedule.RaidDay);
		break;
	case EBaseRaidSchedulePhase::Warning:
		Text = FString::Printf(TEXT("Raid warning | %lld day(s) left | Day %lld"), Schedule.DaysUntilRaid, Schedule.RaidDay);
		break;
	case EBaseRaidSchedulePhase::Arrival:
		Text = FString::Printf(TEXT("Raid arrival | Day %lld"), Schedule.RaidDay);
		break;
	}
	if (bDayChanged)
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Base raid schedule: %s"), *Text);
	}
	constexpr int64 MinutesPerDay = 24 * 60;
	const int64 MinuteOfDay = (Tick % ABaseConstructionCoordinator::TicksPerDay) * MinutesPerDay
		/ ABaseConstructionCoordinator::TicksPerDay;
	Text += FString::Printf(TEXT("\n%02lld:%02lld | %dx%s"), MinuteOfDay / 60, MinuteOfDay % 60,
		Rate, bPaused ? TEXT(" Paused") : TEXT(""));
	if (Clock->HasClockControls())
	{
		Text += TEXT("\n[Space] Pause / Resume  [Right bracket] Speed");
	}
	Readout->SetText(FText::FromString(Text));
}
