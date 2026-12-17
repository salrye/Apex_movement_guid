// 1인칭 플레이어. 입력을 읽어 MovePhys 이동 컴포넌트에 넘기고, 카메라만 다룬다.
// 이동 물리는 전부 UMovePhysMovementComponent(= movephys 엔진)가 계산한다.
//
// 입력 에셋 없이 키를 직접 읽는다 (raylib 샌드박스와 같은 키 배치).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "moves.hpp"    // Engine/game/moves.hpp: 무빙 성공 판정, 입력 기록 (raylib 샌드박스와 공유)
#include "trainer.hpp"  // Engine/game/trainer.hpp: 커맨드 → 리듬 트레이너

#include "MovePhysCharacter.generated.h"

class UCameraComponent;
class UMovePhysMovementComponent;

UCLASS()
class MOVEPHYSUE_API AMovePhysCharacter : public APawn
{
	GENERATED_BODY()

public:
	AMovePhysCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UMovePhysMovementComponent* GetMovePhys() const { return Movement; }
	bool IsThirdPerson() const { return bThirdPerson; }
	FString GetAreaName() const;

	/// 마우스 감도 (Apex 기준): 마우스 1카운트당 회전 = 0.022도 x 감도. 같은 DPI 면 Apex 감도 숫자를 그대로 넣는다.
	/// F8 메뉴에서 바꾸면 GameUserSettings.ini 에 저장된다.
	UPROPERTY(EditAnywhere, Category = "MovePhys", meta = (ClampMin = "0.1", ClampMax = "20.0"))
	float Sensitivity = 5.0f;

	static constexpr double DegPerCount = 0.022;
	static constexpr float MinSensitivity = 0.1f;
	static constexpr float MaxSensitivity = 20.0f;

	// ---- Esc 설정 메뉴 (F8 도 됨, HUD 가 그린다): 모든 설정을 여기서 바꾼다 ----
	enum EMenuItem : int32
	{
		MenuSensitivity,
		MenuTickRate,
		MenuThirdPerson,
		MenuSlowMo,
		MenuPause,
		MenuHelp,
		MenuResume,
		MenuMainScreen,
		MenuQuit,
		MenuItemCount
	};
	bool IsMenuOpen() const { return bMenuOpen; }
	int32 GetMenuSelection() const { return MenuSelection; }
	/// 메뉴의 "일시정지" 값 (메뉴를 닫으면 이 상태로 돌아간다)
	bool IsPausedAfterMenu() const { return bPausedBeforeMenu; }

	// ---- 메인 화면 (시작 화면) ----
	enum EMainItem : int32 { MainTrainer, MainFreePlay, MainSettings, MainQuit, MainItemCount };
	bool IsMainScreen() const { return bMainScreen; }
	int32 GetMainSelection() const { return MainSelection; }

	// ---- 무빙 판정 / 입력 표시 (HUD 가 그린다) ----
	const game::MoveTracker& GetTracker() const { return Tracker; }
	const game::InputLog& GetInputLog() const { return InputLog; }
	/// 지금 서 있는 가이드맵 번호 (가이드맵이 아니면 -1)
	int32 GetCurrentGuide() const { return CurrentGuide; }
	/// 레인·코스 끝 지점에 서 있으면 다음 무빙의 스폰 번호, 아니면 -1 (Enter = 그리로 이동, R = 처음부터)
	int32 GetLaneEndNextSpawn() const { return LaneEndNextSpawn; }
	/// GetLaneEndNextSpawn 이 이 값이면 마지막 맵의 끝: Enter = 메뉴(무빙 트레이너)로
	static constexpr int32 LaneEndToMenu = -2;
	/// 입력 기록에 쓰는 실제 경과 시간(초)
	double GetRealTime() const { return RealTime; }
	bool IsWheelUpLit() const { return WheelUpFlash > 0.0; }
	bool IsWheelDownLit() const { return WheelDownFlash > 0.0; }
	/// 좌우 시선 회전량 (부드럽게 한 값, 마우스 카운트/프레임)
	double GetMouseTurn() const { return MouseTurn; }

