// 무브먼트 테스트용 맵. raylib 샌드박스와 Unreal 이 같은 정의를 쓴다.
//  - 가이드맵: 기술 하나씩 연습하는 구간 8개 (레인 6개, 첫 레인에 슬라이드 3종을 이어 붙임. 바닥 색 띠로 입력 순서를 표시)
//  - 테스트 구역: 엔진 기능(계단, 턱, 터널, 얇은 벽, 기둥)을 눈으로 확인하는 곳
//  - 난이도별 코스 3개 (초급 / 중급 / 상급): 가이드맵 동쪽. 스폰 이름 "Course: Beginner" 등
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

/// 가이드맵 하나 = 목표 기술 하나를 연습하는 구간 (레인 전체, 또는 레인의 일부 구간)
struct GuideArea {
    Move target;
    std::string name;
    movephys::AABB region;  // 이 안에 있으면 "이 가이드맵에 있음" (높이는 넉넉하게)
};

/// 코스의 한 구간 = 그 구간에서 할 커맨드 (trainer 의 Combo::name 과 같은 이름)
struct CourseSection {
    movephys::AABB region;
    std::string combo;
};

/// 점 p 가 상자 b 안 (경계 포함)
inline bool inBox(const movephys::AABB& b, const movephys::Vec3& p) {
    return p.x >= b.min.x && p.x <= b.max.x && p.y >= b.min.y && p.y <= b.max.y && p.z >= b.min.z && p.z <= b.max.z;
}

/// 레인/코스의 끝 지점: 여기 서면 "처음부터 / 다음 무빙" 안내를 띄운다
struct LaneEnd {
    movephys::AABB box;        // 발 위치가 이 안에 있고 땅에 서 있으면 도착
    bool hasVia = false;       // true = 출발 뒤 via 를 먼저 지나야 도착으로 친다 (예: 벽에 닿고 튕겨 돌아오기)
    movephys::AABB via{};
    int quick = 0;             // 이 레인의 quickSpawns 번호 (다음 무빙 = quick + 1)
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
    std::vector<SpawnPoint> spawns;   // 가이드맵이 먼저, 그다음 코스, 테스트 구역 ([ / ] 로 전부 순환)
    /// 숫자 키 1~9 로 가는 출발점 (spawns 의 번호): 레인마다 첫 출발점, 그다음 코스 초급·중급·상급
    std::vector<int> quickSpawns;
    std::vector<GuideArea> guides;
    std::vector<movephys::Zipline> ziplines;  // 충돌 없음. 물리 월드에 함께 넘긴다
    std::vector<CourseSection> sections;      // 난이도별 코스의 구간
    std::vector<LaneEnd> ends;                // 레인·코스 끝 지점 (quickSpawns 순서)

    /// 물리 계산에 들어가는 박스만 (장식 제외)
    std::vector<movephys::AABB> solids() const;
    /// pos(발 위치)가 들어 있는 가이드맵 번호, 없으면 -1
    int guideAt(const movephys::Vec3& pos) const;
    /// pos 가 들어 있는 코스 구간, 없으면 nullptr
    const CourseSection* sectionAt(const movephys::Vec3& pos) const;
    /// 바닥 박스 (그리기용)
    const MapBlock* floor() const;
};

TestMap buildTestMap();

// 중급 코스의 "논 슬라이딩 벽 점프" 턱 (테스트에서 높이 확인용). 코스 출발점 기준
inline constexpr double kIntermediateLedgeX = 700.0;   // cx 시작
inline constexpr double kIntermediateLedgeY = 150.0;   // 레인 오른쪽 끝에서 떨어진 거리 (오른쪽 벽 안쪽 면은 40)
inline constexpr double kIntermediateLedgeZ = 90.0;    // 높이: 그냥 점프 + 웅크리기(최대 약 84u)로는 못 오른다

}  // namespace game
