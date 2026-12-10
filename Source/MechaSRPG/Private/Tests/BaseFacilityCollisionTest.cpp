#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Outpost/BaseFacilityDefinition.h"
#include "Outpost/BasePlacedFacility.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseFacilityCollisionTest, "MechaSRPG.Base.FacilityCombatCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBaseFacilityCollisionTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Temporary collision world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	World->InitializeActorsForPlay(FURL());

	constexpr TCHAR WorkshopPath[] =
		TEXT("/Game/MechaSRPG/Outpost/Facilities/DA_BaseFacility_Workshop.DA_BaseFacility_Workshop");
	UBaseFacilityDefinition* Workshop = LoadObject<UBaseFacilityDefinition>(nullptr, WorkshopPath);
	ABasePlacedFacility* Facility = World->SpawnActor<ABasePlacedFacility>();
	if (!TestNotNull(TEXT("Facility actor was spawned"), Facility)
		|| !TestNotNull(TEXT("Workshop definition is available"), Workshop))
	{
		return false;
	}

	AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Combat floor was spawned"), Floor))
	{
		return false;
	}
	Floor->GetStaticMeshComponent()->SetStaticMesh(Workshop->Mesh);
	Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	Floor->SetActorScale3D(FVector(10, 10, 1));
	FHitResult Hit;
	TestFalse(TEXT("The movement probe clears the floor without an obstacle"),
		World->SweepSingleByChannel(Hit, FVector(-250, 0, 52), FVector(250, 0, 52), FQuat::Identity,
			ECC_Visibility, FCollisionShape::MakeCapsule(24, 51)));

	const FVector ShotStart(-250, 0, 65);
	const FVector ShotEnd(250, 0, 65);
	TestFalse(TEXT("An unconfigured facility does not obstruct sight"),
		World->LineTraceTestByChannel(ShotStart, ShotEnd, ECC_Visibility));
	TestTrue(TEXT("The workshop applies its configured footprint"), Facility->SetDefinition(Workshop));

	TestTrue(TEXT("The combat movement probe hits the workshop footprint"),
		World->SweepSingleByChannel(Hit, FVector(-250, 0, 52), FVector(250, 0, 52), FQuat::Identity,
			ECC_Visibility, FCollisionShape::MakeCapsule(24, 51)));
	TestTrue(TEXT("The workshop owns the movement obstruction"), Hit.GetActor() == Facility);
	TestTrue(TEXT("The combat sight trace is blocked by the workshop"),
		World->LineTraceTestByChannel(ShotStart, ShotEnd, ECC_Visibility));
	TestFalse(TEXT("A trajectory above the workshop stays clear"),
		World->LineTraceTestByChannel(ShotStart + FVector(0, 0, 200), ShotEnd + FVector(0, 0, 200), ECC_Visibility));

	const UStaticMeshComponent* Mesh = Facility->FindComponentByClass<UStaticMeshComponent>();
	if (TestNotNull(TEXT("Facility visual"), Mesh) && TestTrue(TEXT("Workshop mesh"), Mesh->GetStaticMesh() != nullptr))
	{
		const FBox Bounds = Mesh->CalcBounds(Mesh->GetComponentTransform()).GetBox();
		TestTrue(TEXT("Mesh base sits on the placement plane"), FMath::IsNearlyZero(Bounds.Min.Z));
		TestTrue(TEXT("Visible mesh matches the collision extents"), Bounds.GetExtent().Equals(Workshop->HalfExtent));
	}

	UBaseFacilityDefinition* ShortFacility = NewObject<UBaseFacilityDefinition>();
	ShortFacility->HalfExtent = FVector(100, 80, 10);
	TestTrue(TEXT("The facility also accepts a low footprint"), Facility->SetDefinition(ShortFacility));
	TestTrue(TEXT("The combat movement probe hits a low obstacle near the floor"),
		World->SweepSingleByChannel(Hit, FVector(-250, 0, 52), FVector(250, 0, 52), FQuat::Identity,
			ECC_Visibility, FCollisionShape::MakeCapsule(24, 51)));
	TestFalse(TEXT("Eye-height sight remains clear above a low obstacle"),
		World->LineTraceTestByChannel(ShotStart, ShotEnd, ECC_Visibility));
	TestTrue(TEXT("Restore the workshop before demolition"), Facility->SetDefinition(Workshop));
	TestTrue(TEXT("Facility removal succeeds"), Facility->Destroy());
	TestFalse(TEXT("Removal clears the combat sight trace"),
		World->LineTraceTestByChannel(ShotStart, ShotEnd, ECC_Visibility));
	return true;
}

#endif
