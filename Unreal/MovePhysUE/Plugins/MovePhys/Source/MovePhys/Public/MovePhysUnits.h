// movephys(엔진) ↔ Unreal 좌표 변환
//
// - 길이: movephys u(약 1인치) → Unreal cm 는 x2.54
// - 축:   둘 다 z 가 위쪽. 단, movephys 는 오른손 좌표(+y = 왼쪽), Unreal 은 왼손 좌표(+Y = 오른쪽)
//         → y 부호를 뒤집는다. 그에 맞춰 yaw 부호도 뒤집는다.
#pragma once

#include "CoreMinimal.h"
#include "movephys/vec3.hpp"

namespace MovePhysUnits
{
	inline constexpr double UnitToCm = 2.54;

	inline FVector ToUnreal(const movephys::Vec3& V) { return FVector(V.x * UnitToCm, -V.y * UnitToCm, V.z * UnitToCm); }
	inline movephys::Vec3 FromUnreal(const FVector& V) { return {V.X / UnitToCm, -V.Y / UnitToCm, V.Z / UnitToCm}; }

	/// 방향(법선 등): 크기 변환 없이 축만 맞춘다
	inline FVector DirToUnreal(const movephys::Vec3& V) { return FVector(V.x, -V.y, V.z); }
	inline movephys::Vec3 DirFromUnreal(const FVector& V) { return {V.X, -V.Y, V.Z}; }

	/// Unreal yaw(도) → movephys yaw(라디안)
	inline double YawFromUnreal(double YawDeg) { return -FMath::DegreesToRadians(YawDeg); }
}
