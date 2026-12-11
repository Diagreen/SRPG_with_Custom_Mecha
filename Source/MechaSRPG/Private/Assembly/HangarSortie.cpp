#include "Assembly/HangarSortie.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Kismet/GameplayStatics.h"
#include "MechaSRPG.h"
#include "Units/CombatUnit.h"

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

bool UHangarSortie::ApplySavedRoster(AActor& Owner, const TArray<uint8>& Data, const TArray<TObjectPtr<ACombatUnit>>& Units)
{
	const UHangarRosterSave* Saved = Cast<UHangarRosterSave>(UGameplayStatics::LoadGameFromMemory(Data));
	if (!Saved || Saved->Members.Num() != UHangarSortie::MemberCount || Saved->Members.Num() != Units.Num())
	{
		return false;
	}

	TArray<FHangarMember> Members;
	TSet<const UPilotDefinition*> Pilots;
	for (const FHangarSavedMember& Entry : Saved->Members)
	{
		const UAssemblyLoadoutSave* Loadout = Cast<UAssemblyLoadoutSave>(UGameplayStatics::LoadGameFromMemory(Entry.Loadout));
		UAssemblyDefinition* Assembly = Loadout ? Loadout->RestoreFromAssetManager(&Owner) : nullptr;
		UPilotDefinition* Pilot = Entry.Pilot.LoadSynchronous();
		if (!IsValid(Assembly) || !IsValid(Pilot) || Pilots.Contains(Pilot))
		{
			return false;
		}
		Pilots.Add(Pilot);
		Members.Add({Assembly, Pilot});
	}

	for (int32 Index = 0; Index < Members.Num(); ++Index)
	{
		ACombatUnit* Unit = Units[Index].Get();
		const FHangarMember& Member = Members[Index];
		if (!IsValid(Unit) || !Unit->TryEquipAssembly(Member.Assembly) || !Unit->TryAssignPilot(Member.Pilot))
		{
			return false;
		}
		UE_LOG(LogMechaSRPG, Display, TEXT("Expedition roster unit=%d frame=%s pilot=%s"),
			Index + 1, *Member.Assembly->DisplayName.ToString(), *Member.Pilot->DisplayName.ToString());
	}
	return true;
}
