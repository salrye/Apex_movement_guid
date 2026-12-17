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

	// 형태만 보기 (bShapesOnly) 일 때의 회색: 바닥은 어둡게, 벽·턱·경사로는 밝게 해서 구분
	const FLinearColor FloorGray(0.35f, 0.35f, 0.35f);
	const FLinearColor SolidGray(0.6f, 0.6f, 0.6f);
	const FLinearColor LavaGray(0.08f, 0.08f, 0.08f);  // 용암(빠지면 안 되는 구역) 자리: 거의 검정
	const FLinearColor RopeYellow(1.0f, 0.8f, 0.05f);   // 집라인 줄: 회색 맵에서 잘 보이게 노랑
	const FLinearColor EndBlue(0.25f, 0.65f, 1.0f);     // 맵 맨 끝 (R 처음부터 / Enter 다음 맵)

	// 격자 재질(MI_BaseGrid_WUV) 의 텍스처 반복 크기 (cm). 엔진 기본값은 16 / 32
	constexpr float GridOverlaySizeCm = 100.0f;  // 진한 격자 선 무늬 (1m)
	constexpr float GridDiffuseSizeCm = 200.0f;  // 바탕 무늬 (기본값과 같은 2:1 비율)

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

	// 격자 재질: 엔진 내장 월드 좌표 격자 (블록을 늘려도 격자 간격이 일정해서 거리 감 잡기 좋음).
	// 에디터 전용 콘텐츠라 패키징 빌드에서는 없을 수 있다 → 없으면 BaseMaterial(단색)로 대체
	if (bShapesOnly && bGrid)
	{
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> Grid(
			TEXT("/Engine/EditorShellMaterials/WorldUVs/MI_BaseGrid_WUV.MI_BaseGrid_WUV"));
		GridMaterial = Grid.Object;
	}
}

void AMovePhysTestMap::AddBlock(const FVector& CenterCm, const FVector& SizeCm, const FRotator& Rotation,
                                const FLinearColor& Color, bool bCollision, bool bPlain)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(CubeMesh);
	Mesh->SetupAttachment(RootComponent);
	// 기본 큐브는 한 변 100cm, 중심 기준
	Mesh->SetWorldTransform(FTransform(Rotation, CenterCm, SizeCm / 100.0));
	Mesh->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Mesh->SetCastShadow(false);  // 맵 블록은 그림자를 드리우지 않음 (형태만 보기)
	if (GridMaterial && !(bPlain && BaseMaterial))
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(GridMaterial, this);
		Mid->SetVectorParameterValue(TEXT("BaseColor"), Color);
		// 격자 한 칸 크기 (cm, 월드 좌표 기준). 엔진 기본값은 Overlay 16 / Diffuse 32
		Mid->SetScalarParameterValue(TEXT("Overlay Texture Size"), GridOverlaySizeCm);
		Mid->SetScalarParameterValue(TEXT("Diffuse Texture Size"), GridDiffuseSizeCm);
		Mesh->SetMaterial(0, Mid);
	}
	else if (BaseMaterial)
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
		// 장식 블록 중 얇은 것 = 바닥 색 띠, 두꺼운 것 = 집라인 기둥 같은 실제 물체
		const bool bFlatDecor = B.kind == game::BlockKind::Decor && Size.z <= 3.0;
		const bool bLava = B.color.r == 110 && B.color.g == 25 && B.color.b == 25;  // map.cpp kLavaColor
		const bool bEnd = B.color.r == game::strip::kEnd.r && B.color.g == game::strip::kEnd.g && B.color.b == game::strip::kEnd.b;
		if (bShapesOnly && bFlatDecor && !bLava && !bEnd)
		{
			continue;  // 안내용 색 띠: 형태에는 영향 없음
		}
		const FVector SizeCm(Size.x * UnitToCm, Size.y * UnitToCm, Size.z * UnitToCm);
		const FLinearColor Color = !bShapesOnly                       ? ToLinear(B.color)
		                           : bLava                            ? LavaGray  // 착지하면 안 되는 곳은 남김
		                           : bEnd                             ? EndBlue
		                           : B.kind == game::BlockKind::Floor ? FloorGray
		                                                              : SolidGray;
		AddBlock(ToUnreal(Center), SizeCm, FRotator::ZeroRotator, Color, B.kind != game::BlockKind::Decor);
	}

	// 2) 집라인: 줄 방향으로 늘린 가는 큐브 (충돌 없음, 줄 타기는 엔진이 처리)
	for (const movephys::Zipline& Z : Shared().ziplines)
	{
		const FVector A = ToUnreal(Z.a);
		const FVector B = ToUnreal(Z.b);
		const FVector Dir = (B - A).GetSafeNormal();
		AddBlock((A + B) * 0.5, FVector((B - A).Size(), 6.0, 6.0), FRotationMatrix::MakeFromX(Dir).Rotator(),
		         bShapesOnly ? RopeYellow : FLinearColor(0.9f, 0.9f, 0.95f), false,
		         true);  // 격자 재질은 4~6cm 굵기에서 색이 거의 안 보인다 → 단색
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
		AddBlock(ToUnreal(Center), SizeCm, FRotator(RampDegrees[i], 0.0, 0.0), bShapesOnly ? SolidGray : RampColors[i], true);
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
