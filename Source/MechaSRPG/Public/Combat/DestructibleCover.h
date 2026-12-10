#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "DestructibleCover.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class MECHASRPG_API ADestructibleCover : public AActor
{
	GENERATED_BODY()

public:
	ADestructibleCover();

	UFUNCTION(BlueprintPure, Category = "Combat|Cover")
	int32 GetCoverHealth() const { return CoverHealth; }

	UFUNCTION(BlueprintCallable, Category = "Combat|Cover")
	int32 ApplyCoverDamage(int32 Damage);

	void RestoreCover();

protected:
	virtual void PostInitializeComponents() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Combat|Cover")
	TObjectPtr<UStaticMeshComponent> CoverMesh;

	UPROPERTY(EditAnywhere, Category = "Combat|Cover", meta = (ClampMin = "1"))
	int32 StartingHealth = 20;

	UPROPERTY(EditAnywhere, Category = "Combat|Cover")
	TObjectPtr<UStaticMesh> DestroyedMesh;

	UPROPERTY(Transient)
	int32 CoverHealth = 0;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> IntactMesh;

	ECollisionEnabled::Type IntactCollision = ECollisionEnabled::NoCollision;
	bool bIntactVisible = true;
};
