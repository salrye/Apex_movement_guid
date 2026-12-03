#include "MovePhysCharacter.h"

#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MovePhysMovementComponent.h"
#include "MovePhysTestMap.h"
#include "MovePhysUnits.h"

namespace
{
	constexpr double TickRates[] = {60.0, 120.0, 144.0, 200.0, 240.0};
	constexpr double MaxPitch = 89.0;
	// 3인칭 카메라: 눈 위치에서 뒤로 160u, 위로 30u
	constexpr double ThirdPersonBackU = 160.0;
	constexpr double ThirdPersonUpU = 30.0;
}

AMovePhysCharacter::AMovePhysCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	// 루트 = 발 위치. 회전하지 않는다 (충돌 박스는 항상 축 정렬)
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(100.0f);
	Camera->bUsePawnControlRotation = false;

	Movement = CreateDefaultSubobject<UMovePhysMovementComponent>(TEXT("MovePhys"));
}

void AMovePhysCharacter::BeginPlay()
{
	Super::BeginPlay();
	// 입력보다 이동 컴포넌트가 늦게 틱하도록: 캐릭터(입력) → 컴포넌트(물리)
	Movement->AddTickPrerequisiteActor(this);
	RespawnAt(0);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void AMovePhysCharacter::RespawnAt(int32 Index)
{
	const TArray<FMovePhysSpawnPoint> Spawns = AMovePhysTestMap::GetSpawnPoints();
	if (!Spawns.IsValidIndex(Index))
	{
		return;
	}
	SpawnIndex = Index;
	ViewYaw = Spawns[Index].YawDeg;
	ViewPitch = 0.0;
	Movement->Respawn(Spawns[Index].Feet);
}

FString AMovePhysCharacter::GetAreaName() const
{
	const TArray<FMovePhysSpawnPoint> Spawns = AMovePhysTestMap::GetSpawnPoints();
	return Spawns.IsValidIndex(SpawnIndex) ? Spawns[SpawnIndex].Name : FString();
}

void AMovePhysCharacter::HandleKeys(APlayerController* PC)
{
	// 시선
	double Dx = 0.0;
	double Dy = 0.0;
	PC->GetInputMouseDelta(Dx, Dy);
	ViewYaw = FMath::UnwindDegrees(ViewYaw + Dx * MouseSensitivity);
	ViewPitch = FMath::Clamp(ViewPitch + Dy * MouseSensitivity, -MaxPitch, MaxPitch);

	// 누른 순간 입력
	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		Movement->PressJump();
	}
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		Movement->PulseForward();  // 휠 업 = 전진 한 틱 (탭 스트레이프용)
	}
	if (PC->WasInputKeyJustPressed(EKeys::LeftShift))
	{
		Movement->PressSprintToggle();
	}

	// 샌드박스 기능
	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		RespawnAt(SpawnIndex);
	}
	const FKey AreaKeys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven};
	for (int32 i = 0; i < UE_ARRAY_COUNT(AreaKeys); ++i)
	{
		if (PC->WasInputKeyJustPressed(AreaKeys[i]))
		{
			RespawnAt(i);
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::V))
	{
		bThirdPerson = !bThirdPerson;
	}
	if (PC->WasInputKeyJustPressed(EKeys::T))
	{
		Movement->TimeScale = Movement->TimeScale == 1.0f ? 0.25f : 1.0f;
	}
	if (PC->WasInputKeyJustPressed(EKeys::P))
	{
		Movement->bPaused = !Movement->bPaused;
	}
	if (PC->WasInputKeyJustPressed(EKeys::F2))
	{
		TickRateIndex = (TickRateIndex + 1) % UE_ARRAY_COUNT(TickRates);
		Movement->SetTickRate(TickRates[TickRateIndex]);
	}

	// 계속 누르는 입력
	const float Forward = (PC->IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (PC->IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);
	const float Right = (PC->IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (PC->IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
	Movement->SetFrameInput(Forward, Right, PC->IsInputKeyDown(EKeys::SpaceBar), PC->IsInputKeyDown(EKeys::LeftControl),
	                        ViewYaw);
}

void AMovePhysCharacter::UpdateCamera()
{
	const FRotator ViewRot(ViewPitch, ViewYaw, 0.0);
	const FVector Eye(0.0, 0.0, Movement->GetEyeHeightCm());
	if (bThirdPerson)
	{
		const FVector Offset = -ViewRot.Vector() * ThirdPersonBackU * MovePhysUnits::UnitToCm +
		                       FVector(0.0, 0.0, ThirdPersonUpU * MovePhysUnits::UnitToCm);
		Camera->SetRelativeLocation(Eye + Offset);
	}
	else
	{
		Camera->SetRelativeLocation(Eye);
	}
	Camera->SetWorldRotation(ViewRot);
	if (AController* C = GetController())
	{
		C->SetControlRotation(ViewRot);
	}
}

void AMovePhysCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		HandleKeys(PC);
	}
	UpdateCamera();

	// 3인칭: 충돌 박스와 속도 방향 표시
	if (bThirdPerson)
	{
		if (const movephys::Player* P = Movement->GetPlayer())
		{
			const movephys::MovementConfig& Cfg = Movement->GetConfig();
			const double H = P->height(Cfg) * MovePhysUnits::UnitToCm;
			const double Hw = Cfg.hullHalfWidth * MovePhysUnits::UnitToCm;
			const FVector Center = GetActorLocation() + FVector(0.0, 0.0, H * 0.5);
			const FColor Color = P->sliding ? FColor::Orange : (P->onGround ? FColor::White : FColor::Cyan);
			DrawDebugBox(GetWorld(), Center, FVector(Hw, Hw, H * 0.5), Color, false, -1.0f, 0, 1.5f);
			DrawDebugLine(GetWorld(), Center, Center + MovePhysUnits::ToUnreal(P->vel) * 0.25, FColor::Red, false, -1.0f, 0, 2.0f);
		}
	}
}
