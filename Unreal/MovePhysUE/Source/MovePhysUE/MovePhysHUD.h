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
	/// 우측 하단: 지금 누른 키 + 최근 입력 순서
	void DrawInputWindow(const class AMovePhysCharacter& Pawn);
	/// 위쪽 가운데: 가이드맵의 목표 무빙과 입력 순서
	void DrawGuidePanel(const class AMovePhysCharacter& Pawn);
	/// 화면 가운데: 방금 한 무빙 + 이 맵의 목표와 맞는지
	void DrawJudgement(const class AMovePhysCharacter& Pawn, const class UMovePhysMovementComponent& Movement);
	void DrawKey(float X, float Y, float W, float H, const FString& Label, bool bDown, const FString& Sub = FString(),
	             const FLinearColor& OnColor = FLinearColor(0.2f, 0.6f, 0.3f));
	void DrawCenteredText(const FString& Text, const FLinearColor& Color, float CenterX, float Y, class UFont* Font, float Scale);
};
