#include "Units/PartDamageTarget.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"
#include "MechaSRPG.h"

const FName APartDamageTarget::LeftMount(TEXT("Arm_Left"));
const FName APartDamageTarget::RightMount(TEXT("Arm_Right"));
const FName APartDamageTarget::BodyMount(TEXT("Body"));

FName APartDamageTarget::ResolveTrainingMount(const ACombatUnit* Target, FName Mount)
{
	if (const APartDamageTarget* Training = Cast<APartDamageTarget>(Target))
	{
		if (Mount == LeftMount && !Training->LeftTrainingMount.IsNone())
		{
			return Training->LeftTrainingMount;
		}
		if (Mount == RightMount && !Training->RightTrainingMount.IsNone())
		{
			return Training->RightTrainingMount;
		}
	}
	return Mount;
}

APartDamageTarget::APartDamageTarget()
{
	StartingPartHealth.Add(LeftMount, 30);
	StartingPartHealth.Add(RightMount, 30);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto AddBlock = [&](FName Name, FVector Position, FVector Scale)
	{
		UStaticMeshComponent* Block = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Block->SetupAttachment(RootComponent);
		Block->SetRelativeLocation(Position);
		Block->SetRelativeScale3D(Scale);
		Block->SetStaticMesh(Cube.Object);
		Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Block;
	};
	Body = AddBlock(TEXT("Body"), FVector(0, 0, 60), FVector(0.6, 0.8, 1.2));
	LeftArm = AddBlock(TEXT("LeftArm"), FVector(0, -65, 70), FVector(0.4, 0.35, 0.75));
	RightArm = AddBlock(TEXT("RightArm"), FVector(0, 65, 70), FVector(0.4, 0.35, 0.75));
	Readout = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Readout"));
	Readout->SetupAttachment(RootComponent);
	Readout->SetRelativeLocation(FVector(0, 0, 150));
	Readout->SetHorizontalAlignment(EHTA_Center);
	Readout->SetWorldSize(14);
}

void APartDamageTarget::BeginPlay()
{
	Super::BeginPlay();
	UpdateDisplay();
	if (!bEnableDirectTrainingInput)
	{
		return;
	}
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->IsLocalController()) return;
	EnableInput(Player);
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &APartDamageTarget::HitLeft);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &APartDamageTarget::HitRight);
	}
}

void APartDamageTarget::HitLeft()
{
	FireAt(ResolveTrainingMount(this, LeftMount));
}

void APartDamageTarget::OnAssemblyChanged()
{
	Body->SetVisibility(!IsCombatDisabled() && !HasFrameVisual() && !HasMountVisual(BodyMount));
	int32 HP = 0;
	LeftArm->SetVisibility(!HasMountVisual(LeftMount) && GetPartHealth(LeftMount, HP));
	RightArm->SetVisibility(!HasMountVisual(RightMount) && GetPartHealth(RightMount, HP));
	UpdateDisplay();
}

void APartDamageTarget::HitRight()
{
	FireAt(ResolveTrainingMount(this, RightMount));
}

void APartDamageTarget::FireAt(FName Mount)
{
	const int32 Applied = ApplyPartDamage(Mount, DamagePerHit);
	int32 Remaining = 0;
	if (GetPartHealth(Mount, Remaining))
	{
		UE_LOG(LogMechaSRPG, Display, TEXT("Training hit %s damage=%d remaining=%d"), *Mount.ToString(), Applied, Remaining);
	}
}

void APartDamageTarget::OnPartHealthChanged(FName PartId, int32 CurrentHP)
{
	Super::OnPartHealthChanged(PartId, CurrentHP);
	if (IsCombatDisabled())
	{
		Body->SetVisibility(false);
		LeftArm->SetVisibility(false);
		RightArm->SetVisibility(false);
	}
	else if (PartId == LeftMount)
	{
		LeftArm->SetVisibility(CurrentHP > 0 && !HasMountVisual(LeftMount));
	}
	else if (PartId == RightMount)
	{
		RightArm->SetVisibility(CurrentHP > 0 && !HasMountVisual(RightMount));
	}
	UpdateDisplay();
}

void APartDamageTarget::UpdateDisplay()
{
	int32 Left = 0;
	int32 Right = 0;
	const FName LeftTarget = ResolveTrainingMount(this, LeftMount);
	const FName RightTarget = ResolveTrainingMount(this, RightMount);
	GetPartHealth(LeftTarget, Left);
	GetPartHealth(RightTarget, Right);
	const FString LeftLabel = LeftTarget == LeftMount ? TEXT("L") : LeftTarget.ToString();
	const FString RightLabel = RightTarget == RightMount ? TEXT("R") : RightTarget.ToString();
	FString Status = FString::Printf(TEXT("[1] %s: %d     [2] %s: %d"), *LeftLabel, Left, *RightLabel, Right);
	int32 BodyHealth = 0;
	if (GetPartHealth(BodyMount, BodyHealth))
	{
		Status += FString::Printf(TEXT("\n[3] Body: %d"), BodyHealth);
	}
	Readout->SetText(FText::FromString(Status));
}
