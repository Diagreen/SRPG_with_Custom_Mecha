#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Assembly/WeaponPartDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ObjectLibrary.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/PartDamageTarget.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeCatalogRuntimeTest, "MechaSRPG.Assembly.NativeCatalog.Runtime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNativeCatalogRuntimeTest::RunTest(const FString& Parameters)
{
	UObjectLibrary* Catalog = UObjectLibrary::CreateLibrary(UAssemblyDefinition::StaticClass(), false, false);
	Catalog->LoadAssetDataFromPath(TEXT("/Game/MechaSRPG/Mecha/Modular/Native/Presets"));
	Catalog->LoadAssetsFromAssetData();
	TArray<UAssemblyDefinition*> Presets;
	Catalog->GetObjects(Presets);
	if (!TestTrue(TEXT("Catalog has at least 100 native presets"), Presets.Num() >= 100))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	const FObjectPropertyBase* StartingAssembly =
		FindFProperty<FObjectPropertyBase>(ACombatUnit::StaticClass(), TEXT("StartingAssembly"));
	if (!TestNotNull(TEXT("Test combat world"), World)
		|| !TestNotNull(TEXT("Starting assembly property"), StartingAssembly))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());

	const FName AttackOrganMount(TEXT("Weapon"));
	TSet<FName> Frames;
	TSet<FString> Combinations;
	TSet<FString> FrameOrganCombinations;
	for (UAssemblyDefinition* Preset : Presets)
	{
		const FString Name = Preset->GetName();
		if (!TestNotNull(Name + TEXT(" frame"), Preset->Frame.Get())
			|| !TestNotNull(Name + TEXT(" frame mesh"), Preset->Frame->Mesh.Get()))
		{
			continue;
		}
		APartDamageTarget* Enemy = World->SpawnActorDeferred<APartDamageTarget>(APartDamageTarget::StaticClass(),
			FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!TestNotNull(Name + TEXT(" enemy actor"), Enemy))
		{
			continue;
		}
		StartingAssembly->SetObjectPropertyValue_InContainer(Enemy, Preset);
		Enemy->FinishSpawning(FTransform::Identity);
		ON_SCOPE_EXIT { Enemy->Destroy(); };

		const UWeaponPartDefinition* Organ = Cast<UWeaponPartDefinition>(Enemy->GetEquippedPart(AttackOrganMount));
		if (!TestNotNull(Name + TEXT(" equipped attack organ"), Organ)
			|| !TestNotNull(Name + TEXT(" organ mesh"), Organ->Mesh.Get()))
		{
			continue;
		}
		const FString FrameId = Preset->Frame->FrameId.ToString();
		FrameOrganCombinations.Add(FrameId + TEXT("/") + Organ->PartId.ToString());
		FString Combination = FrameId;
		Frames.Add(Preset->Frame->FrameId);

		TInlineComponentArray<UStaticMeshComponent*> Visuals(Enemy);
		const auto FindVisual = [&Visuals](UStaticMesh* Mesh, const FTransform& Transform)
		{
			const UStaticMeshComponent* const* Match = Visuals.FindByPredicate(
				[Mesh, &Transform](const UStaticMeshComponent* Visual)
				{
					return Visual->GetStaticMesh() == Mesh && Visual->IsVisible()
						&& Visual->GetRelativeTransform().Equals(Transform);
				});
			return Match ? *Match : nullptr;
		};
		const UStaticMeshComponent* FrameVisual = FindVisual(Preset->Frame->Mesh, Preset->Frame->MeshTransform);
		TestNotNull(Name + TEXT(" independent frame visual"), FrameVisual);

		TSet<const UStaticMeshComponent*> MountedVisuals;
		if (FrameVisual)
		{
			MountedVisuals.Add(FrameVisual);
		}
		const UStaticMeshComponent* OrganVisual = nullptr;
		for (const FUnitFrameMount& Socket : Preset->Frame->Mounts)
		{
			const FString Label = Name + TEXT("/") + Socket.MountId.ToString();
			const UPartDefinition* Part = Enemy->GetEquippedPart(Socket.MountId);
			if (!TestNotNull(Label + TEXT(" equipped module"), Part))
			{
				continue;
			}
			Combination += TEXT("/") + Socket.MountId.ToString() + TEXT("=") + Part->PartId.ToString();
			int32 ModuleHealth = 0;
			TestTrue(Label + TEXT(" health is assigned"), Enemy->GetPartHealth(Socket.MountId, ModuleHealth));
			TestEqual(Label + TEXT(" health matches asset"), ModuleHealth, Part->MaxHealth);
			if (Socket.MountId == FName(TEXT("Body")))
			{
				continue;
			}
			if (!TestNotNull(Label + TEXT(" module mesh"), Part->Mesh.Get()))
			{
				continue;
			}
			const UStaticMeshComponent* Visual = FindVisual(Part->Mesh, Socket.RelativeTransform);
			if (!TestNotNull(Label + TEXT(" visible at authored transform"), Visual))
			{
				continue;
			}
			TestFalse(Label + TEXT(" uses a separate visual component"), MountedVisuals.Contains(Visual));
			MountedVisuals.Add(Visual);
			if (Socket.MountId == AttackOrganMount)
			{
				OrganVisual = Visual;
			}
		}
		TestFalse(Name + TEXT(" unique frame and mounted parts"), Combinations.Contains(Combination));
		Combinations.Add(Combination);
		TestEqual(Name + TEXT(" independent body and four module visuals"), MountedVisuals.Num(), 5);
		if (!TestNotNull(Name + TEXT(" runtime organ visual"), OrganVisual))
		{
			continue;
		}
		TestTrue(Name + TEXT(" organ begins visible"), OrganVisual->IsVisible());
		int32 Health = 0;
		TestTrue(Name + TEXT(" organ health is assigned"), Enemy->GetPartHealth(AttackOrganMount, Health));
		TestEqual(Name + TEXT(" organ health matches asset"), Health, Organ->MaxHealth);
		TestEqual(Name + TEXT(" organ can take damage"), Enemy->ApplyPartDamage(AttackOrganMount, Health), Health);
		TestFalse(Name + TEXT(" destroyed organ is hidden"), OrganVisual->IsVisible());
		for (const UStaticMeshComponent* Visual : MountedVisuals)
		{
			if (Visual != OrganVisual)
			{
				TestTrue(Name + TEXT(" organ damage leaves other visuals intact"), Visual->IsVisible());
			}
		}
		TestFalse(Name + TEXT(" organ damage does not disable the frame"), Enemy->IsCombatDisabled());
	}

	TestTrue(TEXT("At least 108 frame and attack organ combinations remain available"), FrameOrganCombinations.Num() >= 108);
	TestEqual(TEXT("Every preset produced a unique runtime configuration"), Combinations.Num(), Presets.Num());
	AddInfo(FString::Printf(TEXT("Verified %d native preset combinations across %d frames"), Combinations.Num(), Frames.Num()));
	return true;
}
#endif
