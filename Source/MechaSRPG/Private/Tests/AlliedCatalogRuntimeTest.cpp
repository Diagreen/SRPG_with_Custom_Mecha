#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ObjectLibrary.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/CombatUnit.h"
#include "UObject/UnrealType.h"

namespace
{
	template<typename AssetType>
	TArray<AssetType*> LoadAlliedCatalog(const TCHAR* Path)
	{
		UObjectLibrary* Catalog = UObjectLibrary::CreateLibrary(AssetType::StaticClass(), false, false);
		Catalog->LoadAssetDataFromPath(Path);
		Catalog->LoadAssetsFromAssetData();
		TArray<AssetType*> Assets;
		Catalog->GetObjects(Assets);
		return Assets;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlliedCatalogRuntimeTest, "MechaSRPG.Assembly.AlliedCatalog.Runtime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAlliedCatalogRuntimeTest::RunTest(const FString& Parameters)
{
	const TArray<UAssemblyDefinition*> Presets = LoadAlliedCatalog<UAssemblyDefinition>(
		TEXT("/Game/MechaSRPG/Mecha/Modular/Allied/Presets"));
	const TArray<UUnitFrameDefinition*> Frames = LoadAlliedCatalog<UUnitFrameDefinition>(
		TEXT("/Game/MechaSRPG/Mecha/Modular/Allied/Frames"));
	const TArray<UPartDefinition*> Parts = LoadAlliedCatalog<UPartDefinition>(
		TEXT("/Game/MechaSRPG/Mecha/Modular/Allied/Parts"));
	if (!TestTrue(TEXT("Several base frames are authored"), Frames.Num() > 1))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());

	TMap<FName, TSet<FName>> FitsByPart;
	TArray<TObjectPtr<UPartDefinition>> SaveCatalog;
	SaveCatalog.Append(Parts);
	const FMapProperty* SavedPartIds =
		FindFProperty<FMapProperty>(UAssemblyLoadoutSave::StaticClass(), TEXT("PartIdsByMount"));
	if (!TestNotNull(TEXT("Serialized part IDs"), SavedPartIds))
	{
		return false;
	}
	TSet<FName> PartIds;
	int32 FitCount = 0;
	int32 RejectionCount = 0;
	for (const UPartDefinition* Part : Parts)
	{
		TestFalse(Part->GetName() + TEXT(" has a unique ID"), PartIds.Contains(Part->PartId));
		PartIds.Add(Part->PartId);
	}
	for (UUnitFrameDefinition* Frame : Frames)
	{
		const UAssemblyDefinition* const* Default = Presets.FindByPredicate([Frame](const UAssemblyDefinition* Preset)
		{
			return Preset->Frame == Frame;
		});
		if (!TestNotNull(Frame->GetName() + TEXT(" default preset"), Default))
		{
			continue;
		}
		ACombatUnit* Unit = World->SpawnActor<ACombatUnit>();
		if (!TestNotNull(TEXT("Combat unit"), Unit))
		{
			return false;
		}
		ON_SCOPE_EXIT { Unit->Destroy(); };
		UAssemblyDefinition* Candidate = NewObject<UAssemblyDefinition>();
		Candidate->Frame = Frame;
		Candidate->Mounts = (*Default)->Mounts;
		if (!TestTrue(Frame->GetName() + TEXT(" default loadout equips"), Unit->TryEquipAssembly(Candidate)))
		{
			continue;
		}

		for (const FUnitFrameMount& Socket : Frame->Mounts)
		{
			FAssemblyMount* Mount = Candidate->Mounts.FindByPredicate([&Socket](const FAssemblyMount& Entry)
			{
				return Entry.MountId == Socket.MountId;
			});
			if (!Mount)
			{
				continue;
			}
			UPartDefinition* DefaultPart = Mount->Part;
			int32 AlternativeBodies = 0;
			for (UPartDefinition* Part : Parts)
			{
				if (Part->Slot != Socket.Slot || !Part->Mesh)
				{
					continue;
				}
				const FString Label = Frame->FrameId.ToString() + TEXT("/") + Socket.MountId.ToString()
					+ TEXT("/") + Part->PartId.ToString();
				const UPartDefinition* PreviousPart = Unit->GetEquippedPart(Socket.MountId);
				Mount->Part = Part;
				const bool bExpectedFit = Part->CompatibleInterfaces.Contains(Socket.InterfaceId);
				const bool bEquipped = Unit->TryEquipAssembly(Candidate);
				TestEqual(Label + TEXT(" actual fit follows interface data"), bEquipped, bExpectedFit);
				if (!bEquipped)
				{
					++RejectionCount;
					TestTrue(Label + TEXT(" keeps prior mounted part"), Unit->GetEquippedPart(Socket.MountId) == PreviousPart);
					continue;
				}
				++FitCount;
				if (Socket.MountId == FName(TEXT("Body")) && Part != DefaultPart)
				{
					++AlternativeBodies;
					if (AlternativeBodies == 1)
					{
						UAssemblyLoadoutSave* Save = NewObject<UAssemblyLoadoutSave>();
						TestTrue(Label + TEXT(" body can be saved"), Save->Capture(**Default, *Candidate));
						const UAssemblyDefinition* Restored = Save->BuildAssembly(**Default, SaveCatalog, Save);
						TestTrue(Label + TEXT(" body restores onto the same frame"),
							Restored && Restored->Frame == Frame && Restored->Mounts.ContainsByPredicate(
								[Part, &Socket](const FAssemblyMount& Entry)
								{
									return Entry.MountId == Socket.MountId && Entry.Part == Part;
								}));
						// Recreate a saved body ID from before the frame mesh became a part.
						SavedPartIds->ContainerPtrToValuePtr<TMap<FName, FName>>(Save)->Add(
							Socket.MountId, FName(TEXT("Allied_Core")));
						Restored = Save->BuildAssembly(**Default, SaveCatalog, Save);
						TestTrue(Label + TEXT(" legacy core restores the default body"),
							Restored && Restored->Frame == Frame && Restored->Mounts.ContainsByPredicate(
								[DefaultPart, &Socket](const FAssemblyMount& Entry)
								{
									return Entry.MountId == Socket.MountId && Entry.Part == DefaultPart;
								}));
					}
				}
				FitsByPart.FindOrAdd(Part->PartId).Add(Frame->FrameId);
				int32 Health = 0;
				TestTrue(Label + TEXT(" mounted part exists with correct health"),
					Unit->GetEquippedPart(Socket.MountId) == Part && Unit->GetPartHealth(Socket.MountId, Health)
					&& Health == Part->MaxHealth);
				TInlineComponentArray<UStaticMeshComponent*> Visuals(Unit);
				TestTrue(Label + TEXT(" mesh uses the authored socket transform"),
					Visuals.ContainsByPredicate([Part, &Socket](const UStaticMeshComponent* Visual)
					{
						return Visual->GetStaticMesh() == Part->Mesh && Visual->IsVisible()
							&& Visual->GetRelativeTransform().Equals(Socket.RelativeTransform);
					}));
			}
			Mount->Part = DefaultPart;
			if (Socket.MountId == FName(TEXT("Body")))
			{
				TestTrue(Frame->GetName() + TEXT(" has a swappable body mesh"),
					DefaultPart && DefaultPart->Mesh && AlternativeBodies > 0);
			}
		}
	}

	int32 SharedParts = 0;
	for (const auto& Fit : FitsByPart)
	{
		SharedParts += Fit.Value.Num() > 1 ? 1 : 0;
	}
	for (const UPartDefinition* Part : Parts)
	{
		if (Part->Mesh)
		{
			TestTrue(Part->GetName() + TEXT(" has a compatible frame"), FitsByPart.Contains(Part->PartId));
		}
	}
	TestTrue(TEXT("At least 100 independent mesh parts have a working mount"), FitsByPart.Num() >= 100);
	TestTrue(TEXT("Some parts are shared across different frames"), SharedParts > 0);
	TestTrue(TEXT("Incompatible interfaces are rejected"), RejectionCount > 0);
	AddInfo(FString::Printf(TEXT("Verified %d allied mesh parts, %d shared parts, %d fits and %d rejections across %d frames"),
		FitsByPart.Num(), SharedParts, FitCount, RejectionCount, Frames.Num()));
	return true;
}
#endif
