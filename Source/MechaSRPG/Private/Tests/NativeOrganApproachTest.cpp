#if WITH_DEV_AUTOMATION_TESTS
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/WeaponPartDefinition.h"
#include "Combat/Chunks/M1CommandSet.h"
#include "Combat/CombatSlice.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Units/CombatUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeOrganApproachTest, "MechaSRPG.Combat.Automatic.NativeApproach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNativeOrganApproachTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Combat world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->InitializeActorsForPlay(FURL());
	const UAssemblyDefinition* HookPreset = LoadObject<UAssemblyDefinition>(nullptr,
		TEXT("/Game/MechaSRPG/Mecha/Modular/Native/Presets/DA_Unit_NativeFrame_A_Runner_Hook.DA_Unit_NativeFrame_A_Runner_Hook"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	ACombatSlice* Slice = World->SpawnActor<ACombatSlice>();
	ACombatUnit* Native = World->SpawnActor<ACombatUnit>();
	ACombatUnit* Target = World->SpawnActor<ACombatUnit>();
	if (!TestNotNull(TEXT("Hook preset"), HookPreset) || !TestNotNull(TEXT("Floor mesh"), Cube)
		|| !TestNotNull(TEXT("Combat controller"), Slice) || !TestNotNull(TEXT("Enemy"), Native)
		|| !TestNotNull(TEXT("Target"), Target))
	{
		return false;
	}
	if (!TestTrue(TEXT("Hook equips"), Native->TryEquipAssembly(HookPreset)))
	{
		return false;
	}
	const UWeaponPartDefinition* Hook = Cast<UWeaponPartDefinition>(Native->GetEquippedPart(TEXT("Weapon")));
	if (!TestNotNull(TEXT("Hook weapon data"), Hook))
	{
		return false;
	}

	const auto MakeObstacle = [&](const FVector& Location, const FVector& Scale)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Actor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		Actor->SetActorScale3D(Scale);
		return Actor;
	};
	MakeObstacle(FVector(250, 0, -50), FVector(14, 8, 1));
	Slice->Enemies.Add(Native);
	Slice->Allies.Add(Target);
	Slice->EnemyCommands = NewObject<UM1CommandSet>(Slice);
	Slice->EnemyCommands->Rules.AddDefaulted_GetRef().Action = EM1CommandAction::ApproachAndFire;

	const auto RunEnemy = [&](float TargetDistance, float MovementBudget)
	{
		Native->SetActorLocation(FVector::ZeroVector);
		Target->SetActorLocation(FVector(TargetDistance, 0, 0));
		Slice->StopMovement();
		Slice->Turns.Stop();
		Slice->Turns.Start();
		Slice->Turns.TryCompletePhase(EFactionTurnPhase::AllyCommand, 1);
		Slice->Turns.TryCompletePhase(EFactionTurnPhase::AllyAutomatic, 1);
		Slice->Magazines.Reset();
		Slice->BaseMovementCm = MovementBudget;
		Slice->BeginAutomaticPhase();
		Slice->RunNextAutomaticUnit();
		for (int32 Step = 0; Step < 40 && Slice->IsActorTickEnabled(); ++Step)
		{
			Slice->Tick(0.1f);
		}
	};

	const float Range = Hook->AttackStats.Range;
	RunEnemy(Range * 2.5f, Range * 2.5f);
	TestTrue(TEXT("Enemy advances farther than the old halfway destination"), Native->GetActorLocation().X > Range * 1.25f);
	TestTrue(TEXT("Enemy stops at the first clear point in weapon range"),
		FVector::Dist(Native->GetActorLocation(), Target->GetActorLocation()) <= Range
		&& FVector::Dist(Native->GetActorLocation(), Target->GetActorLocation()) > Range - 30.0f);
	TestTrue(TEXT("Enemy spends its turn allowance after approaching"),
		Slice->Magazines.Contains(Native)
		&& Slice->Magazines.FindChecked(Native).GetAmmo() == Hook->M1AmmoCapacity - Hook->M1ShotsPerTurn);

	RunEnemy(Range * 2.5f, Range * 0.5f);
	TestTrue(TEXT("Movement budget bounds the approach"), FMath::IsNearlyEqual(Native->GetActorLocation().X, Range * 0.5, 0.1));
	TestFalse(TEXT("Enemy cannot fire if its budget runs out before range"), Slice->Magazines.Contains(Native));

	RunEnemy(Range * 0.75f, Range);
	TestTrue(TEXT("A ready enemy fires without needing to advance"),
		Native->GetActorLocation().IsNearlyZero() && Slice->Magazines.Contains(Native));

	MakeObstacle(FVector(Range, 0, 60), FVector(0.4, 2, 1.2));
	RunEnemy(Range * 2.5f, Range * 2.5f);
	TestTrue(TEXT("Approach stops at blocking terrain"), Native->GetActorLocation().X > 0 && Native->GetActorLocation().X < Range);
	TestFalse(TEXT("Blocked enemy cannot fire through the obstacle"), Slice->Magazines.Contains(Native));

	Slice->Turns.Stop();
	Slice->Turns.Start();
	Slice->SelectedAlly = Target;
	Native->SetActorLocation(FVector::ZeroVector);
	Target->SetActorLocation(FVector(Range * 0.75f, 0, 0));
	TestEqual(TEXT("The overview marks an enemy that can react here"), Slice->RefreshReactionPreview(), 1);
	TestTrue(TEXT("The live organ draws a range outline"), !Slice->ReactionPreview->BatchedLines.IsEmpty());
	Target->SetActorLocation(FVector(Range * 2.5f, 0, 0));
	TestEqual(TEXT("An out-of-range target is not currently threatened"), Slice->RefreshReactionPreview(), 0);
	TestTrue(TEXT("The nominal range remains visible from outside it"), !Slice->ReactionPreview->BatchedLines.IsEmpty());
	Slice->Magazines.Add(Native, FM1WeaponMagazine(0));
	TestEqual(TEXT("A depleted enemy has no reaction threat"), Slice->RefreshReactionPreview(), 0);
	TestTrue(TEXT("A depleted enemy has no outline"), Slice->ReactionPreview->BatchedLines.IsEmpty());
	// The carrier mesh has no visibility collision. Movement still reserves its footprint.
	ACombatUnit* Carrier = World->SpawnActor<ACombatUnit>(FVector(0, -200, 0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Carrier unit"), Carrier))
	{
		return false;
	}
	AStaticMeshActor* Hull = MakeObstacle(FVector(0, -200, 50), FVector(1, 3, 1));
	Hull->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Hull->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("NoCollision"));
	TestTrue(TEXT("Hull is attached to the carrier unit"), Hull->AttachToActor(Carrier, FAttachmentTransformRules::KeepWorldTransform));
	Slice->ExpeditionCarrier = Carrier;
	Slice->Allies.Add(Carrier);
	Native->SetActorLocation(FVector(550, 300, 0));

	const auto Advance = [&](ACombatUnit* Unit, const FVector& Destination)
	{
		Slice->StopMovement();
		Slice->SelectedAlly = Unit;
		Slice->MovementRemainingCm = 400.0;
		Slice->MoveDestination = Destination;
		Slice->Tick(1.0f);
	};

	const FVector OutsideHull(-100, -200, 0);
	Target->SetActorLocation(OutsideHull);
	Advance(Target, FVector(100, -200, 0));
	TestTrue(TEXT("A mech cannot cross the carrier hull in a single step"), Target->GetActorLocation().Equals(OutsideHull));

	const FVector CarrierStart = Carrier->GetActorLocation();
	Target->SetActorLocation(FVector(110, -300, 0));
	Advance(Carrier, FVector(200, -200, 0));
	TestTrue(TEXT("The carrier's flank cannot sweep through another unit"), Carrier->GetActorLocation().Equals(CarrierStart));

	Target->SetActorLocation(FVector(110, 250, 0));
	Advance(Carrier, FVector(200, -200, 0));
	TestTrue(TEXT("The carrier can still move along a clear stretch of floor"), Carrier->GetActorLocation().X > 0.0);
	return true;
}
#endif
