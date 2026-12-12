#include "Outpost/BaseRaidReadout.h"

#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "MechaSRPG.h"
#include "Outpost/BaseConstructionCoordinator.h"
#include "Outpost/PlanetResearchSubsystem.h"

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

bool ABaseRaidReadout::UsesClock(const ABaseConstructionCoordinator* InClock) const
{
	return IsValid(Clock) && Clock.Get() == InClock;
}

int32 ABaseRaidReadout::GetEffectiveWarningDays() const
{
	const UPlanetResearchSubsystem* Research = GetWorld()->GetSubsystem<UPlanetResearchSubsystem>();
	return Research && !EarlyWarningResearch.IsNone() && Research->IsCompleted(EarlyWarningResearch)
		? FBaseRaidSchedule::MaxWarningDays : WarningDays;
}

FString ABaseRaidReadout::GetScheduleText() const
{
	if (!IsValid(Clock))
	{
		return TEXT("Raid clock unavailable");
	}
	const FBaseRaidSchedule Schedule = FBaseRaidSchedule::FromClockTicks(Clock->GetElapsedTicks(), GetEffectiveWarningDays());
	switch (Schedule.Phase)
	{
	case EBaseRaidSchedulePhase::Warning:
		return FString::Printf(TEXT("Raid warning | %lld day(s) left | Day %lld"), Schedule.DaysUntilRaid, Schedule.RaidDay);
	case EBaseRaidSchedulePhase::Arrival:
		return FString::Printf(TEXT("Raid arrival | Day %lld"), Schedule.RaidDay);
	default:
		return FString::Printf(TEXT("Day %lld | Next raid: day %lld"), Schedule.CurrentDay, Schedule.RaidDay);
	}
}

void ABaseRaidReadout::RefreshSchedule()
{
	const int64 Tick = Clock->GetElapsedTicks();
	const int32 Rate = Clock->GetClockRate();
	const bool bPaused = Clock->IsClockPaused();
	const int32 EffectiveWarningDays = GetEffectiveWarningDays();
	if (Tick == DisplayedTick && Rate == DisplayedRate && bPaused == bDisplayedPaused
		&& EffectiveWarningDays == DisplayedWarningDays)
	{
		return;
	}
	const FBaseRaidSchedule Schedule = FBaseRaidSchedule::FromClockTicks(Tick, EffectiveWarningDays);
	const bool bScheduleChanged = Schedule.CurrentDay != DisplayedDay || EffectiveWarningDays != DisplayedWarningDays;
	DisplayedTick = Tick;
	DisplayedDay = Schedule.CurrentDay;
	DisplayedRate = Rate;
	DisplayedWarningDays = EffectiveWarningDays;
	bDisplayedPaused = bPaused;
	FString Text = GetScheduleText();
	if (bScheduleChanged)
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
