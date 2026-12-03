// AABB(축 정렬 박스) 충돌. 월드는 움직이지 않는 박스들의 목록이다.
// 방식: 축 분리 이동 (x → y → z 순서로 한 축씩 움직이고, 겹치면 표면까지 밀어낸다).
// 단순하고 안정적이지만 경사로/계단 오르기는 아직 지원하지 않는다.
#pragma once

#include <optional>
#include <span>

#include "movephys/vec3.hpp"

namespace movephys {

struct AABB {
    Vec3 min;
    Vec3 max;

    static AABB fromSize(double x, double y, double z, double sx, double sy, double sz) {
        return {{x, y, z}, {x + sx, y + sy, z + sz}};
    }

    /// 경계가 맞닿기만 한 경우는 겹침이 아니다(엄격한 부등호).
    bool overlaps(const AABB& o) const {
        return min.x < o.max.x && max.x > o.min.x &&
               min.y < o.max.y && max.y > o.min.y &&
               min.z < o.max.z && max.z > o.min.z;
    }
};

using Solids = std::span<const AABB>;

/// 플레이어 위치는 "발 중앙" 기준이다.
AABB playerBox(const Vec3& feet, double halfWidth, double height);

bool overlapsAny(Solids solids, const AABB& box);

/// 한 축(0=x,1=y,2=z)으로 delta 만큼 이동하고, 겹치면 가장 가까운 표면으로 되돌린다.
/// @return 무언가에 부딪혔으면 true
bool moveAxis(Solids solids, Vec3& feet, int axis, double delta, double halfWidth, double height);

/// 발 바로 아래 depth 이내에 바닥이 있으면 그 바닥 윗면의 높이를 돌려준다.
std::optional<double> findGround(Solids solids, const Vec3& feet, double halfWidth, double depth = 0.25);

}  // namespace movephys
