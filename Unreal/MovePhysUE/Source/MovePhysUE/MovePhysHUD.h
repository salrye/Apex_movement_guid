// 화면 정보: 속도, 상태, 슬라이드 부스트, 속도 그래프, 조작법 (raylib 샌드박스와 같은 구성)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "trainer.hpp"

#include "MovePhysHUD.generated.h"

UCLASS()
class MOVEPHYSUE_API AMovePhysHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawSpeedGraph(const class UMovePhysMovementComponent& Movement, float X, float Y, float W, float H);
	/// 왼쪽 위 "F3 MENU": 누르면 키 안내를 펼친다
	void DrawTopLeftMenu(const class AMovePhysCharacter& Pawn);
	/// 커맨드 줄을 MaxW 안에 ">" 단위로 줄바꿈해서 그린다. 그린 줄 수
	/// 위쪽 가운데: 기술 이름 [커맨드] (이미지 시안), 아래에 실제로 누른 키
	void DrawCommandBar(const class AMovePhysCharacter& Pawn, const class UMovePhysMovementComponent& Movement);
	/// ">" 단위로 MaxW 안에 줄을 나눈다
	TArray<FString> WrapLines(const FString& Text, float MaxW, class UFont* Font, float Scale);
	int32 DrawWrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxW, class UFont* Font, float Scale);
	void DrawMenu(const class AMovePhysCharacter& Pawn, const class UMovePhysMovementComponent& Movement);
	/// 우측 하단: 지금 누른 키 + 최근 입력 순서
	void DrawInputWindow(const class AMovePhysCharacter& Pawn);
	/// 위쪽 가운데: 가이드맵의 목표 무빙과 입력 순서
	void DrawGuidePanel(const class AMovePhysCharacter& Pawn);
	/// 화면 가운데: 방금 한 무빙 + 이 맵의 목표와 맞는지
	void DrawJudgement(const class AMovePhysCharacter& Pawn, const class UMovePhysMovementComponent& Movement);
	void DrawKey(float X, float Y, float W, float H, const FString& Label, bool bDown, const FString& Sub = FString(),
	             const FLinearColor& OnColor = FLinearColor(0.2f, 0.6f, 0.3f));
	// ---- 트레이너 (캐릭터 없이 글자만) ----
	void DrawTrainer(const class AMovePhysCharacter& Pawn);
	void DrawTrainerMenu(const game::Trainer& T);
	void DrawTrainerCommand(const class AMovePhysCharacter& Pawn, const game::Trainer& T);
	void DrawTrainerRhythm(const class AMovePhysCharacter& Pawn, const game::Trainer& T);
	/// 지금 누르고 있는 키 한 줄
	void DrawKeyStrip(const class AMovePhysCharacter& Pawn, float CenterX, float Y);
	/// 사용자가 누른 키 묶음: [W + Shift] >0.42s> [Ctrl] ... (Now >= 0 이면 오래된 것은 흐리게)
	void DrawInputGroups(const std::vector<game::InputGroup>& Groups, float X, float Y, float MaxX, double Now);
	/// 맵 테스트: 연습한 기술의 커맨드 + 실제로 누른 키
	void DrawPracticedPanel(const class AMovePhysCharacter& Pawn, const class UMovePhysMovementComponent& Movement);
	void DrawCenteredText(const FString& Text, const FLinearColor& Color, float CenterX, float Y, class UFont* Font, float Scale);
};
