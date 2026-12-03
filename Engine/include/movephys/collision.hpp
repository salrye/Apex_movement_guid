// 충돌 인터페이스.
//
// 엔진이 월드에 묻는 질문은 단 하나다:
//   "이 크기의 박스를 start → end 로 밀면 어디서 막히고, 막힌 면은 어느 방향을 보나?"
// Quake/Source 의 trace, Unreal 의 Sweep(SweepSingleByChannel)과 같은 개념이다.
// 다른 엔진에 붙일 때는 CollisionWorld::trace 하나만 구현하면 된다.
#pragma once

#include <vector>

#include "movephys/vec3.hpp"

namespace movephys {

/// 플레이어 충돌 박스 크기. 위치(발 중앙) 기준으로 x, y 는 ±halfWidth, z 는 0 ~ height.
struct Hull {
    double halfWidth = 16.0;
    double height = 72.0;
};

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

AABB playerBox(const Vec3& feet, const Hull& hull);

/// trace 결과 (Quake 의 trace_t, Unreal 의 FHitResult 에 해당)
struct TraceResult {
    double fraction = 1.0;    // 0..1: start→end 중 막히기 전까지 이동한 비율
    Vec3 endPos;              // 실제로 도달한 위치 (막혔다면 표면 바로 앞)
    Vec3 normal;              // 부딪힌 면의 바깥쪽 법선 (hit 일 때만 의미 있음)
    bool hit = false;
    bool startSolid = false;  // 시작 위치가 이미 벽 속에 있음
};

/// 표면에서 띄워 두는 간격(u). 부동소수 오차로 벽 속에 박히는 것을 막는다.
inline constexpr double kCollisionSkin = 0.01;

/// 집라인: 양 끝점(a, b)을 잇는 줄. 기울기가 가파르면(|방향.z| >= verticalZiplineMinZ) 수직 집라인으로 탄다.
struct Zipline {
    Vec3 a;
    Vec3 b;
};

class CollisionWorld {
public:
    virtual ~CollisionWorld() = default;

    /// hull 박스를 start 에서 end 로 밀어 본다. start == end 이면 "그 자리에 놓을 수 있나" 검사가 된다.
    virtual TraceResult trace(const Vec3& start, const Vec3& end, const Hull& hull) const = 0;

    /// 월드에 설치된 집라인 (기본: 없음)
    virtual const std::vector<Zipline>& ziplines() const {
        static const std::vector<Zipline> none;
        return none;
    }

    /// 이 위치에 박스를 놓을 수 있는가 (벽 속이 아닌가)
    bool isFree(const Vec3& feet, const Hull& hull) const { return !trace(feet, feet, hull).startSolid; }
};

/// 축 정렬 상자들로 이루어진 월드. 테스트와 raylib 샌드박스에서 쓴다.
class BoxWorld final : public CollisionWorld {
public:
    BoxWorld() = default;
    explicit BoxWorld(std::vector<AABB> solids, std::vector<Zipline> lines = {})
        : solids_(std::move(solids)), ziplines_(std::move(lines)) {}

    TraceResult trace(const Vec3& start, const Vec3& end, const Hull& hull) const override;
    const std::vector<Zipline>& ziplines() const override { return ziplines_; }

    const std::vector<AABB>& solids() const { return solids_; }

private:
    std::vector<AABB> solids_;
    std::vector<Zipline> ziplines_;
};

}  // namespace movephys
