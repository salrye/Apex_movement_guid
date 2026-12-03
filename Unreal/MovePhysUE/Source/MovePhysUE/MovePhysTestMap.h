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

	/// 맵 블록을 배치한다 (게임 모드가 플레이 시작 전에 호출)
	void Build();

	/// 숫자 키 1, 2, 3 ... 에 대응하는 시작 위치 (가이드맵이 먼저, 1~9·0 = 가이드맵 1~10)
	static TArray<FMovePhysSpawnPoint> GetSpawnPoints();

	/// 공유 맵 정의 (Engine/game/map.cpp). 가이드맵 영역·목표 무빙 조회용
	static const game::TestMap& Shared();

private:
	void AddBlock(const FVector& CenterCm, const FVector& SizeCm, const FRotator& Rotation, const FLinearColor& Color,
	              bool bCollision);

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;
};
