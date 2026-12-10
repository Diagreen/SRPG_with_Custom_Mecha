#include "Combat/DestructibleCover.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADestructibleCover::ADestructibleCover()
{
	PrimaryActorTick.bCanEverTick = false;
	CoverMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoverMesh"));
	SetRootComponent(CoverMesh);
	CoverMesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CoverMesh->SetStaticMesh(DefaultMesh.Object);
}

void ADestructibleCover::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	IntactMesh = CoverMesh->GetStaticMesh();
	IntactCollision = CoverMesh->GetCollisionEnabled();
	bIntactVisible = CoverMesh->IsVisible();
	CoverHealth = FMath::Max(1, StartingHealth);
}

void ADestructibleCover::RestoreCover()
{
	CoverHealth = FMath::Max(1, StartingHealth);
	CoverMesh->SetStaticMesh(IntactMesh);
	CoverMesh->SetCollisionEnabled(IntactCollision);
	CoverMesh->SetVisibility(bIntactVisible);
}

int32 ADestructibleCover::ApplyCoverDamage(int32 Damage)
{
	if (Damage <= 0 || CoverHealth == 0)
	{
		return 0;
	}

	const int32 AppliedDamage = FMath::Min(Damage, CoverHealth);
	CoverHealth -= AppliedDamage;
	if (CoverHealth == 0)
	{
		CoverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (DestroyedMesh)
		{
			CoverMesh->SetStaticMesh(DestroyedMesh);
		}
		else
		{
			CoverMesh->SetVisibility(false);
		}
	}
	return AppliedDamage;
}
