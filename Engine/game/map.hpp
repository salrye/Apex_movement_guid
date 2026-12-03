// 무브먼트 테스트용 맵. raylib 샌드박스와 Unreal 이 같은 정의를 쓴다.
//  - 가이드맵: 기술 하나씩 연습하는 레인 11개 (바닥 색 띠로 입력 순서를 표시)
//  - 테스트 구역: 엔진 기능(계단, 턱, 터널, 얇은 벽, 기둥)을 눈으로 확인하는 곳
#pragma once

#include <string>
#include <vector>

#include "moves.hpp"
#include "movephys/collision.hpp"

namespace game {

struct Rgba {
    unsigned char r, g, b, a;
};

enum class BlockKind { Floor, Solid, Decor };

struct MapBlock {
    movephys::AABB box;
    Rgba color;
    BlockKind kind = BlockKind::Solid;
};

struct SpawnPoint {
    std::string name;
    movephys::Vec3 pos;
    double yaw = 0.0;  // 라디안
    int guide = -1;    // 가이드맵이면 TestMap::guides 의 번호
};

/// 가이드맵 하나 = 목표 기술 하나를 연습하는 레인
struct GuideArea {
    Move target;
    std::string name;
    movephys::AABB region;  // 이 안에 있으면 "이 가이드맵에 있음" (높이는 넉넉하게)
};

/// 바닥 색 띠의 의미 (가이드맵 공통)
namespace strip {
inline constexpr Rgba kSprint{60, 200, 90, 255};    // 초록: 달리기 (Shift 한 번 + W)
inline constexpr Rgba kCrouch{240, 150, 40, 255};   // 주황: 웅크리기 / 슬라이드 (Ctrl)
inline constexpr Rgba kJump{230, 60, 60, 255};      // 빨강: 점프 (Space / 휠 다운)
inline constexpr Rgba kWall{200, 90, 220, 255};     // 보라: 벽에 닿기
inline constexpr Rgba kGoal{250, 210, 60, 255};     // 금색: 도착 지점
inline constexpr const char* kLegend = "Floor: green = sprint  orange = crouch/slide  red = jump  purple = wall  gold = goal";
}  // namespace strip

struct TestMap {
    std::vector<MapBlock> blocks;
    std::vector<SpawnPoint> spawns;   // 가이드맵이 먼저 (숫자 키 1~9·0 = 가이드맵 1~10, 나머지는 [ ])
    std::vector<GuideArea> guides;
    std::vector<movephys::Zipline> ziplines;  // 충돌 없음. 물리 월드에 함께 넘긴다

    /// 물리 계산에 들어가는 박스만 (장식 제외)
    std::vector<movephys::AABB> solids() const;
    /// pos(발 위치)가 들어 있는 가이드맵 번호, 없으면 -1
    int guideAt(const movephys::Vec3& pos) const;
    /// 바닥 박스 (그리기용)
    const MapBlock* floor() const;
};

TestMap buildTestMap();

}  // namespace game
