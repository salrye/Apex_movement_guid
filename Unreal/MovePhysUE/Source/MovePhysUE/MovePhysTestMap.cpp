#include "MovePhysTestMap.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MovePhysUnits.h"
#include "UObject/ConstructorHelpers.h"
#include "map.hpp"  // Engine/game/map.hpp (raylib 샌드박스와 공유)

namespace
{
	// 경사로 구역 (Unreal 전용): 엔진의 "걸을 수 있는 경사" 한계는 약 45.6도
	constexpr double RampDegrees[] = {20.0, 30.0, 40.0, 50.0};
	constexpr double RampLengthU = 600.0;
	constexpr double RampWidthU = 200.0;
	constexpr double RampThicknessU = 20.0;
	constexpr double RampAreaY = 2600.0;  // movephys 좌표 (기존 구역과 겹치지 않는 곳)
	constexpr double RampSpacingU = 300.0;

	FLinearColor ToLinear(const game::Rgba& C)
	{
		return FLinearColor(FColor(C.r, C.g, C.b, C.a));
	}
}

AMovePhysTestMap::AMovePhysTestMap()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = Cube.Object;
	BaseMaterial = Material.Object;
}

void AMovePhysTestMap::AddBlock(const FVector& CenterCm, const FVector& SizeCm, const FRotator& Rotation,
                                const FLinearColor& Color, bool bCollision)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(CubeMesh);
	Mesh->SetupAttachment(RootComponent);
	// 기본 큐브는 한 변 100cm, 중심 기준
	Mesh->SetWorldTransform(FTransform(Rotation, CenterCm, SizeCm / 100.0));
	Mesh->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, Mid);
	}
	Mesh->RegisterComponent();
}

void AMovePhysTestMap::Build()
{
	using namespace MovePhysUnits;

	// 1) raylib 샌드박스와 같은 블록들 (movephys 좌표의 상자 → Unreal 큐브)
	for (const game::MapBlock& B : Shared().blocks)
	{
		const movephys::Vec3 Center = (B.box.min + B.box.max) * 0.5;
		const movephys::Vec3 Size = B.box.max - B.box.min;
		const FVector SizeCm(Size.x * UnitToCm, Size.y * UnitToCm, Size.z * UnitToCm);
		AddBlock(ToUnreal(Center), SizeCm, FRotator::ZeroRotator, ToLinear(B.color), B.kind != game::BlockKind::Decor);
	}

	// 2) 집라인: 줄 방향으로 늘린 가는 큐브 (충돌 없음, 줄 타기는 엔진이 처리)
	for (const movephys::Zipline& Z : Shared().ziplines)
	{
		const FVector A = ToUnreal(Z.a);
		const FVector B = ToUnreal(Z.b);
		const FVector Dir = (B - A).GetSafeNormal();
		AddBlock((A + B) * 0.5, FVector((B - A).Size(), 4.0, 4.0), FRotationMatrix::MakeFromX(Dir).Rotator(),
		         FLinearColor(0.9f, 0.9f, 0.95f), false);
	}

	// 3) 경사로: 기울인 판. 낮은 쪽 끝의 윗면이 바닥 높이(0)에 오도록 놓는다
	const FLinearColor RampColors[] = {FLinearColor(0.2f, 0.7f, 0.3f), FLinearColor(0.6f, 0.75f, 0.2f),
	                                   FLinearColor(0.85f, 0.55f, 0.15f), FLinearColor(0.8f, 0.2f, 0.2f)};
	for (int32 i = 0; i < UE_ARRAY_COUNT(RampDegrees); ++i)
	{
		const double A = FMath::DegreesToRadians(RampDegrees[i]);
		const double HalfL = RampLengthU * 0.5;
		const double HalfT = RampThicknessU * 0.5;
		const movephys::Vec3 Center{200.0 + HalfL * FMath::Cos(A), RampAreaY + RampSpacingU * i,
		                            HalfL * FMath::Sin(A) - HalfT * FMath::Cos(A)};
		const FVector SizeCm(RampLengthU * UnitToCm, RampWidthU * UnitToCm, RampThicknessU * UnitToCm);
		// Unreal 의 양수 pitch = +X 쪽이 올라감
		AddBlock(ToUnreal(Center), SizeCm, FRotator(RampDegrees[i], 0.0, 0.0), RampColors[i], true);
	}
}

const game::TestMap& AMovePhysTestMap::Shared()
{
	static const game::TestMap Map = game::buildTestMap();
	return Map;
}

TArray<FMovePhysSpawnPoint> AMovePhysTestMap::GetSpawnPoints()
{
	using namespace MovePhysUnits;

	TArray<FMovePhysSpawnPoint> Out;
	for (const game::SpawnPoint& S : Shared().spawns)
	{
		Out.Add({FString(UTF8_TO_TCHAR(S.name.c_str())), ToUnreal(S.pos), -FMath::RadiansToDegrees(S.yaw)});
	}
	Out.Add({TEXT("Ramps 20/30/40/50 deg"), ToUnreal({0.0, RampAreaY + RampSpacingU * 1.5, 0.0}), 0.0});
	return Out;
}
