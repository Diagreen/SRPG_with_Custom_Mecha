#include "Assembly/HangarSortie.h"

#include "Assembly/AssemblyDefinition.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"

bool UHangarSortie::Queue(UWorld& Home, const TSoftObjectPtr<UWorld>& Destination, const UAssemblyDefinition& Assembly)
{
	const FString DestinationName = UWorld::RemovePIEPrefix(Destination.ToSoftObjectPath().GetLongPackageName());
	const FString HomeName = UWorld::RemovePIEPrefix(Home.GetPackage()->GetName());
	if (DestinationName == HomeName || !FPackageName::DoesPackageExist(DestinationName))
	{
		return false;
	}
	PendingAssembly = DuplicateObject<UAssemblyDefinition>(&Assembly, this);
	PendingDestination = FName(*DestinationName);
	PendingReturnMap = FName(*HomeName);
	return true;
}

const UAssemblyDefinition* UHangarSortie::Consume(UWorld& Destination, FName& OutReturnMap)
{
	if (!PendingAssembly || PendingDestination != FName(*UWorld::RemovePIEPrefix(Destination.GetPackage()->GetName())))
	{
		return nullptr;
	}
	OutReturnMap = PendingReturnMap;
	const UAssemblyDefinition* Assembly = PendingAssembly.Get();
	PendingAssembly = nullptr;
	PendingDestination = NAME_None;
	PendingReturnMap = NAME_None;
	return Assembly;
}
