#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MechaSRPGGameModeBase.generated.h"

/**
 * 기본 게임 모드. 전투/거점 모드가 생기면 이 클래스를 기반으로 분리한다.
 */
UCLASS()
class MECHASRPG_API AMechaSRPGGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMechaSRPGGameModeBase();

protected:
	virtual void BeginPlay() override;

private:
	void ReturnToExpeditionShipyard();
	void OpenSettlementDefense();
};
