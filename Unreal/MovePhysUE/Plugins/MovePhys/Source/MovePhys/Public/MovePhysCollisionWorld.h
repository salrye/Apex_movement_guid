// movephys 의 충돌 질의(trace)를 Unreal 의 Sweep 으로 구현한다.
// 엔진이 Unreal 에 대해 아는 것은 이 클래스 하나뿐이다.
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "movephys/collision.hpp"

class UWorld;
class AActor;

class MOVEPHYS_API FMovePhysCollisionWorld final : public movephys::CollisionWorld
{
public:
	/// @param InIgnoredActor 자기 자신(플레이어)은 충돌 대상에서 뺀다
	FMovePhysCollisionWorld(UWorld* InWorld, const AActor* InIgnoredActor, ECollisionChannel InChannel = ECC_Pawn);

	virtual movephys::TraceResult trace(const movephys::Vec3& Start, const movephys::Vec3& End,
	                                    const movephys::Hull& Hull) const override;

private:
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<const AActor> IgnoredActor;
	ECollisionChannel Channel;
};
