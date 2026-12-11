#include "Assembly/HangarSortie.h"

#include "Assembly/AssemblyDefinition.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "Units/PilotDefinition.h"

bool UHangarSortie::Queue(UWorld& Home, const TSoftObjectPtr<UWorld>& Destination, const TArray<FHangarMember>& Members)
{
	const FString DestinationName = UWorld::RemovePIEPrefix(Destination.ToSoftObjectPath().GetLongPackageName());
	const FString HomeName = UWorld::RemovePIEPrefix(Home.GetPackage()->GetName());
	if (Members.Num() != MemberCount || DestinationName == HomeName || !FPackageName::DoesPackageExist(DestinationName))
	{
		return false;
	}

	TArray<FHangarMember> Snapshot = Members;
	for (FHangarMember& Member : Snapshot)
	{
		if (!IsValid(Member.Assembly) || !IsValid(Member.Pilot))
		{
			return false;
		}
		Member.Assembly = DuplicateObject<UAssemblyDefinition>(Member.Assembly.Get(), this);
	}
	PendingMembers = MoveTemp(Snapshot);
	PendingDestination = FName(*DestinationName);
	PendingReturnMap = FName(*HomeName);
	return true;
}

TArray<FHangarMember> UHangarSortie::Consume(UWorld& Destination, FName& OutReturnMap)
{
	if (PendingMembers.IsEmpty() || PendingDestination != FName(*UWorld::RemovePIEPrefix(Destination.GetPackage()->GetName())))
	{
		return {};
	}
	OutReturnMap = PendingReturnMap;
	PendingDestination = NAME_None;
	PendingReturnMap = NAME_None;
	return MoveTemp(PendingMembers);
}
