#pragma once

#include "Engine/GameInstance.h"
#include "MechaSRPGGameInstance.generated.h"

UCLASS()
class MECHASRPG_API UMechaSRPGGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void StartGameInstance() override;
};