	// ---- 트레이너 (1 커맨드 → 2 리듬 → 3 맵 테스트) ----
	/// true = 캐릭터 없이 글자만 보이는 트레이너 화면, false = 맵 테스트 (캐릭터 조작)
	bool IsTrainerMode() const { return bTrainerMode; }
	/// F3: 왼쪽 위 메뉴(키 안내) 열림
	bool IsHelpOpen() const { return bHelpOpen; }
	const game::Trainer& GetTrainer() const { return Trainer; }
	/// 맵 테스트 중 최근 키 입력 (누름/뗌, 오래된 것부터)
	const std::vector<game::KeyEvent>& GetKeyEvents() const { return KeyEvents; }
	/// 지금 위치에서 할 커맨드: 코스 구간 → 그 구간의 커맨드, 가이드맵 → 그 레인의 기술. 없으면 nullptr
	const game::Combo* GetCurrentCombo() const;
	/// 마우스를 돌리는 방향: -1 = 왼쪽, +1 = 오른쪽, 0 = 멈춤 (탭 스트레이프 커맨드용)
	int32 GetMouseDirection() const { return MouseDir; }

private:
	void HandleKeys(class APlayerController* PC, float DeltaSeconds);
	void HandleMenuKeys(class APlayerController* PC, float DeltaSeconds);
	void SetMenuOpen(bool bOpen);
	void ChangeSensitivity(float Delta);
	void ChangeTickRate(int32 Delta);
	void LoadSettings();
	void SaveSettings() const;
	void RespawnAt(int32 Index);
	void UpdateCamera();

	bool bMenuOpen = false;
	bool bPausedBeforeMenu = false;  // 메뉴를 열기 전 일시정지 상태 (닫을 때 되돌린다)
	int32 MenuSelection = MenuSensitivity;
	float MenuRepeatTimer = 0.0f;    // 좌/우를 누르고 있을 때 값이 계속 바뀌도록

	void LogPressedKeys(class APlayerController* PC);
	/// 이번 프레임에 누르거나 뗀 게임 키
	void PollKeyEvents(class APlayerController* PC, std::vector<game::KeyEvent>& Out) const;
	void HandleTrainerKeys(class APlayerController* PC);
	/// 마우스 좌우 이동 → Mouse L / Mouse R 누름·뗌 이벤트
	void UpdateMouseDirection(class APlayerController* PC, std::vector<game::KeyEvent>& Out);
	void EnterTrainer();
	void RebuildTrainerCombos();
	void EnterMapTest();
	void EnterMainScreen();
	void EnterFreePlay();
	void HandleMainKeys(class APlayerController* PC);
	void QuitGame(class APlayerController* PC);
	bool bMainScreen = false;
	int32 MainSelection = MainTrainer;

	game::Trainer Trainer;
	std::vector<game::KeyEvent> KeyEvents;
	const game::Combo* LastCombo = nullptr;  // 커맨드가 바뀌면 입력 기록을 비운다
	std::vector<game::KeyEvent> FrameEvents;  // 이번 프레임에 누르거나 뗀 키 (마우스 방향 포함)
	int32 MouseDir = 0;
	double MouseLastMoveTime = 0.0;
	static constexpr double MouseStopDelay = 0.1;  // 이만큼 안 움직이면 "멈춤"
	bool bTrainerMode = true;
	bool bHelpOpen = false;
	static constexpr size_t MaxKeyEvents = 48;

	game::MoveTracker Tracker;
	game::InputLog InputLog;
	int32 CurrentGuide = -1;
	int32 LaneEndNextSpawn = -1;
	double RealTime = 0.0;
	double WheelUpFlash = 0.0;    // 휠은 "누르고 있는" 상태가 없으므로 굴린 뒤 잠깐 켜 둔다
	double WheelDownFlash = 0.0;
	double MouseTurn = 0.0;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UMovePhysMovementComponent> Movement;

	double ViewYaw = 0.0;
	double ViewPitch = 0.0;
	bool bThirdPerson = false;
	int32 SpawnIndex = 0;
	int32 TickRateIndex = 0;
};
