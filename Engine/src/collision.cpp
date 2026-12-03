#include "movephys/collision.hpp"

#include <algorithm>
#include <limits>

namespace movephys {

AABB playerBox(const Vec3& feet, double halfWidth, double height) {
    return {{feet.x - halfWidth, feet.y - halfWidth, feet.z},
            {feet.x + halfWidth, feet.y + halfWidth, feet.z + height}};
}

bool overlapsAny(Solids solids, const AABB& box) {
    return std::any_of(solids.begin(), solids.end(), [&](const AABB& s) { return s.overlaps(box); });
}

bool moveAxis(Solids solids, Vec3& feet, int axis, double delta, double halfWidth, double height) {
    if (delta == 0.0) return false;
    feet[axis] += delta;

    const AABB box = playerBox(feet, halfWidth, height);
    // 발 위치에서 박스 앞(+)/뒤(-) 면까지의 거리
    const double extentPos = axis == 2 ? height : halfWidth;
    const double extentNeg = axis == 2 ? 0.0 : halfWidth;

    bool hit = false;
    double limit = delta > 0 ? std::numeric_limits<double>::infinity()
                             : -std::numeric_limits<double>::infinity();
    for (const AABB& s : solids) {
        if (!s.overlaps(box)) continue;
        hit = true;
        limit = delta > 0 ? std::min(limit, s.min[axis]) : std::max(limit, s.max[axis]);
    }
    if (hit) feet[axis] = delta > 0 ? limit - extentPos : limit + extentNeg;
    return hit;
}

std::optional<double> findGround(Solids solids, const Vec3& feet, double halfWidth, double depth) {
    const AABB probe{{feet.x - halfWidth, feet.y - halfWidth, feet.z - depth},
                     {feet.x + halfWidth, feet.y + halfWidth, feet.z}};
    std::optional<double> top;
    for (const AABB& s : solids) {
        // 윗면이 발보다 높은 박스는 바닥이 아니라 벽/몸에 걸친 물체이므로 제외
        if (s.overlaps(probe) && s.max.z <= feet.z) top = std::max(top.value_or(s.max.z), s.max.z);
    }
    return top;
}

}  // namespace movephys
