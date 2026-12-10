#include "Assembly/AssemblyDefinition.h"
#include "Assembly/AssemblyLoadoutSave.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Components/StaticMeshComponent.h"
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
#endif
