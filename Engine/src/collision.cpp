#include "movephys/collision.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace movephys {

AABB playerBox(const Vec3& feet, const Hull& hull) {
    return {{feet.x - hull.halfWidth, feet.y - hull.halfWidth, feet.z},
            {feet.x + hull.halfWidth, feet.y + hull.halfWidth, feet.z + hull.height}};
}

TraceResult BoxWorld::trace(const Vec3& start, const Vec3& end, const Hull& hull) const {
    constexpr double kInf = std::numeric_limits<double>::infinity();
    const Vec3 delta = end - start;

    double bestEnter = kInf;  // 가장 먼저 부딪히는 시점 (0..1)
    int bestAxis = -1;
    double bestSign = 0.0;

    for (const AABB& s : solids_) {
        // 민코프스키 합: 상자를 플레이어 크기만큼 키우면 플레이어를 점(발 중앙)으로 다룰 수 있다.
        const Vec3 lo{s.min.x - hull.halfWidth, s.min.y - hull.halfWidth, s.min.z - hull.height};
        const Vec3 hi{s.max.x + hull.halfWidth, s.max.y + hull.halfWidth, s.max.z};

        // 시작점이 이미 안쪽 → 벽 속
        bool inside = true;
        for (int a = 0; a < 3; ++a) inside = inside && start[a] > lo[a] && start[a] < hi[a];
        if (inside) {
            TraceResult r;
            r.hit = true;
            r.startSolid = true;
            r.fraction = 0.0;
            r.endPos = start;
            return r;
        }

        // 선분 vs 상자 (slab 방식): 세 축 모두 안쪽에 들어오는 구간 [tEnter, tExit] 을 구한다
        double tEnter = -kInf;
        double tExit = kInf;
        int enterAxis = -1;
        bool miss = false;
        for (int a = 0; a < 3 && !miss; ++a) {
            if (std::abs(delta[a]) < 1e-12) {
                // 이 축으로는 움직이지 않음: 처음부터 범위 밖(경계 포함)이면 절대 안 부딪힌다
                miss = start[a] <= lo[a] || start[a] >= hi[a];
                continue;
            }
            const double t1 = (lo[a] - start[a]) / delta[a];
            const double t2 = (hi[a] - start[a]) / delta[a];
            const double tNear = std::min(t1, t2);
            const double tFar = std::max(t1, t2);
            if (tNear > tEnter) {
                tEnter = tNear;
                enterAxis = a;
            }
            tExit = std::min(tExit, tFar);
        }
        if (miss || enterAxis < 0 || tEnter >= tExit || tEnter >= 1.0 || tExit <= 0.0) continue;

        const double t = std::max(tEnter, 0.0);  // 경계에 붙어 있다가 안쪽으로 움직이면 즉시 충돌
        if (t < bestEnter) {
            bestEnter = t;
            bestAxis = enterAxis;
            bestSign = delta[enterAxis] > 0 ? -1.0 : 1.0;  // 들어간 면의 바깥 방향
        }
    }

    TraceResult r;
    if (bestAxis < 0) {
        r.endPos = end;
        return r;
    }
    // 표면에서 kCollisionSkin 만큼 앞에서 멈춘다
    const double backOff = kCollisionSkin / std::abs(delta[bestAxis]);
    r.hit = true;
    r.fraction = std::max(0.0, bestEnter - backOff);
    r.endPos = start + delta * r.fraction;
    r.normal[bestAxis] = bestSign;
    return r;
}

}  // namespace movephys
