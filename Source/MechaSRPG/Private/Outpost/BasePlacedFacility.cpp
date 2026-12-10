#include "Outpost/BasePlacedFacility.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Outpost/BaseFacilityDefinition.h"

namespace
{
	bool HasValidFootprint(const UBaseFacilityDefinition* Definition)
	{
		return IsValid(Definition) && !Definition->HalfExtent.ContainsNaN()
			&& Definition->HalfExtent.GetMin() > UE_KINDA_SMALL_NUMBER;
	}
}

ABasePlacedFacility::ABasePlacedFacility()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("GroundOrigin")));
	Footprint = CreateDefaultSubobject<UBoxComponent>(TEXT("Footprint"));
	Footprint->SetupAttachment(RootComponent);
	Footprint->SetCollisionProfileName(TEXT("BlockAll"));
	Footprint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Footprint->SetGenerateOverlapEvents(false);

	FacilityMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FacilityMesh"));
	FacilityMesh->SetupAttachment(RootComponent);
	FacilityMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool ABasePlacedFacility::SetDefinition(UBaseFacilityDefinition* NewDefinition)
{
	if (bDefinitionLocked || !HasValidFootprint(NewDefinition))
	{
		return false;
	}
	Definition = NewDefinition;
	ApplyDefinition();
	return true;
}

void ABasePlacedFacility::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyDefinition();
}

void ABasePlacedFacility::ApplyDefinition()
{
	if (!HasValidFootprint(Definition))
	{
		Footprint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FacilityMesh->SetStaticMesh(nullptr);
		return;
	}

	const FVector Extent = Definition->HalfExtent;
	const FVector Center(0, 0, Extent.Z);
	Footprint->SetBoxExtent(Extent);
	Footprint->SetRelativeLocation(Center);
	Footprint->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	UStaticMesh* Mesh = Definition->Mesh.Get();
	FacilityMesh->SetStaticMesh(Mesh);
	FacilityMesh->SetRelativeTransform(FTransform::Identity);
	if (Mesh && Mesh->GetBounds().BoxExtent.GetMin() > UE_KINDA_SMALL_NUMBER)
	{
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		const FVector Scale = Extent / Bounds.BoxExtent;
		FacilityMesh->SetRelativeScale3D(Scale);
		FacilityMesh->SetRelativeLocation(Center - Bounds.Origin * Scale);
	}
}
