#include "Outpost/RunSessionSave.h"

#include "Kismet/GameplayStatics.h"

FString URunSessionSave::GetSessionSlot(const FString& Profile)
{
	return Profile + TEXT("_Active");
}

FString URunSessionSave::ScopeSlot(const FString& Slot, const FGuid& ActiveRunId)
{
	return Slot.IsEmpty() || !ActiveRunId.IsValid() ? Slot : Slot + TEXT("_") + ActiveRunId.ToString(EGuidFormats::Digits);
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

FString URunSessionSave::ResolveSlot(const FString& Slot, const FString& Profile)
{
	FGuid ActiveRunId;
	return TryLoadActiveId(Profile, ActiveRunId) ? ScopeSlot(Slot, ActiveRunId) : FString();
}
