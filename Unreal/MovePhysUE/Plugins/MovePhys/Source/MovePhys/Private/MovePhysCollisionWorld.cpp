#include "MovePhysCollisionWorld.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "MovePhysUnits.h"

namespace
{
	/// 표면에서 띄워 멈추는 간격(cm). Unreal 물리의 정밀도에 맞춰 엔진 기본값(0.01u)보다 넉넉하게 둔다.
	constexpr double SkinCm = 0.1;
	/// 시작 위치가 이 깊이(cm) 이하로만 겹쳐 있으면 밀어내고 다시 검사한다 (표면에 살짝 닿은 경우)
	constexpr double MaxDepenetrationCm = 2.0;
}

FMovePhysCollisionWorld::FMovePhysCollisionWorld(UWorld* InWorld, const AActor* InIgnoredActor, ECollisionChannel InChannel)
	: World(InWorld), IgnoredActor(InIgnoredActor), Channel(InChannel)
{
}

movephys::TraceResult FMovePhysCollisionWorld::trace(const movephys::Vec3& Start, const movephys::Vec3& End,
                                                     const movephys::Hull& Hull) const
{
	using namespace MovePhysUnits;

	movephys::TraceResult Result;
	Result.endPos = End;

	UWorld* W = World.Get();
	if (!W)
	{
		return Result;
	}

	// movephys 의 위치는 "발 중앙", Unreal 박스 Sweep 은 "박스 중심" 기준
	const FVector HalfExtent(Hull.halfWidth * UnitToCm, Hull.halfWidth * UnitToCm, Hull.height * 0.5 * UnitToCm);
	const FVector CenterOffset(0.0, 0.0, HalfExtent.Z);
	FVector S = ToUnreal(Start) + CenterOffset;
	const FVector E = ToUnreal(End) + CenterOffset;

	const FCollisionShape Shape = FCollisionShape::MakeBox(HalfExtent);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MovePhysTrace), /*bTraceComplex*/ false, IgnoredActor.Get());

	auto MarkStartSolid = [&]()
	{
		Result.hit = true;
		Result.startSolid = true;
		Result.fraction = 0.0;
		Result.endPos = Start;
	};

	// 제자리 검사: "이 위치에 박스를 놓을 수 있나"
	if (S.Equals(E, 1e-6))
	{
		if (W->OverlapBlockingTestByChannel(S, FQuat::Identity, Channel, Shape, Params))
		{
			MarkStartSolid();
		}
		return Result;
	}

	FHitResult Hit;
	bool bHit = W->SweepSingleByChannel(Hit, S, E, FQuat::Identity, Channel, Shape, Params);

	// 표면에 살짝 겹친 상태에서 시작했다면 법선 방향으로 밀어내고 한 번 더 검사한다
	if (bHit && Hit.bStartPenetrating)
	{
		if (Hit.PenetrationDepth > MaxDepenetrationCm)
		{
			MarkStartSolid();
			return Result;
		}
		S += Hit.Normal * (Hit.PenetrationDepth + SkinCm);
		bHit = W->SweepSingleByChannel(Hit, S, E, FQuat::Identity, Channel, Shape, Params);
		if (bHit && Hit.bStartPenetrating)
		{
			MarkStartSolid();
			return Result;
		}
	}

	if (!bHit)
	{
		Result.endPos = FromUnreal(E - CenterOffset);
		return Result;
	}

	// 표면에서 SkinCm 만큼 앞에서 멈춘다
	const double Distance = (E - S).Size();
	const double Time = FMath::Max(0.0, static_cast<double>(Hit.Time) - SkinCm / Distance);
	Result.hit = true;
	Result.fraction = Time;
	Result.endPos = FromUnreal(S + (E - S) * Time - CenterOffset);
	Result.normal = DirFromUnreal(Hit.Normal.GetSafeNormal());
	return Result;
}
