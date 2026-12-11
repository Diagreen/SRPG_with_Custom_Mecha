#include "Units/CombatUnit.h"
#include "Units/PilotDefinition.h"
#include "Assembly/AssemblyDefinition.h"
#include "Assembly/UnitFrameDefinition.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "MechaSRPG.h"

ACombatUnit::ACombatUnit()
{
	PrimaryActorTick.bCanEverTick = false;
	UnitRoot = CreateDefaultSubobject<USceneComponent>(TEXT("UnitRoot"));
	SetRootComponent(UnitRoot);
}

void ACombatUnit::BeginTurn(int32 ActionPointBudget)
{
	bAssemblyLocked = true;
	ActionPoints = IsCombatDisabled() ? 0 : FMath::Max(0, ActionPointBudget);
}

int32 ACombatUnit::GetTurnActionPointBudget(int32 BaseBudget) const
{
	const int32 Bonus = IsValid(Pilot) ? FMath::Max(0, Pilot->TurnActionPointBonus) : 0;
	return static_cast<int32>(FMath::Min<int64>(MAX_int32, static_cast<int64>(FMath::Max(0, BaseBudget)) + Bonus));
}

bool ACombatUnit::TryAssignPilot(UPilotDefinition* NewPilot)
{
	if (bAssemblyLocked || !IsValid(NewPilot))
	{
		return false;
	}
	Pilot = NewPilot;
	return true;
}

bool ACombatUnit::TryEquipAssembly(const UAssemblyDefinition* Assembly)
{
	TMap<FName, int32> NewHealth;
	if (bAssemblyLocked || !IsValid(Assembly) || !Assembly->TryBuildStartingHealth(NewHealth)
		|| (!CriticalMount.IsNone() && !NewHealth.Contains(CriticalMount)))
	{
		return false;
	}
	PartHealth = MoveTemp(NewHealth);
	EquippedParts.Reset();
	for (const FAssemblyMount& Mount : Assembly->Mounts)
	{
		EquippedParts.Add(Mount.MountId, Mount.Part);
	}
	RebuildAssemblyVisuals(Assembly);
	OnAssemblyChanged();
	return true;
}

void ACombatUnit::RebuildAssemblyVisuals(const UAssemblyDefinition* Assembly)
{
	for (const auto& Entry : MountVisuals)
	{
		Entry.Value->DestroyComponent();
	}
	MountVisuals.Reset();
	if (FrameVisual)
	{
		FrameVisual->DestroyComponent();
		FrameVisual = nullptr;
	}

	const UUnitFrameDefinition* Frame = Assembly ? Assembly->Frame.Get() : nullptr;
	if (!Frame)
	{
		return;
	}
	const auto CreateVisual = [this](UStaticMesh* Mesh, const FTransform& Transform)
	{
		UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(this);
		Visual->SetupAttachment(UnitRoot);
		Visual->SetRelativeTransform(Transform);
		Visual->SetStaticMesh(Mesh);
		Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Visual->RegisterComponent();
		return Visual;
	};
	if (Frame->Mesh)
	{
		FrameVisual = CreateVisual(Frame->Mesh, Frame->MeshTransform);
	}
	for (const FUnitFrameMount& Mount : Frame->Mounts)
	{
		const UPartDefinition* Part = GetEquippedPart(Mount.MountId);
		if (Part && Part->Mesh)
		{
			MountVisuals.Add(Mount.MountId, CreateVisual(Part->Mesh, Mount.RelativeTransform));
		}
	}
}

bool ACombatUnit::TrySpendActionPoints(int32 Cost)
{
	if (Cost < 0 || Cost > ActionPoints || IsCombatDisabled())
	{
		return false;
	}

	ActionPoints -= Cost;
	return true;
}

void ACombatUnit::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ResetForTraining();
}

void ACombatUnit::ResetForTraining()
{
	ActionPoints = 0;
	bAssemblyLocked = false;
	PartHealth.Reset();
	EquippedParts.Reset();
	if (StartingAssembly)
	{
		if (TryEquipAssembly(StartingAssembly))
		{
			return;
		}

		UE_LOG(LogMechaSRPG, Warning, TEXT("Invalid starting assembly '%s' on '%s'. Using instance part health."),
			*GetNameSafe(StartingAssembly), *GetName());
	}
	RebuildAssemblyVisuals(nullptr);
	for (const TPair<FName, int32>& Part : StartingPartHealth)
	{
		if (!Part.Key.IsNone() && Part.Value > 0)
		{
			PartHealth.Add(Part.Key, Part.Value);
		}
	}
	OnAssemblyChanged();
}

TArray<FName> ACombatUnit::GetLiveMountIds() const
{
	TArray<FName> Mounts;
	for (const auto& Entry : PartHealth)
	{
		if (Entry.Value > 0)
		{
			Mounts.Add(Entry.Key);
		}
	}
	Mounts.Sort(FNameLexicalLess());
	return Mounts;
}

FBox ACombatUnit::GetLiveMountVisualBounds(FName MountId) const
{
	int32 Health = 0;
	const UStaticMeshComponent* Visual = MountVisuals.FindRef(MountId).Get();
	return GetPartHealth(MountId, Health) && Health > 0 && IsValid(Visual) && Visual->IsVisible()
		? Visual->Bounds.GetBox() : FBox(ForceInit);
}

bool ACombatUnit::GetPartHealth(FName PartId, int32& CurrentHP) const
{
	const int32* Health = PartHealth.Find(PartId);
	CurrentHP = Health ? *Health : 0;
	return Health != nullptr;
}

bool ACombatUnit::IsCombatDisabled() const
{
	int32 Health = 0;
	return !CriticalMount.IsNone() && GetPartHealth(CriticalMount, Health) && Health == 0;
}

int32 ACombatUnit::ApplyPartDamage(FName PartId, int32 Damage)
{
	int32* Health = PartHealth.Find(PartId);
	if (!Health || *Health == 0 || Damage <= 0)
	{
		return 0;
	}

	const int32 AppliedDamage = FMath::Min(Damage, *Health);
	bAssemblyLocked = true;
	*Health -= AppliedDamage;
	const int32 RemainingHealth = *Health;
	const bool bCombatDisabled = RemainingHealth == 0 && PartId == CriticalMount;
	if (bCombatDisabled)
	{
		ActionPoints = 0;
		if (FrameVisual)
		{
			FrameVisual->SetVisibility(false);
		}
		for (const auto& Entry : MountVisuals)
		{
			Entry.Value->SetVisibility(false);
		}
	}
	else if (RemainingHealth == 0)
	{
		if (UStaticMeshComponent* Visual = MountVisuals.FindRef(PartId).Get())
		{
			Visual->SetVisibility(false);
		}
	}
	OnPartHealthChanged(PartId, RemainingHealth);
	if (bCombatDisabled)
	{
		OnCombatDisabled.Broadcast(this);
	}
	if (RemainingHealth == 0)
	{
		K2_OnPartDestroyed(PartId);
	}
	return AppliedDamage;
}
