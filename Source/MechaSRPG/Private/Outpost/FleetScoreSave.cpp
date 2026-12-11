#include "Outpost/FleetScoreSave.h"

#include "Kismet/GameplayStatics.h"

FString UFleetScoreSave::GetScoreSlot(const FString& RunProfile)
{
	return RunProfile + TEXT("_FleetScore");
}

bool UFleetScoreSave::TryCreditResult(const FString& RunProfile, const FString& ResultId, int64 Score, int64& Total)
{
	if (RunProfile.IsEmpty() || ResultId.IsEmpty() || Score < 0)
	{
		return false;
	}
	const FString Slot = GetScoreSlot(RunProfile);
	UFleetScoreSave* Ledger = UGameplayStatics::DoesSaveGameExist(Slot, 0)
		? Cast<UFleetScoreSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0))
		: NewObject<UFleetScoreSave>();
	if (!Ledger || Ledger->Version != CurrentVersion)
	{
		return false;
	}
	int64 NewTotal = 0;
	for (const auto& Entry : Ledger->ResultScores)
	{
		if (Entry.Key.IsEmpty() || Entry.Value < 0 || Entry.Value > MAX_int64 - NewTotal)
		{
			return false;
		}
		NewTotal += Entry.Value;
	}
	if (const int64* Existing = Ledger->ResultScores.Find(ResultId))
	{
		if (*Existing != Score)
		{
			return false;
		}
	}
	else
	{
		if (Score > MAX_int64 - NewTotal)
		{
			return false;
		}
		Ledger->ResultScores.Add(ResultId, Score);
		if (!UGameplayStatics::SaveGameToSlot(Ledger, Slot, 0))
		{
			return false;
		}
		NewTotal += Score;
	}
	Total = NewTotal;
	return true;
}
