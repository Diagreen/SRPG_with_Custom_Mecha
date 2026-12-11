#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Assembly/WeaponPartDefinition.h"
#include "Combat/CombatSlice.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Widgets/Text/STextBlock.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/PartDamageTarget.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrameAssemblyTest, "MechaSRPG.Assembly.FrameCompatibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrameAssemblyTest::RunTest(const FString& Parameters)
{
	UAssemblyDefinition* Assembly = NewObject<UAssemblyDefinition>();
	UUnitFrameDefinition* Frame = NewObject<UUnitFrameDefinition>();
	Frame->FrameId = TEXT("Scout");
	FUnitFrameMount& Socket = Frame->Mounts.AddDefaulted_GetRef();
	Socket.MountId = TEXT("LeftArm");
	Socket.Slot = EPartSlot::Arm;
	Socket.InterfaceId = TEXT("Scout.LeftArm");
	Assembly->Frame = Frame;

	UPartDefinition* Part = NewObject<UPartDefinition>();
	Part->PartId = TEXT("Arm01");
	Part->Slot = EPartSlot::Arm;
	Part->MaxHealth = 14;
	Part->CompatibleInterfaces = {TEXT("Scout.LeftArm"), TEXT("Medium.LeftArm")};
	FAssemblyMount& Mount = Assembly->Mounts.AddDefaulted_GetRef();
	Mount.MountId = Socket.MountId;
	Mount.Slot = Socket.Slot;
	Mount.Part = Part;

	TMap<FName, int32> Health;
	TestTrue(TEXT("Scout accepts the arm"), Assembly->TryBuildStartingHealth(Health));
	TestEqual(TEXT("Mounted arm health"), Health.FindRef(Mount.MountId), 14);
	Socket.InterfaceId = TEXT("Medium.LeftArm");
	TestTrue(TEXT("Medium accepts the same arm"), Assembly->TryBuildStartingHealth(Health));
	Socket.InterfaceId = TEXT("Heavy.LeftArm");
	TestFalse(TEXT("Heavy rejects an incompatible arm"), Assembly->TryBuildStartingHealth(Health));
	TestEqual(TEXT("Rejected assembly leaves the output unchanged"), Health.FindRef(Mount.MountId), 14);
	Assembly->Frame = nullptr;
	TestTrue(TEXT("Legacy preset uses its original slot rules"), Assembly->TryBuildStartingHealth(Health));

	Assembly->Frame = Frame;
	Socket.MountId = Mount.MountId = TEXT("Arm_Left");
	Socket.InterfaceId = TEXT("Scout.LeftArm");
	Socket.RelativeTransform.SetLocation(FVector(85, 0, 100));
	Frame->Mesh = Part->Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UAssemblyLoadoutSave* Save = NewObject<UAssemblyLoadoutSave>();
	TestTrue(TEXT("Snapshot captures a framed assembly"), Save->Capture(*Assembly, *Assembly));
	const UAssemblyDefinition* Restored = Save->BuildAssembly(*Assembly, {}, GetTransientPackage());
	if (!TestNotNull(TEXT("Framed loadout restores"), Restored))
	{
		return false;
	}
	TestTrue(TEXT("Restored loadout retains its frame"), Restored->Frame == Frame);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	World->InitializeActorsForPlay(FURL());
	APartDamageTarget* Target = World->SpawnActor<APartDamageTarget>();
	if (!TestNotNull(TEXT("Training unit spawned"), Target))
	{
		return false;
	}
	TestTrue(TEXT("Restored assembly equips on a combat unit"), Target->TryEquipAssembly(Restored));
	const UStaticMeshComponent* Proxy = FindObjectFast<UStaticMeshComponent>(Target, TEXT("LeftArm"));
	TArray<UStaticMeshComponent*> Components;
	Target->GetComponents(Components);
	UStaticMeshComponent* const* Arm = Components.FindByPredicate([&Socket](const UStaticMeshComponent* Mesh)
	{
		return Mesh->GetRelativeLocation().Equals(Socket.RelativeTransform.GetLocation());
	});
	if (!TestNotNull(TEXT("Legacy proxy"), Proxy) || !TestTrue(TEXT("Part attaches at the frame socket"), Arm != nullptr))
	{
		return false;
	}
	TestFalse(TEXT("An authored part suppresses the proxy"), Proxy->IsVisible());
	TestTrue(TEXT("The assembled part is visible"), (*Arm)->IsVisible());
	TestEqual(TEXT("Damage is capped at the mounted part HP"), Target->ApplyPartDamage(Mount.MountId, 100), 14);
	TestFalse(TEXT("Destroyed part is hidden"), (*Arm)->IsVisible());
	Target->ResetForTraining();
	Components.Reset();
	Target->GetComponents(Components);
	TestEqual(TEXT("Reset removes runtime meshes"), Components.Num(), 3);
	TestTrue(TEXT("Reset restores the legacy proxy"), Proxy->IsVisible());
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeOrganCombatTest, "MechaSRPG.Combat.Weapon.NativeOrganDestruction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNativeOrganCombatTest::RunTest(const FString& Parameters)
{
	const TCHAR* Presets[] = {
		TEXT("NativeFrame_A_Runner"),
		TEXT("NativeFrame_A_Runner_Hook"),
		TEXT("NativeFrame_A_Sentinel_Probe"),
		TEXT("NativeFrame_B_Burrower_MaceTail"),
		TEXT("NativeFrame_C_Runner_ShearCrest"),
		TEXT("NativeFrame_C_Elder_DorsalCluster"),
	};
	const FName TestWeaponMount(TEXT("Weapon"));
	const FName TestBodyMount(TEXT("Body"));
	const UAssemblyDefinition* TargetPreset = LoadObject<UAssemblyDefinition>(nullptr,
		TEXT("/Game/MechaSRPG/Mecha/Modular/Allied/Presets/DA_Unit_Allied_A_Body_Standard.DA_Unit_Allied_A_Body_Standard"));
	if (!TestNotNull(TEXT("Allied target preset"), TargetPreset))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat test world created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	ACombatSlice* Slice = World->SpawnActor<ACombatSlice>();
	ACombatUnit* Native = World->SpawnActor<ACombatUnit>();
	ACombatUnit* Target = World->SpawnActor<ACombatUnit>(FVector(300, 0, 0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Faction combat controller"), Slice)
		|| !TestNotNull(TEXT("Native shooter"), Native) || !TestNotNull(TEXT("Allied target"), Target))
	{
		return false;
	}
	Slice->Allies.Add(Target);
	Slice->Enemies.Add(Native);

	const auto LoadNativePreset = [](const TCHAR* Name)
	{
		const FString AssetPath = FString::Printf(
			TEXT("/Game/MechaSRPG/Mecha/Modular/Native/Presets/DA_Unit_%s.DA_Unit_%s"), Name, Name);
		return LoadObject<UAssemblyDefinition>(nullptr, *AssetPath);
	};
	const UAssemblyDefinition* Standard = LoadNativePreset(Presets[0]);
	const UAssemblyDefinition* Hook = LoadNativePreset(Presets[1]);
	const UAssemblyDefinition* Sentinel = LoadNativePreset(Presets[2]);
	if (!TestNotNull(TEXT("Runner standard assembly"), Standard)
		|| !TestNotNull(TEXT("Runner hook assembly"), Hook)
		|| !TestNotNull(TEXT("Sentinel probe assembly"), Sentinel)
		|| !TestEqual(TEXT("Both runner assemblies use the same frame"), Standard->Frame.Get(), Hook->Frame.Get())
		|| !TestTrue(TEXT("Equip runner standard"), Native->TryEquipAssembly(Standard)))
	{
		return false;
	}

	const UPartDefinition* StandardOrgan = Native->GetEquippedPart(TestWeaponMount);
	if (!TestNotNull(TEXT("Standard organ"), StandardOrgan)
		|| !TestTrue(TEXT("Equip hook on the same actor"), Native->TryEquipAssembly(Hook)))
	{
		return false;
	}
	const UPartDefinition* HookOrgan = Native->GetEquippedPart(TestWeaponMount);
	if (!TestNotNull(TEXT("Hook organ"), HookOrgan))
	{
		return false;
	}
	TestTrue(TEXT("Hook changes the equipped asset and mesh"), HookOrgan != StandardOrgan
		&& HookOrgan->Mesh != StandardOrgan->Mesh);

	UAssemblyDefinition* InvalidRunner = DuplicateObject(Hook, GetTransientPackage());
	const FAssemblyMount* Probe = Sentinel->Mounts.FindByPredicate([&](const FAssemblyMount& Mount)
	{
		return Mount.MountId == TestWeaponMount;
	});
	FAssemblyMount* RunnerWeapon = InvalidRunner->Mounts.FindByPredicate([&](const FAssemblyMount& Mount)
	{
		return Mount.MountId == TestWeaponMount;
	});
	if (!TestNotNull(TEXT("Sentinel probe mount"), Probe) || !TestNotNull(TEXT("Runner weapon mount"), RunnerWeapon))
	{
		return false;
	}
	RunnerWeapon->Part = Probe->Part;
	TestFalse(TEXT("Runner rejects an incompatible Sentinel organ"), Native->TryEquipAssembly(InvalidRunner));
	TestTrue(TEXT("Rejected swap preserves the equipped hook"), Native->GetEquippedPart(TestWeaponMount) == HookOrgan);

	for (const TCHAR* Name : Presets)
	{
		const UAssemblyDefinition* Preset = LoadNativePreset(Name);
		Native->ResetForTraining();
		Target->ResetForTraining();
		if (!TestNotNull(Name, Preset) || !TestTrue(TEXT("Real native assembly equips"), Native->TryEquipAssembly(Preset))
			|| !TestTrue(TEXT("Target assembly equips"), Target->TryEquipAssembly(TargetPreset)))
		{
			return false;
		}
		const UWeaponPartDefinition* Organ = Cast<UWeaponPartDefinition>(Native->GetEquippedPart(TestWeaponMount));
		if (!TestNotNull(TEXT("Equipped organ is a weapon"), Organ)
			|| !TestNotNull(TEXT("Organ has its own mesh"), Organ->Mesh.Get()))
		{
			return false;
		}

		Target->SetActorLocation(FVector(Organ->AttackStats.Range + 10.0f, 0, 0));
		TestNull(TEXT("Organ rejects a target beyond its range"), Slice->FindReadyWeapon(*Native, *Target));
		Target->SetActorLocation(FVector(Organ->AttackStats.Range * 0.75f, 0, 0));

		Slice->Turns.Stop();
		Slice->Turns.Start();
		Slice->Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, 1);
		Slice->Turns.TryCompletePhase(EFactionTurnPhase::AllyAutomatic, 1);
		if (!TestTrue(TEXT("Enemy automatic phase"), Slice->Turns.GetPhase() == EFactionTurnPhase::EnemyAutomatic))
		{
			return false;
		}
		Slice->Magazines.Reset();
		Slice->AutomaticUnit = Native;
		Slice->FinishAutomaticUnit();
		const FM1WeaponMagazine* Magazine = Slice->Magazines.Find(Native);
		if (!TestNotNull(TEXT("Intact organ actually fired"), Magazine))
		{
			return false;
		}
		const int32 ExpectedUses = FMath::Min(Organ->M1AmmoCapacity, Organ->M1ShotsPerTurn);
		TestEqual(TEXT("Intact organ uses its authored turn allowance"), Magazine->GetShotsUsed(1), ExpectedUses);
		TestEqual(TEXT("Each automatic shot spends one ammo"), Magazine->GetAmmo(), Organ->M1AmmoCapacity - ExpectedUses);

		Slice->Magazines.Add(Native, FM1WeaponMagazine(1));
		Slice->AutomaticUnit = Native;
		Slice->FinishAutomaticUnit();
		TestEqual(TEXT("An automatic burst stops at an empty magazine"), Slice->Magazines.FindChecked(Native).GetAmmo(), 0);
		TestEqual(TEXT("One round cannot exceed the ammo limit"), Slice->Magazines.FindChecked(Native).GetShotsUsed(1), 1);
		Slice->AutomaticUnit = Native;
		Slice->FinishAutomaticUnit();
		TestEqual(TEXT("An empty magazine spends no extra shots"), Slice->Magazines.FindChecked(Native).GetShotsUsed(1), 1);

		TestEqual(TEXT("Organ destruction removes its HP"), Native->ApplyPartDamage(TestWeaponMount, Organ->MaxHealth), Organ->MaxHealth);
		TestFalse(TEXT("Organ destruction alone leaves the native unit active"), Native->IsCombatDisabled());
		int32 TargetHealth = 0;
		TestTrue(TEXT("Target body health is readable"), Target->GetPartHealth(TestBodyMount, TargetHealth));
		Slice->Magazines.Reset();
		Slice->AutomaticUnit = Native;
		Slice->FinishAutomaticUnit();
		TestFalse(TEXT("Destroyed organ cannot fire with a fresh magazine"), Slice->Magazines.Contains(Native));
		int32 HealthAfter = 0;
		Target->GetPartHealth(TestBodyMount, HealthAfter);
		TestEqual(TEXT("Target takes no additional damage"), HealthAfter, TargetHealth);
	}
	const FName HeadMount(TEXT("Head"));
	const UAssemblyDefinition* BroadSensorPreset = LoadObject<UAssemblyDefinition>(nullptr,
		TEXT("/Game/MechaSRPG/Mecha/Modular/Native/Presets/DA_Unit_NativeFrame_B_Burrower_MaceTail_SensoryHead_Broad.DA_Unit_NativeFrame_B_Burrower_MaceTail_SensoryHead_Broad"));
	if (!TestNotNull(TEXT("Arena preset equips the broad sensor"), BroadSensorPreset))
	{
		return false;
	}

	Native->ResetForTraining();
	Target->ResetForTraining();
	if (!TestTrue(TEXT("Arena preset equips"), Native->TryEquipAssembly(BroadSensorPreset))
		|| !TestTrue(TEXT("Target assembly equips"), Target->TryEquipAssembly(TargetPreset)))
	{
		return false;
	}
	TestEqual(TEXT("The equipped broad sensor has a 9 m range"), Slice->GetLiveSensorRange(*Native), 900.0);
	Target->SetActorLocation(FVector(800, 0, 0));
	TestNull(TEXT("Sensor reach does not extend the actual organ range"), Slice->FindReadyWeapon(*Native, *Target));

	// Isolate sensor reach from the shorter ranges of the production organs.
	UAssemblyDefinition* LongRangePreset = DuplicateObject(BroadSensorPreset, GetTransientPackage());
	for (FAssemblyMount& Mount : LongRangePreset->Mounts)
	{
		if (Mount.MountId == TestWeaponMount)
		{
			UWeaponPartDefinition* Weapon = DuplicateObject(CastChecked<UWeaponPartDefinition>(Mount.Part), LongRangePreset);
			Weapon->AttackStats.Range = 1000.0f;
			Mount.Part = Weapon;
			break;
		}
	}
	Native->ResetForTraining();
	if (!TestTrue(TEXT("Sensor test assembly equips"), Native->TryEquipAssembly(LongRangePreset)))
	{
		return false;
	}
	TestNotNull(TEXT("Broad sensor permits a clear target at 8 m"), Slice->FindReadyWeapon(*Native, *Target));
	Target->SetActorLocation(FVector(910, 0, 0));
	TestNull(TEXT("Broad sensor blocks a clear target beyond 9 m"), Slice->FindReadyWeapon(*Native, *Target));
	Target->SetActorLocation(FVector(800, 0, 0));
	TestEqual(TEXT("Destroying the sensor removes 36 HP"), Native->ApplyPartDamage(HeadMount, 36), 36);
	TestEqual(TEXT("Destroyed sensor has zero range"), Slice->GetLiveSensorRange(*Native), 0.0);
	TestNull(TEXT("Destroyed sensor blocks the otherwise valid shot"), Slice->FindReadyWeapon(*Native, *Target));

	Slice->Turns.Stop();
	Slice->Turns.Start();
	Slice->CycleTargetMount();
	const FName CarapaceMount(TEXT("Carapace"));
	TestEqual(TEXT("Cycle from the body to the first live module"), Slice->SelectedTargetMount, CarapaceMount);
	TestEqual(TEXT("The selected live organ draws a box"), Slice->ReactionPreview->BatchedLines.Num(), 12);
	UWeaponPartDefinition* TestWeapon = NewObject<UWeaponPartDefinition>();
	TestWeapon->M1BaseHitChance = 1.0f;
	TestWeapon->AttackStats.Damage = 100;
	int32 BodyHealth = 0;
	int32 CarapaceHealth = 0;
	Native->GetPartHealth(TestBodyMount, BodyHealth);
	if (!TestTrue(TEXT("Selected module has positive HP"), Native->GetPartHealth(CarapaceMount, CarapaceHealth) && CarapaceHealth > 0))
	{
		return false;
	}
	TestEqual(TEXT("The aimed shot can destroy the selected module"),
		Slice->ResolveShotDamage(*Target, *Native, *TestWeapon, Slice->SelectedTargetMount), CarapaceHealth);
	int32 BodyHealthAfter = 0;
	Native->GetPartHealth(TestBodyMount, BodyHealthAfter);
	TestEqual(TEXT("Aimed damage leaves body HP unchanged"), BodyHealthAfter, BodyHealth);
	TestFalse(TEXT("Broken mounts are excluded from the target list"), Native->GetLiveMountIds().Contains(CarapaceMount));
	Slice->ShowPhase();
	TestTrue(TEXT("The destroyed organ has no box"), Slice->ReactionPreview->BatchedLines.IsEmpty());

	Slice->SelectedAlly = Native;
	Slice->CombatHudText = SNew(STextBlock);
	Slice->ShowPhase();
	FString Hud = Slice->CombatHudText->GetText().ToString();
	TestTrue(TEXT("HUD reports the destroyed sensor"), Hud.Contains(TEXT("Sensor destroyed")));
	TestTrue(TEXT("HUD reports the live weapon's shot budget"), Hud.Contains(TEXT("Shots left")));
	Native->ApplyPartDamage(TestWeaponMount, MAX_int32);
	Slice->ShowPhase();
	Hud = Slice->CombatHudText->GetText().ToString();
	TestTrue(TEXT("HUD reports the destroyed weapon"), Hud.Contains(TEXT("Weapon destroyed")));
	TestFalse(TEXT("HUD no longer reports a shot budget for the destroyed weapon"), Hud.Contains(TEXT("Shots left")));

	return true;
}

#endif
