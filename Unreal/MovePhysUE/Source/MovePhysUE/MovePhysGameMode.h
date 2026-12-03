// 게임 모드: 플레이 시작 시 테스트 맵과 조명을 배치하고, MovePhys 캐릭터와 HUD 를 쓴다.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "MovePhysGameMode.generated.h"

UCLASS()
class MOVEPHYSUE_API AMovePhysGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMovePhysGameMode();

	virtual void StartPlay() override;
};
