#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/CombatUnit.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAssemblyDefinitionTest, "MechaSRPG.Assembly.Definition.MountValidation",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAssemblyDefinitionTest::RunTest(const FString& Parameters)
{
	UAssemblyDefinition* Assembly = NewObject<UAssemblyDefinition>();
	UPartDefinition* Arm = NewObject<UPartDefinition>(Assembly);
	Arm->PartId = TEXT("Arm_Test");
	Arm->Slot = EPartSlot::Arm;
	Arm->MaxHealth = 35;

	TestEqual(TEXT("Part asset identity uses the stable part ID"), Arm->GetPrimaryAssetId().PrimaryAssetName, FName(TEXT("Arm_Test")));
	FAssemblyMount& Left = Assembly->Mounts.AddDefaulted_GetRef();
	Left.MountId = TEXT("Arm_Left");
	Left.Slot = EPartSlot::Arm;
	Left.Part = Arm;
	FAssemblyMount Right = Left;
	Right.MountId = TEXT("Arm_Right");
	Assembly->Mounts.Add(Right);

	TMap<FName, int32> Health;
	TestTrue(TEXT("One part definition can be mounted twice"), Assembly->TryBuildStartingHealth(Health));
	TestEqual(TEXT("Build creates distinct left and right mounts"), Health.Num(), 2);
	Assembly->Mounts[1].MountId = TEXT("Arm_Left");
	TestFalse(TEXT("Duplicate mount IDs are invalid"), Assembly->TryBuildStartingHealth(Health));
	TestEqual(TEXT("Invalid build leaves the old result intact"), Health.FindRef(TEXT("Arm_Right")), 35);
	Assembly->Mounts[1] = Right;
	Assembly->Mounts[1].Slot = EPartSlot::Body;
	TestFalse(TEXT("Arm cannot be fitted to a body slot"), Assembly->TryBuildStartingHealth(Health));
	Assembly->Mounts[1] = Right;
	Arm->MaxHealth = 0;
	TestFalse(TEXT("A nonpositive HP part is invalid"), Assembly->TryBuildStartingHealth(Health));
	Arm->MaxHealth = 35;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Assembly test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ACombatUnit* Unit = World->SpawnActorDeferred<ACombatUnit>(ACombatUnit::StaticClass(), FTransform::Identity);
	const FObjectPropertyBase* StartingAssembly = FindFProperty<FObjectPropertyBase>(ACombatUnit::StaticClass(), TEXT("StartingAssembly"));
	if (!TestNotNull(TEXT("Combat unit spawned"), Unit) || !TestNotNull(TEXT("Starting assembly is editable"), StartingAssembly))
	{
		return false;
	}
	StartingAssembly->SetObjectPropertyValue_InContainer(Unit, Assembly);
	Unit->FinishSpawning(FTransform::Identity);

	const FName LeftId(TEXT("Arm_Left"));
	const FName RightId(TEXT("Arm_Right"));
	int32 HP = 0;
	TestTrue(TEXT("Spawned unit has the assembly mount"), Unit->GetPartHealth(LeftId, HP));
	TestEqual(TEXT("Mounted HP comes from the definition"), HP, 35);
	Arm->MaxHealth = 45;
	TestTrue(TEXT("Assembly can be applied before deployment"), Unit->TryEquipAssembly(Assembly));
	TestTrue(TEXT("Re-equipped mount is queryable"), Unit->GetPartHealth(LeftId, HP));
	TestEqual(TEXT("Re-equipping refreshes starting HP"), HP, 45);
	Unit->BeginTurn(0);
	TestEqual(TEXT("Assembly mount can take damage"), Unit->ApplyPartDamage(LeftId, 10), 10);
	TestFalse(TEXT("Assembly is locked once the unit enters combat"), Unit->TryEquipAssembly(Assembly));
	TestTrue(TEXT("Damaged mount remains queryable"), Unit->GetPartHealth(LeftId, HP));
	TestEqual(TEXT("Loadout selection cannot repair combat damage"), HP, 35);
	TestTrue(TEXT("Other mount remains independently queryable"), Unit->GetPartHealth(RightId, HP));
	TestEqual(TEXT("Damage does not affect the other mount"), HP, 45);
	TestEqual(TEXT("Combat does not mutate the shared part asset"), Arm->MaxHealth, 45);
	return true;
}
#endif
