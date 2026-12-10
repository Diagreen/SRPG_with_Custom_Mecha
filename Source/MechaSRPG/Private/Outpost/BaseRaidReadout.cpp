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
	const FBaseRaidSchedule Schedule = FBaseRaidSchedule::FromClockTicks(Clock->GetElapsedTicks(), WarningDays);
	if (Schedule.CurrentDay == DisplayedDay)
	{
		return;
	}
	DisplayedDay = Schedule.CurrentDay;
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
	Readout->SetText(FText::FromString(Text));
	UE_LOG(LogMechaSRPG, Display, TEXT("Base raid schedule: %s"), *Text);
}
