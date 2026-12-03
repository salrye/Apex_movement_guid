// 1인칭 플레이어. 입력을 읽어 MovePhys 이동 컴포넌트에 넘기고, 카메라만 다룬다.
// 이동 물리는 전부 UMovePhysMovementComponent(= movephys 엔진)가 계산한다.
//
// 입력 에셋 없이 키를 직접 읽는다 (raylib 샌드박스와 같은 키 배치).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"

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

	// ---- F8 메뉴 (HUD 가 그린다) ----
	enum EMenuItem : int32 { MenuSensitivity, MenuTickRate, MenuResume, MenuItemCount };
	bool IsMenuOpen() const { return bMenuOpen; }
	int32 GetMenuSelection() const { return MenuSelection; }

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
