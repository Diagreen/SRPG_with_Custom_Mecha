#include "Outpost/RunSessionSave.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/SecureHash.h"

FString URunSessionSave::GetSessionSlot(const FString& Profile)
{
	return Profile + TEXT("_Active");
}

FString URunSessionSave::ScopeSlot(const FString& Slot, const FGuid& ActiveRunId)
{
	return Slot.IsEmpty() || !ActiveRunId.IsValid() ? Slot : Slot + TEXT("_") + ActiveRunId.ToString(EGuidFormats::Digits);
}

FGuid URunSessionSave::GetCheckpointRunId(const FString& Profile, const FGuid& ActiveRunId)
{
	if (ActiveRunId.IsValid() || Profile.IsEmpty())
	{
		return ActiveRunId;
	}
	// The first run has no session file yet. Every participating map derives the same checkpoint ID.
	const FString Key = TEXT("MechaSRPG.InitialRun:") + Profile.ToLower();
	const FTCHARToUTF8 Bytes(*Key);
	const FString Hash = FMD5::HashBytes(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length());
	FGuid InitialRunId;
	FGuid::ParseExact(Hash, EGuidFormats::Digits, InitialRunId);
	return InitialRunId;
}

bool URunSessionSave::TryLoadActiveId(const FString& Profile, FGuid& ActiveRunId)
{
	ActiveRunId.Invalidate();
	if (Profile.IsEmpty())
	{
		return true;
	}
	const FString SessionSlot = GetSessionSlot(Profile);
	if (!UGameplayStatics::DoesSaveGameExist(SessionSlot, 0))
	{
		return true;
	}
	const URunSessionSave* Session = Cast<URunSessionSave>(UGameplayStatics::LoadGameFromSlot(SessionSlot, 0));
	if (!Session || Session->Version != CurrentVersion || !Session->RunId.IsValid())
	{
		return false;
	}
	ActiveRunId = Session->RunId;
	return true;
}

FString URunSessionSave::ResolveSlot(const FString& Slot, const FString& Profile, FGuid& CheckpointRunId)
{
	CheckpointRunId.Invalidate();
	FGuid ActiveRunId;
	if (!TryLoadActiveId(Profile, ActiveRunId))
	{
		return FString();
	}
	CheckpointRunId = GetCheckpointRunId(Profile, ActiveRunId);
	return ScopeSlot(Slot, ActiveRunId);
}
