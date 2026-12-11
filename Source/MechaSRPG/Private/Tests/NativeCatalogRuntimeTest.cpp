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

	const FName WeaponMount(TEXT("Weapon"));
	TSet<FName> Frames;
	TSet<FString> Combinations;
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

		const UWeaponPartDefinition* Organ = Cast<UWeaponPartDefinition>(Enemy->GetEquippedPart(WeaponMount));
		if (!TestNotNull(Name + TEXT(" equipped attack organ"), Organ)
			|| !TestNotNull(Name + TEXT(" organ mesh"), Organ->Mesh.Get()))
		{
			continue;
		}
		const FString Combination = Preset->Frame->FrameId.ToString() + TEXT("/") + Organ->PartId.ToString();
		TestFalse(Name + TEXT(" unique frame and organ combination"), Combinations.Contains(Combination));
		Combinations.Add(Combination);
		Frames.Add(Preset->Frame->FrameId);

		TInlineComponentArray<UStaticMeshComponent*> Visuals(Enemy);
		const UStaticMeshComponent* OrganVisual = nullptr;
		for (const UStaticMeshComponent* Visual : Visuals)
		{
			if (Visual->GetStaticMesh() == Organ->Mesh)
			{
				OrganVisual = Visual;
				break;
			}
		}
		if (!TestNotNull(Name + TEXT(" runtime organ visual"), OrganVisual))
		{
			continue;
		}
		TestTrue(Name + TEXT(" organ begins visible"), OrganVisual->IsVisible());
		int32 Health = 0;
		TestTrue(Name + TEXT(" organ health is assigned"), Enemy->GetPartHealth(WeaponMount, Health));
		TestEqual(Name + TEXT(" organ health matches asset"), Health, Organ->MaxHealth);
		TestEqual(Name + TEXT(" organ can take damage"), Enemy->ApplyPartDamage(WeaponMount, Health), Health);
		TestFalse(Name + TEXT(" destroyed organ is hidden"), OrganVisual->IsVisible());
		TestFalse(Name + TEXT(" organ damage does not disable the frame"), Enemy->IsCombatDisabled());
	}

	TestEqual(TEXT("Every preset produced a unique runtime configuration"), Combinations.Num(), Presets.Num());
	AddInfo(FString::Printf(TEXT("Verified %d native preset combinations across %d frames"), Combinations.Num(), Frames.Num()));
	return true;
}
#endif
