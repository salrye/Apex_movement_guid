// 테스트 맵: raylib 샌드박스와 같은 구역(Engine/game/map.cpp) + Unreal 에서만 가능한 경사로 구역.
// 에셋 없이 엔진 기본 큐브(/Engine/BasicShapes/Cube)를 늘리고 회전시켜 만든다.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "MovePhysTestMap.generated.h"

class UStaticMesh;
class UMaterialInterface;

namespace game { struct TestMap; }

struct FMovePhysSpawnPoint
{
	FString Name;
	FVector Feet;   // Unreal cm
	double YawDeg;  // Unreal yaw
};

UCLASS()
class MOVEPHYSUE_API AMovePhysTestMap : public AActor
{
	GENERATED_BODY()

public:
	AMovePhysTestMap();

	/// true 면 색을 모두 빼고 형태만 보여 준다: 바닥 색 띠(장식 블록)와 HUD 의 색 띠 범례를 숨기고 블록은 회색 두 톤.
	/// false 로 바꾸면 raylib 샌드박스와 같은 색으로 돌아간다.
	static constexpr bool bShapesOnly = true;
	/// 형태만 보기에서 회색 위에 월드 좌표 격자를 입힌다 (false 면 단색 회색)
	static constexpr bool bGrid = true;

	/// 맵 블록을 배치한다 (게임 모드가 플레이 시작 전에 호출)
	void Build();

	/// 숫자 키 1, 2, 3 ... 에 대응하는 시작 위치 (가이드맵이 먼저, 1~9·0 = 가이드맵 1~10)
	static TArray<FMovePhysSpawnPoint> GetSpawnPoints();

	/// 공유 맵 정의 (Engine/game/map.cpp). 가이드맵 영역·목표 무빙 조회용
	static const game::TestMap& Shared();

private:
	void AddBlock(const FVector& CenterCm, const FVector& SizeCm, const FRotator& Rotation, const FLinearColor& Color,
	              bool bCollision, bool bPlain = false);  // bPlain = 격자 없이 단색 (집라인 줄처럼 가는 물체)

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GridMaterial;
};
