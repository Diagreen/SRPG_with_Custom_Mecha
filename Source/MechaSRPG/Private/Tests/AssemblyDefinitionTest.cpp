#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Assembly/WeaponPartDefinition.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/SurveyVesselPlan.h"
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
	TestEqual(TEXT("Duplicate reason identifies the mount"), Assembly->DescribeMountIssue(), FString(TEXT("Duplicate part mount: Arm_Left")));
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

	UPartDefinition* LightArm = NewObject<UPartDefinition>(Assembly);
	LightArm->PartId = TEXT("Arm_LightTest");
	LightArm->Slot = EPartSlot::Arm;
	LightArm->MaxHealth = 25;
	UAssemblyDefinition* Customized = NewObject<UAssemblyDefinition>(Assembly);
	Customized->Mounts = Assembly->Mounts;
	Customized->Mounts[0].Part = LightArm;
	UAssemblyLoadoutSave* Save = NewObject<UAssemblyLoadoutSave>();
	TArray<uint8> Serialized;
	if (!TestTrue(TEXT("A mixed loadout can be saved"), Save->Capture(*Assembly, *Customized))
		|| !TestTrue(TEXT("Loadout serializes through SaveGame"), UGameplayStatics::SaveGameToMemory(Save, Serialized)))
	{
		return false;
	}
	const UAssemblyLoadoutSave* Loaded = Cast<UAssemblyLoadoutSave>(UGameplayStatics::LoadGameFromMemory(Serialized));
	if (!TestNotNull(TEXT("Loadout deserializes through SaveGame"), Loaded))
	{
		return false;
	}
	TestNull(TEXT("A missing replacement part rejects the complete restore"), Loaded->BuildAssembly(*Assembly, {}, Assembly));
	const UAssemblyDefinition* Restored = Loaded->BuildAssembly(*Assembly, {LightArm}, Assembly);
	if (!TestNotNull(TEXT("Known mount and part IDs restore a loadout"), Restored))
	{
		return false;
	}
	TestTrue(TEXT("Restored loadout builds valid health"), Restored->TryBuildStartingHealth(Health));
	TestEqual(TEXT("Restored left HP uses the custom definition"), Health.FindRef(LeftId), 25);
	TestEqual(TEXT("Restored right HP uses the preset definition"), Health.FindRef(RightId), 45);
	TestTrue(TEXT("Save restore leaves the authored preset unchanged"), Assembly->Mounts[0].Part == Arm);

	USurveyVesselPlan* VesselPlan = NewObject<USurveyVesselPlan>();
	VesselPlan->Assembly = Assembly;
	TestFalse(TEXT("An assembly with only arms cannot form a survey vessel"), VesselPlan->HasValidAssembly());
	UAssemblyDefinition* VesselAssembly = NewObject<UAssemblyDefinition>(VesselPlan);
	VesselPlan->Assembly = VesselAssembly;
	UPartDefinition* Hull = NewObject<UPartDefinition>(VesselAssembly);
	Hull->PartId = TEXT("Body_SurveyHull");
	Hull->Slot = EPartSlot::Body;
	FAssemblyMount& HullMount = VesselAssembly->Mounts.AddDefaulted_GetRef();
	HullMount.MountId = TEXT("Hull");
	HullMount.Slot = EPartSlot::Body;
	HullMount.Part = Hull;
	TestFalse(TEXT("A hull without propulsion cannot form a survey vessel"), VesselPlan->HasValidAssembly());
	UPartDefinition* Thruster = NewObject<UPartDefinition>(VesselAssembly);
	Thruster->PartId = TEXT("Thruster_SurveyDrive");
	Thruster->Slot = EPartSlot::Thruster;
	FAssemblyMount& ThrusterMount = VesselAssembly->Mounts.AddDefaulted_GetRef();
	ThrusterMount.MountId = TEXT("Drive");
	ThrusterMount.Slot = EPartSlot::Thruster;
	ThrusterMount.Part = Thruster;
	TestTrue(TEXT("Hull and propulsion use the same compatible mount rules"), VesselPlan->HasValidAssembly());
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAssemblyPreviewStatsTest, "MechaSRPG.Assembly.Definition.PreviewStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAssemblyPreviewStatsTest::RunTest(const FString& Parameters)
{
	UAssemblyDefinition* Assembly = NewObject<UAssemblyDefinition>();
	UPartDefinition* Arm = NewObject<UPartDefinition>(Assembly);
	Arm->PartId = TEXT("Arm");
	Arm->MassKg = 100.0f;
	Arm->Slot = EPartSlot::Arm;
	Arm->MaxHealth = 25;
	UPartDefinition* Head = NewObject<UPartDefinition>(Assembly);
	Head->PartId = TEXT("Head");
	Head->Slot = EPartSlot::Head;
	Head->MaxHealth = 30;
	Head->MassKg = 75.0f;
	Head->M1SensorRangeCm = 720.0f;
	UWeaponPartDefinition* Weapon = NewObject<UWeaponPartDefinition>(Assembly);
	Weapon->PartId = TEXT("Weapon");
	Weapon->MaxHealth = 20;
	Weapon->MassKg = 150.0f;
	Weapon->AttackStats.Damage = 12;
	Assembly->Mounts = {
		{TEXT("Arm_Left"), EPartSlot::Arm, Arm}, {TEXT("Arm_Right"), EPartSlot::Arm, Arm},
		{TEXT("Head"), EPartSlot::Head, Head}, {TEXT("Weapon"), EPartSlot::Weapon, Weapon}
	};
	UUnitFrameDefinition* Frame = NewObject<UUnitFrameDefinition>(Assembly);
	Frame->FrameId = TEXT("PreviewFrame");
	Frame->MassKg = 1000.0f;
	const FName InterfaceId(TEXT("PreviewMount"));
	for (FAssemblyMount& Mount : Assembly->Mounts)
	{
		Mount.Part->CompatibleInterfaces.AddUnique(InterfaceId);
		FUnitFrameMount& FrameMount = Frame->Mounts.AddDefaulted_GetRef();
		FrameMount.MountId = Mount.MountId;
		FrameMount.Slot = Mount.Slot;
		FrameMount.InterfaceId = InterfaceId;
	}
	Assembly->Frame = Frame;
	FAssemblyPreviewStats Stats;
	if (!TestTrue(TEXT("Valid loadout has a preview"), Assembly->TryBuildPreviewStats(Stats)))
	{
		return false;
	}
	TestEqual(TEXT("Both copies of the arm count toward total HP"), Stats.TotalPartHealth, int64(100));
	TestTrue(TEXT("Preview reads the equipped sensor"), Stats.Sensor == Head);
	TestTrue(TEXT("Preview reads the equipped weapon"), Stats.Weapon == Weapon);
	TestEqual(TEXT("Frame plus all mounted copies count toward total mass"), Stats.MassKg, 1425.0);
	TestEqual(TEXT("Every mass value is present"), Stats.MissingMassCount, 0);

	UPartDefinition* Replacement = DuplicateObject<UPartDefinition>(Head, Assembly);
	Replacement->PartId = TEXT("LongRangeHead");
	Replacement->MaxHealth = 77;
	Replacement->MassKg = 125.0f;
	Replacement->M1SensorRangeCm = 960.0f;
	Assembly->Mounts[2].Part = Replacement;
	TestTrue(TEXT("Replacing a sensor recomputes the preview"), Assembly->TryBuildPreviewStats(Stats));
	TestEqual(TEXT("Only the changed part's HP affects the total"), Stats.TotalPartHealth, int64(147));
	TestTrue(TEXT("Preview uses the replacement sensor"), Stats.Sensor == Replacement);
	Replacement->CompatibleInterfaces.Reset();
	TestEqual(TEXT("A mismatched interface identifies the mount"), Assembly->DescribeMountIssue(),
		FString(TEXT("Part is incompatible with the frame interface: Head")));
	Replacement->CompatibleInterfaces.Add(InterfaceId);
	const FAssemblyMount SavedWeapon = Assembly->Mounts.Pop();
	TestEqual(TEXT("Missing required mount is reported by name"), Assembly->DescribeMountIssue(),
		FString(TEXT("Missing required mount: Weapon")));
	Assembly->Mounts.Add(SavedWeapon);
	TestEqual(TEXT("Changing one part changes total mass"), Stats.MassKg, 1475.0);
	Replacement->MassKg = 0.0f;
	TestTrue(TEXT("Older assemblies with unknown mass still preview"), Assembly->TryBuildPreviewStats(Stats));
	TestEqual(TEXT("Unknown mass is reported separately"), Stats.MissingMassCount, 1);
	Assembly->Mounts[2].Part = Arm;
	TestFalse(TEXT("An incompatible part cannot produce a preview"), Assembly->TryBuildPreviewStats(Stats));
	TestEqual(TEXT("A rejected preview preserves the prior total"), Stats.TotalPartHealth, int64(147));
	return true;
}

#endif
