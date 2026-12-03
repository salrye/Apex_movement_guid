// 화면 정보: 속도, 상태, 슬라이드 부스트, 속도 그래프, 조작법 (raylib 샌드박스와 같은 구성)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"

#include "MovePhysHUD.generated.h"

UCLASS()
class MOVEPHYSUE_API AMovePhysHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawSpeedGraph(const class UMovePhysMovementComponent& Movement, float X, float Y, float W, float H);
	void DrawHelp(float X, float Y);
	void DrawMenu(const class AMovePhysCharacter& Pawn, const class UMovePhysMovementComponent& Movement);
};
