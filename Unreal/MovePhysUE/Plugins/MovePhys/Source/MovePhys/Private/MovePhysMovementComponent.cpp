#include "MovePhysMovementComponent.h"

#include "GameFramework/Actor.h"
#include "MovePhysCollisionWorld.h"
#include "MovePhysUnits.h"

namespace
{
	constexpr double StandEyeUnits = 64.0;   // 선 자세 눈높이 (키 72)
	constexpr double CrouchEyeUnits = 40.0;  // 앉은 자세 눈높이 (키 48)
	constexpr double GraphInterval = 1.0 / 60.0;
}

UMovePhysMovementComponent::UMovePhysMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SpeedHistory.Init(0.0f, SpeedHistorySize);
}

void UMovePhysMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	CollisionWorld = std::make_shared<FMovePhysCollisionWorld>(GetWorld(), Owner);
	const FVector Start = Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
	Sim = MakeUnique<movephys::Simulation>(Config, CollisionWorld, MovePhysUnits::FromUnreal(Start));
	FeetLocation = Start;
}

void UMovePhysMovementComponent::SetZiplines(std::vector<movephys::Zipline> Lines)
{
	if (CollisionWorld)
	{
		CollisionWorld->SetZiplines(MoveTemp(Lines));
	}
}

bool UMovePhysMovementComponent::CanGrabZipline() const
{
	return Sim && movephys::findGrabbableZipline(Sim->player(), Sim->world(), Config) >= 0;
}

const movephys::Player* UMovePhysMovementComponent::GetPlayer() const
{
	return Sim ? &Sim->player() : nullptr;
}

void UMovePhysMovementComponent::SetFrameInput(float Forward, float Right, bool bInJumpHeld, bool bCrouchHeld, double ViewYawDeg,
                                               bool bUseHeld)
{
	FrameInput.forward = FMath::Clamp(Forward, -1.0f, 1.0f);
	FrameInput.right = FMath::Clamp(Right, -1.0f, 1.0f);
	FrameInput.crouch = bCrouchHeld;
	FrameInput.use = bUseHeld;
	FrameInput.yaw = MovePhysUnits::YawFromUnreal(ViewYawDeg);
	bJumpHeld = bInJumpHeld;
}

void UMovePhysMovementComponent::TickFlatGround(movephys::Player& P, const movephys::Input& In, const movephys::MovementConfig& Cfg)
{
	static const movephys::BoxWorld Flat({movephys::AABB::fromSize(-100000, -100000, -50, 200000, 200000, 50)});
	movephys::tickPlayer(P, In, Flat, Cfg, Cfg.dt());
}

void UMovePhysMovementComponent::Respawn(const FVector& InFeetLocation)
{
	if (!Sim)
	{
		return;
	}
	Sim->respawn(MovePhysUnits::FromUnreal(InFeetLocation));
	Accumulator = 0.0;
	PeakSpeed = 0.0;
	EyeHeightUnits = StandEyeUnits;
	FeetLocation = InFeetLocation;
	SpeedHistory.Init(0.0f, SpeedHistorySize);
	SpeedHistoryHead = 0;
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorLocation(InFeetLocation);
	}
}

void UMovePhysMovementComponent::SetTickRate(double Hz)
{
	if (Sim)
	{
		Sim->setTickRate(Hz);
		Accumulator = 0.0;
	}
	Config.tickRate = Hz;
}

double UMovePhysMovementComponent::GetTickRate() const
{
	return Sim ? Sim->config().tickRate : Config.tickRate;
}

double UMovePhysMovementComponent::GetEyeHeightCm() const
{
	return EyeHeightUnits * MovePhysUnits::UnitToCm;
}

void UMovePhysMovementComponent::GetSpeedHistory(TArray<float>& Out) const
{
	Out.SetNum(SpeedHistorySize);
	for (int32 i = 0; i < SpeedHistorySize; ++i)
	{
		Out[i] = SpeedHistory[(SpeedHistoryHead + i) % SpeedHistorySize];
	}
}

void UMovePhysMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Sim)
	{
		return;
	}

	const double FrameTime = FMath::Min(static_cast<double>(DeltaTime), 0.25);
	if (!bPaused)
	{
		Accumulator += FrameTime * TimeScale;
	}

	// ---- 고정 틱 물리 ----
	const double Dt = Sim->config().dt();
	while (Accumulator >= Dt)
	{
		movephys::Input In = FrameInput;
		In.jump = bJumpHeld || bPendingJump;
		In.sprintToggle = bPendingSprintToggle;  // 한 틱에만 전달 → 한 번 누름 = 한 번 토글
		if (bPendingForward)
		{
			In.forward = 1.0;  // 휠 한 칸 = W 를 한 틱 누른 것
		}
		bPendingJump = bPendingSprintToggle = bPendingForward = false;

		Sim->tick(In);
		Accumulator -= Dt;

		const movephys::Player& P = Sim->player();
		if (OnPhysicsTick)
		{
			OnPhysicsTick(P, In, Sim->time());
		}
		if (P.wallJumped)
		{
			WallJumpFlash = 0.6;
		}
		const double Speed = P.speed2D();
		PeakSpeed = FMath::Max(PeakSpeed, Speed);
		GraphTimer += Dt;
		while (GraphTimer >= GraphInterval)
		{
			SpeedHistory[SpeedHistoryHead] = static_cast<float>(Speed);
			SpeedHistoryHead = (SpeedHistoryHead + 1) % SpeedHistorySize;
			GraphTimer -= GraphInterval;
		}
	}
	WallJumpFlash = FMath::Max(0.0, WallJumpFlash - FrameTime);

	// ---- 렌더링 위치: 직전 틱과 현재 틱 사이를 보간 ----
	const movephys::Player& P = Sim->player();
	FeetLocation = MovePhysUnits::ToUnreal(Sim->interpolatedPos(Accumulator / Dt));
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorLocation(FeetLocation);
	}

	// 눈높이: 지상에서는 부드럽게, 공중 웅크리기는 발이 올라가므로 즉시 맞춘다
	const double EyeTarget = P.crouched ? CrouchEyeUnits : StandEyeUnits;
	EyeHeightUnits = P.onGround ? EyeHeightUnits + (EyeTarget - EyeHeightUnits) * FMath::Min(1.0, 15.0 * FrameTime)
	                            : EyeTarget;
}
