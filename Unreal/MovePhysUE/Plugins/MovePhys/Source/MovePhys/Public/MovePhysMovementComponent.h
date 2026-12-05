// movephys 엔진으로 액터를 움직이는 컴포넌트.
//
// - 물리는 엔진의 고정 틱(기본 60Hz)으로 계산하고, 화면은 틱 사이를 보간해 액터 위치를 옮긴다.
// - 액터 위치 = 플레이어 "발 중앙" (Unreal 좌표, cm).
// - 입력은 소유자(캐릭터)가 매 프레임 SetFrameInput / Press* 로 넣어 준다.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "movephys/simulation.hpp"
#include "Templates/UniquePtr.h"

#include "MovePhysMovementComponent.generated.h"

UCLASS(ClassGroup = (MovePhys), meta = (BlueprintSpawnableComponent))
class MOVEPHYS_API UMovePhysMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMovePhysMovementComponent();

	// ---- 입력 ----

	/// 계속 누르고 있는 입력 (매 프레임 갱신). ViewYawDeg 는 Unreal 기준 시선 yaw(도).
	/// bUseHeld = 상호작용 키(E): 집라인 잡기
	void SetFrameInput(float Forward, float Right, bool bJumpHeld, bool bCrouchHeld, double ViewYawDeg, bool bUseHeld = false);
	/// "누른 순간" 입력: 다음 물리 틱에 한 번 전달된다
	void PressJump() { bPendingJump = true; }
	void PressSprintToggle() { bPendingSprintToggle = true; }
	/// 전진을 한 틱만 누른 것으로 처리 (마우스 휠 업, 탭 스트레이프용)
	void PulseForward() { bPendingForward = true; }

	// ---- 제어 ----

	/// 집라인 설치 (movephys 좌표). BeginPlay 뒤에 호출
	void SetZiplines(std::vector<movephys::Zipline> Lines);
	/// 지금 E 를 누르면 잡을 수 있는 줄이 있는가 (HUD 안내용)
	bool CanGrabZipline() const;

	/// 넓은 평지에서 물리 한 틱 (게임 모듈이 엔진 함수를 직접 링크하지 않고 쓸 수 있게: 트레이너 타이밍 측정용)
	static void TickFlatGround(movephys::Player& P, const movephys::Input& In, const movephys::MovementConfig& Cfg);

	/// 발 위치(Unreal cm)에서 새로 시작한다
	void Respawn(const FVector& FeetLocation);
	/// 물리 틱 속도(Hz). 위치·속도는 유지된다
	void SetTickRate(double Hz);
	double GetTickRate() const;

	UPROPERTY(EditAnywhere, Category = "MovePhys")
	float TimeScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "MovePhys")
	bool bPaused = false;

	// ---- 상태 조회 (HUD·카메라용) ----

	/// BeginPlay 전에는 nullptr
	const movephys::Player* GetPlayer() const;
	const movephys::MovementConfig& GetConfig() const { return Config; }
	/// 보간된 발 위치 (Unreal cm)
	FVector GetFeetLocation() const { return FeetLocation; }
	/// 부드럽게 보간된 눈높이 (cm, 발 기준)
	double GetEyeHeightCm() const;
	double GetPeakSpeed() const { return PeakSpeed; }
	/// 벽점프 직후 잠깐 양수 (HUD 표시용, 초)
	double GetWallJumpFlash() const { return WallJumpFlash; }

	/// 시뮬레이션 경과 시간(초). 일시정지 중에는 멈춘다
	double GetSimTime() const { return Sim ? Sim->time() : 0.0; }

	/// 물리 한 틱이 끝날 때마다 호출된다 (그 틱의 결과 상태, 들어간 입력, 시뮬레이션 시간). 무빙 판정용
	TFunction<void(const movephys::Player&, const movephys::Input&, double)> OnPhysicsTick;

	/// 최근 5초 수평 속도 (초당 60개, 오래된 것부터)
	static constexpr int32 SpeedHistorySize = 300;
	void GetSpeedHistory(TArray<float>& Out) const;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	movephys::MovementConfig Config;
	TUniquePtr<movephys::Simulation> Sim;
	std::shared_ptr<class FMovePhysCollisionWorld> CollisionWorld;  // Sim 도 같은 객체를 쓴다
	double Accumulator = 0.0;

	movephys::Input FrameInput;
	bool bJumpHeld = false;
	bool bPendingJump = false;
	bool bPendingSprintToggle = false;
	bool bPendingForward = false;

	FVector FeetLocation = FVector::ZeroVector;
	double EyeHeightUnits = 64.0;
	double PeakSpeed = 0.0;
	double WallJumpFlash = 0.0;

	TArray<float> SpeedHistory;
	int32 SpeedHistoryHead = 0;
	double GraphTimer = 0.0;
};
