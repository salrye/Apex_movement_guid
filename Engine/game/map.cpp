#include "map.hpp"

#include <cmath>
#include <numbers>

namespace game {

using movephys::AABB;
using movephys::Vec3;

std::vector<AABB> TestMap::solids() const {
    std::vector<AABB> out;
    for (const MapBlock& b : blocks) {
        if (b.kind != BlockKind::Decor) out.push_back(b.box);
    }
    return out;
}

int TestMap::guideAt(const Vec3& pos) const {
    for (std::size_t i = 0; i < guides.size(); ++i) {
        const AABB& r = guides[i].region;
        if (pos.x >= r.min.x && pos.x <= r.max.x && pos.y >= r.min.y && pos.y <= r.max.y && pos.z >= r.min.z &&
            pos.z <= r.max.z) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const CourseSection* TestMap::sectionAt(const Vec3& pos) const {
    for (const CourseSection& s : sections) {
        const AABB& r = s.region;
        if (pos.x >= r.min.x && pos.x <= r.max.x && pos.y >= r.min.y && pos.y <= r.max.y && pos.z >= r.min.z && pos.z <= r.max.z) {
            return &s;
        }
    }
    return nullptr;
}

const MapBlock* TestMap::floor() const {
    for (const MapBlock& b : blocks) {
        if (b.kind == BlockKind::Floor) return &b;
    }
    return nullptr;
}

namespace {

constexpr double kHalf = 4096.0;     // 테스트 구역: x, y 모두 -4096 ~ 4096
constexpr double kEastX = 10240.0;   // 가이드맵 구역: 테스트 구역 동쪽 벽(x=4096) 너머 ~ x=10240
constexpr double kGuideX0 = kHalf + 64.0;
constexpr double kLaneStartX = kGuideX0 + 140.0;  // 레인 출발점 (lx = 0)
constexpr double kLaneWidth = 600.0;
constexpr double kLanePitch = 640.0;  // 레인 + 칸막이 간격
constexpr double kLaneY0 = -3600.0;  // 레인 6개: y -3600 ~ 200
constexpr int kLaneCount = 6;
constexpr double kDividerHeight = 420.0;  // 수직 집라인 턱(280) 위에서 점프해도 못 넘는 높이
constexpr double kStripHeight = 2.0;  // 바닥 색 띠 두께 (충돌 없음)
constexpr double kCeilingZ = 56.0;    // 터널 천장: 선 키(72)는 못 들어가고 웅크린 키(48)는 통과
constexpr Rgba kWallColor{70, 75, 90, 255};
constexpr Rgba kLaneWallColor{85, 90, 110, 255};
constexpr Rgba kObstacleColor{150, 100, 200, 255};
constexpr Rgba kLavaColor{110, 25, 25, 255};
constexpr Rgba kRopePoleColor{200, 200, 210, 255};

// 난이도별 코스: 가이드맵 구역 동쪽 벽(x=kEastX) 너머. 레인 3개 (초급 / 중급 / 상급), 모두 +x 방향
constexpr double kCourseStartX = kEastX + 64.0 + 140.0;  // 코스 출발점 (cx = 0)
constexpr double kCourseLen = 7600.0;
constexpr double kCourseEastX = kCourseStartX + kCourseLen;
constexpr double kCourseWidth = 1400.0;
constexpr double kCoursePitch = 1500.0;
constexpr double kCourseY0 = -2250.0;  // 레인 3개: y -2250 ~ 2150
constexpr int kCourseCount = 3;
constexpr double kCourseWallHeight = 420.0;

}  // namespace

TestMap buildTestMap() {
    TestMap m;
    auto solid = [&](AABB box, Rgba c) { m.blocks.push_back({box, c, BlockKind::Solid}); };
    auto decor = [&](AABB box, Rgba c) { m.blocks.push_back({box, c, BlockKind::Decor}); };

    // 바닥 (윗면 z=0): 테스트 구역 + 가이드맵 구역
    m.blocks.push_back({AABB::fromSize(-kHalf, -kHalf, -64, kCourseEastX + kHalf, 2 * kHalf, 64), {40, 44, 52, 255}, BlockKind::Floor});

    // 외곽 벽 (남·북은 가이드맵 구역까지 이어진다)
    solid(AABB::fromSize(-kHalf - 64, -kHalf - 64, 0, kCourseEastX + kHalf + 128, 64, 512), kWallColor);
    solid(AABB::fromSize(-kHalf - 64, kHalf, 0, kCourseEastX + kHalf + 128, 64, 512), kWallColor);
    solid(AABB::fromSize(-kHalf - 64, -kHalf, 0, 64, 2 * kHalf, 512), kWallColor);
    solid(AABB::fromSize(kHalf, -kHalf, 0, 64, 2 * kHalf, 512), kWallColor);   // 테스트 구역 | 가이드맵 구역
    solid(AABB::fromSize(kEastX, -kHalf, 0, 64, 2 * kHalf, 512), kWallColor);       // 가이드맵 구역 | 코스 구역
    solid(AABB::fromSize(kCourseEastX, -kHalf, 0, 64, 2 * kHalf, 512), kWallColor);

    // =======================================================================
    // 가이드맵: 레인 6개, 가이드 8개 (레인 0 에 3개를 이어 붙임). 모두 +x 방향으로 달린다. 바닥 색 띠 = 그 자리에서 할 입력
    // =======================================================================
    struct Lane {
        double yLo, yHi;
    };
    auto lane = [](int i) {
        const double lo = kLaneY0 + kLanePitch * i;
        return Lane{lo, lo + kLaneWidth};
    };
    // 레인 사이 칸막이 벽
    for (int i = 0; i <= kLaneCount; ++i) {
        const double y = kLaneY0 + kLanePitch * i - 36.0;
        solid(AABB::fromSize(kGuideX0, y, 0, kEastX - kGuideX0, 32, kDividerHeight), kLaneWallColor);
    }
    // lx = 출발점 기준 x 거리. 레인 폭 전체(가장자리 40u 제외)에 띠를 깐다
    auto strip = [&](int i, double lx0, double lx1, Rgba c) {
        const Lane l = lane(i);
        decor(AABB{{kLaneStartX + lx0, l.yLo + 40, 0}, {kLaneStartX + lx1, l.yHi - 40, kStripHeight}}, c);
    };
    auto block = [&](int i, double lx0, double lx1, double yOff0, double yOff1, double z0, double z1, Rgba c) {
        const Lane l = lane(i);
        solid(AABB{{kLaneStartX + lx0, l.yLo + yOff0, z0}, {kLaneStartX + lx1, l.yLo + yOff1, z1}}, c);
    };
    // 가이드맵 하나 = 레인 i 의 lx [origin, regionEnd) 구간. 출발점(스폰)은 구간 시작 바로 앞.
    // 한 레인에 구간을 여러 개 이어 붙이면, 달리는 위치에 따라 HUD 의 목표 무빙이 바뀐다 (guideAt)
    auto addGuide = [&](int i, Move target, const char* name, double origin = 0.0, double regionEnd = -1.0) {
        const Lane l = lane(i);
        const double x0 = origin == 0.0 ? kGuideX0 : kLaneStartX + origin - 140.0;
        const double x1 = regionEnd < 0.0 ? kEastX : kLaneStartX + regionEnd - 140.0;
        m.guides.push_back({target, name, AABB{{x0, l.yLo, -100}, {x1, l.yHi, 2000}}});
        m.spawns.push_back({std::string("Guide: ") + name, {kLaneStartX + origin - 60, (l.yLo + l.yHi) * 0.5, 0}, 0.0,
                            static_cast<int>(m.guides.size()) - 1});
        if (origin == 0.0) m.quickSpawns.push_back(static_cast<int>(m.spawns.size()) - 1);  // 레인 첫 출발점 = 숫자 키
    };

    // 레인 0: 슬라이드 → 슬라이드 점프 → 점프 슬라이드 를 한 레인에 이어 붙였다.
    // 구간마다 출발점이 있고 (숫자 키 1 = 레인 처음, 구간 출발점은 [ / ]), 구간 안 좌표(lx)는 구간 출발점 기준이다
    constexpr double kSecSlideJump = 1700.0;  // 슬라이드 구간(0~1500) 다음
    constexpr double kSecJumpSlide = 3300.0;  // 슬라이드 점프 구간(1700~3100) 다음

    // [1] 슬라이드: 달려서 → 웅크리면 슬라이드 → 낮은 터널(천장 56u)을 미끄러져 통과
    strip(0, 0, 700, strip::kSprint);
    strip(0, 700, 1000, strip::kCrouch);
    block(0, 1000, 1300, 0, kLaneWidth, kCeilingZ, 140, kObstacleColor);
    strip(0, 1000, 1300, strip::kCrouch);
    strip(0, 1300, 1500, strip::kGoal);
    addGuide(0, Move::Slide, "Slide", 0.0, kSecSlideJump);

    // [2] 슬라이드 점프: 주황 띠에서 슬라이드 → 바로 빨간 띠에서 점프 → 허들(40u)과 용암 띠를 넘어 금색에 착지.
    //     슬라이드는 마찰로 금방 느려지므로 슬라이드 시작 직후에 점프해야 멀리 간다
    {
        constexpr double o = kSecSlideJump;
        strip(0, o + 0, o + 700, strip::kSprint);
        strip(0, o + 700, o + 800, strip::kCrouch);
        strip(0, o + 800, o + 880, strip::kJump);
        block(0, o + 950, o + 990, 0, kLaneWidth, 0, 40, kObstacleColor);
        strip(0, o + 990, o + 1080, kLavaColor);
        strip(0, o + 1080, o + 1400, strip::kGoal);
        addGuide(0, Move::SlideJump, "Slide Jump", o, kSecJumpSlide);
    }

    // [3] 점프 슬라이드: 빨간 띠에서 점프 → 공중에서 Ctrl → 주황 띠에 웅크린 채 착지 → 터널로 미끄러진다
    {
        constexpr double o = kSecJumpSlide;
        strip(0, o + 0, o + 700, strip::kSprint);
        strip(0, o + 700, o + 800, strip::kJump);
        strip(0, o + 950, o + 1100, strip::kCrouch);
        block(0, o + 1100, o + 1600, 0, kLaneWidth, kCeilingZ, 140, kObstacleColor);
        strip(0, o + 1100, o + 1600, strip::kCrouch);
        strip(0, o + 1600, o + 1800, strip::kGoal);
        addGuide(0, Move::JumpSlide, "Jump Slide", o);
    }

    // [4] 에어 스트레이프: 정면 가운데가 벽으로 막혀 있고 왼쪽·오른쪽 틈(각 220u)으로 빠져나갈 수 있다.
    //     점프 후 W 를 떼고 A + 마우스 왼쪽 (또는 D + 마우스 오른쪽) 으로 공중에서 휘어 그쪽 금색 띠에 착지
    strip(1, 0, 500, strip::kSprint);
    strip(1, 500, 600, strip::kJump);
    block(1, 750, 790, 220, 380, 0, kDividerHeight, kObstacleColor);
    {
        const Lane l = lane(1);
        decor(AABB{{kLaneStartX + 900, l.yLo + 380, 0}, {kLaneStartX + 1150, l.yHi - 20, kStripHeight}}, strip::kGoal);  // 왼쪽
        decor(AABB{{kLaneStartX + 900, l.yLo + 20, 0}, {kLaneStartX + 1150, l.yLo + 220, kStripHeight}}, strip::kGoal);  // 오른쪽
    }
    addGuide(1, Move::AirStrafe, "Air Strafe");

    // [5] 버니합: 슬라이드 점프 후, 빨간 띠마다 착지 순간 점프 (휠 다운 연타)
    strip(2, 0, 500, strip::kSprint);
    strip(2, 500, 700, strip::kCrouch);
    for (int k = 0; k < 10; ++k) strip(2, 950 + 300.0 * k, 1010 + 300.0 * k, strip::kJump);
    strip(2, 3800, 4000, strip::kGoal);
    addGuide(2, Move::BunnyHop, "Bunny Hop");

    // [6] 월 바운스: 슬라이드 점프로 벽에 붙고(보라 띠 위 공중), 벽에 닿은 상태에서 점프 → 뒤로 튕겨 금색 띠에 착지
    strip(3, 0, 600, strip::kSprint);
    strip(3, 600, 700, strip::kCrouch);
    strip(3, 700, 800, strip::kGoal);
    strip(3, 800, 880, strip::kJump);
    strip(3, 900, 1000, strip::kWall);
    block(3, 1000, 1060, 0, kLaneWidth, 0, kDividerHeight, strip::kWall);
    addGuide(3, Move::WallBounce, "Wall Bounce");

    // 줄과 양 끝 기둥 (기둥은 장식: 충돌 없음)
    auto rope = [&](Vec3 a, Vec3 b) {
        m.ziplines.push_back({a, b});
        // 수직 줄은 기둥이 줄을 통째로 감싸서 줄 색이 안 보인다 → 기둥 없음 (줄이 바닥부터 서 있다)
        if (std::abs(a.x - b.x) < 1.0 && std::abs(a.y - b.y) < 1.0) return;
        for (const Vec3& e : {a, b}) decor(AABB{{e.x - 3, e.y - 3, 0}, {e.x + 3, e.y + 3, e.z + 6}}, kRopePoleColor);
    };

    // [7] 수직 집라인: 보라 띠(줄 아래)에서 E → 위로 올라가 높이 280 턱 위 금색 띠에 내린다 (턱 쪽을 보고 있기)
    {
        const Lane l = lane(4);
        const double cy = (l.yLo + l.yHi) * 0.5;
        strip(4, 0, 500, strip::kSprint);
        strip(4, 500, 600, strip::kWall);
        block(4, 600, 1200, 0, kLaneWidth, 0, 280, kObstacleColor);
        decor(AABB{{kLaneStartX + 700, l.yLo + 40, 280}, {kLaneStartX + 1000, l.yHi - 40, 280 + kStripHeight}}, strip::kGoal);
        rope({kLaneStartX + 560, cy, 10}, {kLaneStartX + 560, cy, 390});
        addGuide(4, Move::VerticalZip, "Vertical Zipline");
    }

    // [8] 슈퍼 점프: 줄 바로 앞에 높이 200 발판. 잡자마자(0.1초 안) 점프해야 발판 위에 올라간다
    {
        const Lane l = lane(5);
        const double cy = (l.yLo + l.yHi) * 0.5;
        strip(5, 0, 1100, strip::kSprint);
        strip(5, 1150, 1230, strip::kJump);
        rope({kLaneStartX + 1300, cy, 170}, {kLaneStartX + 1600, cy, 170});
        block(5, 1650, 2100, 0, kLaneWidth, 0, 200, kObstacleColor);
        decor(AABB{{kLaneStartX + 1700, l.yLo + 40, 200}, {kLaneStartX + 2050, l.yHi - 40, 200 + kStripHeight}}, strip::kGoal);
        addGuide(5, Move::ZipSuperJump, "Zipline Superjump");
    }

    // 레인 끝 지점 (금색 띠). 레인 i 의 숫자 키 = quickSpawns[i]
    auto laneEnd = [&](int i, double lx0, double lx1, double yOff0, double yOff1, double z) {
        const Lane l = lane(i);
        LaneEnd e;
        e.box = AABB{{kLaneStartX + lx0, l.yLo + yOff0, z - 10}, {kLaneStartX + lx1, l.yLo + yOff1, z + 30}};
        e.quick = i;
        m.ends.push_back(e);
    };
    laneEnd(0, kSecJumpSlide + 1600, kSecJumpSlide + 1800, 40, kLaneWidth - 40, 0);
    laneEnd(1, 900, 1150, 380, kLaneWidth - 20, 0);  // 에어 스트레이프 왼쪽
    laneEnd(1, 900, 1150, 20, 220, 0);               // 오른쪽
    laneEnd(2, 3800, 4000, 40, kLaneWidth - 40, 0);
    laneEnd(3, 700, 800, 40, kLaneWidth - 40, 0);    // 월 바운스: 벽(보라 띠)까지 갔다가 튕겨 돌아와야 도착
    m.ends.back().hasVia = true;
    m.ends.back().via = AABB{{kLaneStartX + 880, lane(3).yLo, -10}, {kLaneStartX + 1000, lane(3).yHi, 2000}};
    laneEnd(4, 700, 1000, 40, kLaneWidth - 40, 280);
    laneEnd(5, 1700, 2050, 40, kLaneWidth - 40, 200);

    // =======================================================================
    // 난이도별 코스 (초급 / 중급 / 상급). 참고 강의의 챕터 구성만 따르고 지형은 상자로 단순화했다.
    // 구간마다 앞에 도움닫기 바닥이 있고, 막힌 구간도 옆으로 돌아 다음 구간으로 갈 수 있다.
    //   cx = 코스 출발점 기준 x 거리, cy = 레인 오른쪽 끝(-y 쪽) 기준 거리 (+x 를 볼 때 cy 가 클수록 왼쪽)
    // =======================================================================
    {
        auto courseLo = [](int i) { return kCourseY0 + kCoursePitch * i; };
        for (int i = 0; i <= kCourseCount; ++i) {
            solid(AABB::fromSize(kEastX + 64, courseLo(i) - 68, 0, kCourseEastX - kEastX - 64, 32, kCourseWallHeight), kLaneWallColor);
        }
        auto box = [&](int i, double cx0, double cx1, double cy0, double cy1, double z0, double z1, Rgba c) {
            solid(AABB{{kCourseStartX + cx0, courseLo(i) + cy0, z0}, {kCourseStartX + cx1, courseLo(i) + cy1, z1}}, c);
        };
        auto paint = [&](int i, double cx0, double cx1, double cy0, double cy1, Rgba c, double z = 0.0) {
            decor(AABB{{kCourseStartX + cx0, courseLo(i) + cy0, z}, {kCourseStartX + cx1, courseLo(i) + cy1, z + kStripHeight}}, c);
        };
        auto addCourse = [&](int i, const char* name) {
            m.spawns.push_back({name, {kCourseStartX - 60, courseLo(i) + kCourseWidth * 0.5, 0}, 0.0});
            m.quickSpawns.push_back(static_cast<int>(m.spawns.size()) - 1);
        };
        constexpr double W = kCourseWidth;
        // 코스 끝 지점. 코스 i 의 숫자 키 = quickSpawns[6 + i]
        auto courseEnd = [&](int i, double cx0, double cx1, double cy0, double cy1) {
            LaneEnd e;
            e.box = AABB{{kCourseStartX + cx0, courseLo(i) + cy0, -10}, {kCourseStartX + cx1, courseLo(i) + cy1, 30}};
            e.quick = 6 + i;
            m.ends.push_back(e);
        };
        auto courseVia = [&](int i, double cx0, double cx1, double cy0, double cy1) {
            m.ends.back().hasVia = true;
            m.ends.back().via = AABB{{kCourseStartX + cx0, courseLo(i) + cy0, -10}, {kCourseStartX + cx1, courseLo(i) + cy1, 2000}};
        };
        auto section = [&](int i, double cx0, double cx1, const char* combo) {
            m.sections.push_back({AABB{{kCourseStartX + cx0, courseLo(i), -100}, {kCourseStartX + cx1, courseLo(i) + W, 2000}}, combo});
        };

        // ---- [초급] 슬라이드 → 슬라이드 점프 → 버니합 → 탭 스트레이프 → 벽 점프 ----
        constexpr int B = 0;
        paint(B, 0, 700, 40, W - 40, strip::kSprint);  // 슬라이드 터널
        paint(B, 700, 1000, 40, W - 40, strip::kCrouch);
        box(B, 1000, 1300, 0, W, kCeilingZ, 140, kObstacleColor);
        paint(B, 1000, 1300, 40, W - 40, strip::kCrouch);
        paint(B, 1300, 1450, 40, W - 40, strip::kGoal);
        paint(B, 1500, 2200, 40, W - 40, strip::kSprint);  // 슬라이드 점프: 허들 + 용암
        paint(B, 2200, 2300, 40, W - 40, strip::kCrouch);
        paint(B, 2300, 2380, 40, W - 40, strip::kJump);
        box(B, 2450, 2490, 0, W, 0, 40, kObstacleColor);
        paint(B, 2490, 2580, 40, W - 40, kLavaColor);
        paint(B, 2580, 2800, 40, W - 40, strip::kGoal);
        paint(B, 2900, 3400, 40, W - 40, strip::kSprint);  // 버니합: 빨간 띠마다 착지 즉시 점프
        paint(B, 3400, 3600, 40, W - 40, strip::kCrouch);
        for (int k = 0; k < 6; ++k) paint(B, 3850 + 300.0 * k, 3910 + 300.0 * k, 40, W - 40, strip::kJump);
        paint(B, 5500, 5700, 40, W - 40, strip::kGoal);
        // 탭 스트레이프: 가운데(cy 250~1150)를 막는 벽. 왼쪽이든 오른쪽이든 틈(각 250u)으로 돌아 벽 뒤 금색에 내린다
        paint(B, 5800, 6300, 350, 1050, strip::kSprint);
        paint(B, 6300, 6400, 350, 1050, strip::kCrouch);
        paint(B, 6400, 6480, 350, 1050, strip::kJump);
        box(B, 6700, 6740, 250, 1150, 0, kCourseWallHeight, kObstacleColor);
        paint(B, 6740, 7000, 250, 1150, kLavaColor);
        paint(B, 6740, 7000, 40, 250, strip::kGoal);      // 오른쪽
        paint(B, 6740, 7000, 1150, W - 40, strip::kGoal);  // 왼쪽
        // 벽 점프 (슬라이드 점프로 벽에 붙어 점프): 코스 끝 벽
        paint(B, 7000, 7150, 40, W - 40, strip::kCrouch);
        paint(B, 7150, 7250, 40, W - 40, strip::kGoal);
        paint(B, 7250, 7330, 40, W - 40, strip::kJump);
        paint(B, 7350, 7450, 40, W - 40, strip::kWall);
        box(B, 7450, kCourseLen, 0, W, 0, kCourseWallHeight, strip::kWall);
        section(B, -200, 1450, "Slide");
        section(B, 1450, 2850, "Slide Jump");
        section(B, 2850, 5750, "Bunny Hop");
        section(B, 5750, 7000, "Tap Strafe");
        section(B, 7000, kCourseLen, "Wall Bounce");
        addCourse(B, "Course: Beginner");
        courseEnd(B, 7150, 7250, 40, W - 40);  // 끝 벽에서 튕겨 돌아온 금색 띠
        courseVia(B, 7330, 7450, 0, W);

        // ---- [중급] 논 슬라이딩 벽 점프 → 180도 벽 점프 → 옆 탭스(90도) → 180도 탭스 ----
        constexpr int I = 1;
        // 논 슬라이딩 벽 점프: 오른쪽 벽을 비스듬히 보고 달려 점프 → 벽에 닿으면 점프 → 왼쪽 위 턱(90u)에 올라간다.
        // 90u 는 그냥 점프(+웅크리기 84u)로는 못 오른다
        // (턱은 벽 바로 옆에 붙어 있다: 벽 점프는 벽에서 멀어지는 쪽 + 위로 튀므로 그대로 턱 위로 올라간다)
        paint(I, 0, 450, 40, W - 40, strip::kSprint);
        paint(I, 450, kIntermediateLedgeX, 40, kIntermediateLedgeY, strip::kJump);
        box(I, 400, 1700, 0, 40, 0, kCourseWallHeight, strip::kWall);
        box(I, kIntermediateLedgeX, 1700, kIntermediateLedgeY, 700, 0, kIntermediateLedgeZ, kObstacleColor);
        paint(I, kIntermediateLedgeX, 1700, kIntermediateLedgeY, 700, strip::kGoal, kIntermediateLedgeZ);
        // 180도 벽 점프: 오른쪽 절반의 막다른 벽. 슬라이드 없이 점프로 붙어서, 마우스를 180도 돌리며 벽 점프 → 뒤 금색
        paint(I, 1900, 2500, 40, 600, strip::kSprint);
        paint(I, 2500, 2700, 40, 600, strip::kGoal);
        paint(I, 2700, 2780, 40, 600, strip::kJump);
        paint(I, 2800, 2900, 40, 600, strip::kWall);
        box(I, 2900, 2960, 0, 600, 0, kCourseWallHeight, strip::kWall);
        // 옆 탭스(오른쪽 90도): 왼쪽 통로 → 방 → 오른쪽 통로 (S 자 모서리)
        box(I, 3300, 4800, 0, 1000, 0, kCourseWallHeight, kLaneWallColor);
        paint(I, 3300, 4300, 1040, W - 40, strip::kSprint);
        paint(I, 4300, 4400, 1040, W - 40, strip::kCrouch);
        paint(I, 4400, 4480, 1040, W - 40, strip::kJump);
        box(I, 5200, 6100, 400, W, 0, kCourseWallHeight, kLaneWallColor);
        paint(I, 5200, 5800, 40, 360, strip::kGoal);
        // 180도 탭스(왼쪽 또는 오른쪽): 가운데 통로(cy 520~880)를 달려, 양옆 얇은 칸막이 중 하나의 끝을 돌아
        // 그쪽 바깥 통로로 되돌아온다. 칸막이는 옆 탭스 출구(오른쪽 통로)에서 가운데로 옮겨 갈 자리를 두고 cx 6350 부터
        box(I, 6350, 6900, 480, 520, 0, kCourseWallHeight, kLaneWallColor);  // 오른쪽 칸막이. 끝(cx 6900)은 빨간 띠 바로 앞
        box(I, 6350, 6900, 880, 920, 0, kCourseWallHeight, kLaneWallColor);  // 왼쪽 칸막이
        paint(I, 6250, 6700, 560, 840, strip::kSprint);
        paint(I, 6700, 6800, 560, 840, strip::kCrouch);
        paint(I, 6800, 6880, 560, 840, strip::kJump);
        paint(I, 6400, 6900, 40, 440, strip::kGoal);       // 오른쪽으로 돌았을 때
        paint(I, 6400, 6900, 960, W - 40, strip::kGoal);   // 왼쪽으로 돌았을 때
        section(I, -200, 1800, "Wall Jump (no slide)");
        section(I, 1800, 3100, "180 Wall Jump");
        section(I, 3100, 6100, "Side Tap (90)");
        section(I, 6100, kCourseLen, "180 Tap Strafe");
        addCourse(I, "Course: Intermediate");
        courseEnd(I, 6400, 6900, 40, 440);      // 180도 탭스: 오른쪽으로 돌았을 때
        courseVia(I, 6700, 6900, 560, 840);
        courseEnd(I, 6400, 6900, 960, W - 40);  // 왼쪽으로 돌았을 때
        courseVia(I, 6700, 6900, 560, 840);

        // ---- [상급] 연속 탭스: 한 번 뛰어서 왼쪽 → 오른쪽 (엇갈린 벽 두 쌍) ----
        constexpr int A = 2;
        auto chicane = [&](double cx, double gap, double overlap, bool leftFirst) {
            // 첫 벽은 한쪽을, 두 번째 벽은 반대쪽을 막는다. 두 벽이 가운데에서 overlap 만큼 겹쳐서 곧장 지나갈 수 없다
            const double mid = W * 0.5;
            if (leftFirst) {  // 첫 벽 = 왼쪽, 두 번째 벽 = 오른쪽 → 오른쪽으로 들어가 왼쪽으로 나온다
                box(A, cx, cx + 40, mid - overlap * 0.5, W, 0, kCourseWallHeight, kObstacleColor);
                box(A, cx + gap, cx + gap + 40, 0, mid + overlap * 0.5, 0, kCourseWallHeight, kObstacleColor);
            } else {
                box(A, cx, cx + 40, 0, mid + overlap * 0.5, 0, kCourseWallHeight, kObstacleColor);
                box(A, cx + gap, cx + gap + 40, mid - overlap * 0.5, W, 0, kCourseWallHeight, kObstacleColor);
            }
        };
        paint(A, 0, 600, 40, 560, strip::kSprint);
        paint(A, 600, 700, 40, 560, strip::kCrouch);
        paint(A, 700, 780, 40, 560, strip::kJump);
        chicane(900, 500, 100, true);  // 오른쪽으로 들어가 → 왼쪽으로 나온다 (탭 왼쪽 → 오른쪽)
        paint(A, 1500, 2200, W * 0.5 + 90, W - 40, strip::kGoal);
        paint(A, 2600, 3200, W * 0.5 + 120, W - 40, strip::kSprint);
        paint(A, 3200, 3300, W * 0.5 + 120, W - 40, strip::kCrouch);
        paint(A, 3300, 3380, W * 0.5 + 120, W - 40, strip::kJump);
        chicane(3500, 420, 160, false);  // 왼쪽으로 들어가 → 오른쪽으로 나온다 (탭 오른쪽 → 왼쪽)
        paint(A, 4000, 4700, 40, W * 0.5 - 120, strip::kGoal);
        paint(A, 5000, 5600, 40, W * 0.5 - 160, strip::kSprint);
        paint(A, 5600, 5700, 40, W * 0.5 - 160, strip::kCrouch);
        paint(A, 5700, 5780, 40, W * 0.5 - 160, strip::kJump);
        chicane(5900, 360, 240, true);  // 더 촘촘하게
        paint(A, 6350, 7000, W * 0.5 + 140, W - 40, strip::kGoal);
        section(A, -200, kCourseLen, "Chain Tap (L > R)");
        addCourse(A, "Course: Advanced");
        courseEnd(A, 6350, 7000, W * 0.5 + 140, W - 40);
    }
    // =======================================================================
    // 테스트 구역
    // =======================================================================

    // 직선 주로: 256u 마다 거리 표시 기둥 (충돌 없음) — 속도감 확인용
    for (int i = 0; i <= 14; ++i) {
        const double x = 256.0 * i;
        const Rgba c = (i % 4 == 0) ? Rgba{240, 240, 240, 255} : Rgba{140, 140, 150, 255};
        decor(AABB::fromSize(x - 4, -304, 0, 8, 8, i % 4 == 0 ? 48 : 24), c);
        decor(AABB::fromSize(x - 4, 296, 0, 8, 8, i % 4 == 0 ? 48 : 24), c);
    }
    m.spawns.push_back({"Straight track", {0, 0, 0}, 0.0});

    // 계단: 16u 높이 6단 → 높이 96 플랫폼 (걸어서 오르기 / 내려올 때 바닥에 붙기)
    for (int i = 0; i < 6; ++i) {
        const double x = 200.0 + 48.0 * i;
        const unsigned char shade = static_cast<unsigned char>(110 + 15 * i);
        solid(AABB::fromSize(x, 1200, 0, 888.0 - x, 320, 16.0 * (i + 1)), {60, shade, 200, 255});
    }
    m.spawns.push_back({"Stairs", {0, 1360, 0}, 0.0});

    // 턱 높이 비교: 40(걸어서 X, 점프 O), 56(점프), 70(웅크리며 점프만), 90(불가)
    const double heights[] = {40, 56, 70, 90};
    const Rgba ledgeColors[] = {{90, 200, 120, 255}, {230, 210, 80, 255}, {240, 140, 60, 255}, {220, 70, 70, 255}};
    for (int k = 0; k < 4; ++k) {
        solid(AABB::fromSize(300.0 + 400.0 * k, -1520, 0, 160, 320, heights[k]), ledgeColors[k]);
    }
    m.spawns.push_back({"Ledges 40/56/70/90", {0, -1360, 0}, 0.0});

    // 슬라이드 터널: 천장 높이 56 (선 키 72 는 못 들어가고, 웅크리기/슬라이드로 통과)
    constexpr Rgba tunnelColor{150, 100, 200, 255};
    solid(AABB::fromSize(-2800, -112, 0, 800, 32, 200), tunnelColor);
    solid(AABB::fromSize(-2800, 80, 0, 800, 32, 200), tunnelColor);
    solid(AABB::fromSize(-2800, -80, 56, 800, 160, 144), {120, 80, 170, 255});
    m.spawns.push_back({"Slide tunnel", {-3400, 0, 0}, 0.0});

    // 얇은 벽(4u): 고속에서 벽을 뚫지 않는지 확인
    solid(AABB::fromSize(-1200, -2800, 0, 4, 800, 256), {220, 80, 80, 255});
    m.spawns.push_back({"Thin wall", {-2600, -2400, 0}, 0.0});

    // 기둥 숲: 에어 스트레이프로 돌아다니기
    for (int i = 0; i < 5; ++i) {
        for (int j = 0; j < 5; ++j) {
            solid(AABB::fromSize(1600.0 + 300.0 * i, 1600.0 + 300.0 * j, 0, 64, 64, 256), {120, 120, 135, 255});
        }
    }
    m.spawns.push_back({"Pillars", {1200, 2200, 0}, 0.0});

    return m;
}

}  // namespace game
