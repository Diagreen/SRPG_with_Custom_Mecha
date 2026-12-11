#include "Outpost/RunCheckpointSave.h"

#include "Kismet/GameplayStatics.h"

FString URunCheckpointSave::GetRunSlot(const FGuid& RunId)
{
	return TEXT("RunCheckpoint_") + RunId.ToString(EGuidFormats::Digits);
}

bool URunCheckpointSave::HasSection(const FString& Slot, const FGuid& RunId)
{
	if (Slot.IsEmpty())
	{
		return false;
	}
	if (RunId.IsValid())
	{
		const FString RunSlot = GetRunSlot(RunId);
		if (UGameplayStatics::DoesSaveGameExist(RunSlot, 0))
		{
			const URunCheckpointSave* Stored = Cast<URunCheckpointSave>(UGameplayStatics::LoadGameFromSlot(RunSlot, 0));
			if (!Stored || Stored->Version != CurrentVersion || Stored->Sections.Contains(Slot))
			{
				return true;
			}
		}
	}
	return UGameplayStatics::DoesSaveGameExist(Slot, 0);
}

USaveGame* URunCheckpointSave::LoadSection(const FString& Slot, const FGuid& RunId)
{
	if (Slot.IsEmpty())
	{
		return nullptr;
	}
	if (RunId.IsValid())
	{
		const FString RunSlot = GetRunSlot(RunId);
		if (UGameplayStatics::DoesSaveGameExist(RunSlot, 0))
		{
			const URunCheckpointSave* Stored = Cast<URunCheckpointSave>(UGameplayStatics::LoadGameFromSlot(RunSlot, 0));
			if (!Stored || Stored->Version != CurrentVersion)
			{
				return nullptr;
			}
			if (const FRunCheckpointSection* Section = Stored->Sections.Find(Slot))
			{
				return UGameplayStatics::LoadGameFromMemory(Section->Data);
			}
		}
	}
	return UGameplayStatics::LoadGameFromSlot(Slot, 0);
}

bool URunCheckpointSave::SaveSection(USaveGame* Section, const FString& Slot, const FGuid& RunId)
{
	if (!Section || Slot.IsEmpty())
	{
		return false;
	}
	if (!RunId.IsValid())
	{
		return UGameplayStatics::SaveGameToSlot(Section, Slot, 0);
	}
	const FString RunSlot = GetRunSlot(RunId);
	URunCheckpointSave* Stored = UGameplayStatics::DoesSaveGameExist(RunSlot, 0)
		? Cast<URunCheckpointSave>(UGameplayStatics::LoadGameFromSlot(RunSlot, 0))
		: NewObject<URunCheckpointSave>();
	if (!Stored || Stored->Version != CurrentVersion)
	{
		return false;
	}
	FRunCheckpointSection Payload;
	if (!UGameplayStatics::SaveGameToMemory(Section, Payload.Data))
	{
		return false;
	}
	Stored->Sections.Add(Slot, MoveTemp(Payload));
	return UGameplayStatics::SaveGameToSlot(Stored, RunSlot, 0);
}
