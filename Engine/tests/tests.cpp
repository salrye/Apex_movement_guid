// 물리 동작 검증 테스트. 외부 라이브러리 없이 동작하는 최소 테스트 하네스.
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>  // 콘솔 한글 출력(UTF-8)
#endif

#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string>
#include <vector>

#include "map.hpp"
#include "moves.hpp"
#include "movephys/movement.hpp"
#include "movephys/simulation.hpp"

using namespace movephys;

namespace {

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Failure {
    std::string msg;
};

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

#define CONCAT_(a, b) a##b
#define CONCAT(a, b) CONCAT_(a, b)
#define TEST(name) \
    static void CONCAT(test_, __LINE__)(); \
    static Registrar CONCAT(reg_, __LINE__)(name, CONCAT(test_, __LINE__)); \
    static void CONCAT(test_, __LINE__)()

#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (!(cond)) {                                                \
            char buf_[256];                                           \
            std::snprintf(buf_, sizeof buf_, __VA_ARGS__);            \
            throw Failure{std::string(#cond) + "  (" + buf_ + ")"};   \
        }                                                             \
    } while (0)

const MovementConfig CFG{};
const double DT = CFG.dt();

bool approxEq(double a, double b, double tol) { return std::abs(a - b) <= tol; }

/// 충돌 면에서 띄워 두는 간격(kCollisionSkin) 때문에 위치는 면에서 아주 조금 떨어져 있다
constexpr double kSurfaceTol = 0.05;

AABB floorBox() { return AABB::fromSize(-5000, -5000, -50, 10000, 10000, 50); }  // 윗면 z=0

/// seconds 동안 틱을 돌린다. inputFn(player, tickIndex) 로 매 틱 입력을 만든다.
void run(Player& p, const std::vector<AABB>& solids, double seconds,
         const std::function<Input(const Player&, int)>& inputFn = nullptr) {
    const int n = static_cast<int>(std::lround(seconds / DT));
    const BoxWorld world(solids);
    for (int i = 0; i < n; ++i) tickPlayer(p, inputFn ? inputFn(p, i) : Input{}, world, CFG, DT);
}

Player grounded(Vec3 pos = {}, Vec3 vel = {}) {
    Player p;
    p.pos = pos;
    p.vel = vel;
    p.onGround = true;
    return p;
}

// ---------------------------------------------------------------------------

TEST("공중에서 떨어져 바닥에 착지한다") {
    Player p;
    p.pos = {0, 0, 100};
    run(p, {floorBox()}, 2.0);
    CHECK(p.onGround, "onGround=false");
    CHECK(approxEq(p.pos.z, 0.0, kSurfaceTol), "z=%f", p.pos.z);
    CHECK(p.vel.z == 0.0, "vel.z=%f", p.vel.z);
}

TEST("걷기 최고 속도는 walkSpeed 에 수렴하고 넘지 않는다") {
    Player p = grounded();
    double maxSpeed = 0;
    run(p, {floorBox()}, 2.0, [&](const Player& pl, int) {
        maxSpeed = std::max(maxSpeed, pl.speed2D());
        return Input{.forward = 1};
    });
    CHECK(approxEq(p.speed2D(), CFG.walkSpeed, 1.0), "speed=%f", p.speed2D());
    CHECK(maxSpeed <= CFG.walkSpeed + 1e-6, "max=%f", maxSpeed);
}

TEST("달리기 토글: 한 번 누르면 키를 떼도 sprintSpeed 로 달린다") {
    Player p = grounded();
    run(p, {floorBox()}, 2.0, [](const Player&, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    CHECK(p.sprinting, "sprinting=false");
    CHECK(approxEq(p.speed2D(), CFG.sprintSpeed, 1.0), "speed=%f", p.speed2D());
}

TEST("달리기 토글: 다시 누르면 꺼지고 걷기 속도로 돌아온다") {
    Player p = grounded();
    run(p, {floorBox()}, 1.0, [](const Player&, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    run(p, {floorBox()}, 1.0, [](const Player&, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    CHECK(!p.sprinting, "still sprinting");
    CHECK(approxEq(p.speed2D(), CFG.walkSpeed, 1.0), "speed=%f", p.speed2D());
}

TEST("달리기 토글: 전진을 멈추면 꺼진다") {
    Player p = grounded();
    run(p, {floorBox()}, 0.5, [](const Player&, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    run(p, {floorBox()}, DT, [](const Player&, int) { return Input{}; });
    CHECK(!p.sprinting, "still sprinting");
    run(p, {floorBox()}, 2.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(approxEq(p.speed2D(), CFG.walkSpeed, 1.0), "다시 걸을 때 speed=%f", p.speed2D());
}

TEST("달리기 토글: 점프하면 꺼지고, 착지 후에도 다시 누르기 전까지 걷는다") {
    Player p = grounded();
    run(p, {floorBox()}, 1.0, [](const Player&, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    run(p, {floorBox()}, DT, [](const Player&, int) { return Input{.forward = 1, .jump = true}; });
    CHECK(!p.onGround && !p.sprinting, "onGround=%d sprinting=%d", p.onGround, p.sprinting);
    run(p, {floorBox()}, 3.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(p.onGround && approxEq(p.speed2D(), CFG.walkSpeed, 1.0), "speed=%f", p.speed2D());
}

TEST("달리기 토글: 달리다 앉으면 토글은 꺼지지만 슬라이드는 나간다") {
    Player p = grounded();
    run(p, {floorBox()}, 1.0, [](const Player&, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    run(p, {floorBox()}, DT, [](const Player&, int) { return Input{.forward = 1, .crouch = true}; });
    CHECK(!p.sprinting, "still sprinting");
    CHECK(p.sliding && p.speed2D() > CFG.sprintSpeed + 100, "sliding=%d speed=%.1f", p.sliding, p.speed2D());
}

TEST("달리기 토글 없이(걷기) 앉으면 슬라이드 없이 웅크려 걷는다") {
    Player p = grounded();
    run(p, {floorBox()}, 1.0, [](const Player&, int) { return Input{.forward = 1}; });
    run(p, {floorBox()}, 1.0, [](const Player&, int) { return Input{.forward = 1, .crouch = true}; });
    CHECK(!p.sliding && approxEq(p.speed2D(), CFG.crouchSpeed, 1.0), "sliding=%d speed=%.1f", p.sliding, p.speed2D());
}

TEST("입력을 떼면 마찰로 완전히 멈춘다") {
    Player p = grounded({}, {300, 0, 0});
    run(p, {floorBox()}, 1.0);
    CHECK(p.speed2D() == 0.0, "speed=%f", p.speed2D());
}

TEST("점프 최고 높이 = jumpSpeed^2/(2*gravity)") {
    Player p = grounded();
    double peak = 0;
    run(p, {floorBox()}, 1.5, [&](const Player& pl, int i) {
        peak = std::max(peak, pl.pos.z);
        return Input{.jump = i == 0};
    });
    const double expected = CFG.jumpSpeed * CFG.jumpSpeed / (2 * CFG.gravity);
    CHECK(approxEq(peak, expected, 4.0), "peak=%.2f expected=%.2f", peak, expected);
    CHECK(p.onGround && approxEq(p.pos.z, 0.0, kSurfaceTol), "z=%f", p.pos.z);
}

TEST("점프 키를 계속 누르고 있으면 한 번만 뛴다") {
    Player p = grounded();
    int jumps = 0;
    bool wasGround = true;
    run(p, {floorBox()}, 3.0, [&](const Player& pl, int) {
        if (wasGround && !pl.onGround) ++jumps;
        wasGround = pl.onGround;
        return Input{.jump = true};
    });
    CHECK(jumps == 1, "jumps=%d", jumps);
}

TEST("공중에서 앞키만 누르면 속도가 늘지 않는다") {
    Player p;
    p.pos = {0, 0, 5000};
    p.vel = {300, 0, 0};
    run(p, {}, 2.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(p.speed2D() <= 300 + 1e-6, "speed=%f", p.speed2D());
}

TEST("에어 스트레이프: 시선을 돌리며 옆키를 누르면 속도가 늘어난다") {
    Player p;
    p.pos = {0, 0, 5000};
    p.vel = {300, 0, 0};
    // 매 틱 시선을 진행 방향에 맞추고 왼쪽 키 → 입력 방향이 속도와 수직
    run(p, {}, 2.0, [](const Player& pl, int) {
        return Input{.right = -1, .yaw = std::atan2(pl.vel.y, pl.vel.x)};
    });
    CHECK(p.speed2D() > 400, "speed=%.1f", p.speed2D());
}

TEST("버니합: 착지 순간 점프하면 속도 유지, 안 하면 마찰로 감속") {
    auto measure = [](bool bhop) {
        Player p;
        p.pos = {0, 0, 10};
        p.vel = {500, 0, 0};
        run(p, {floorBox()}, 0.6, [&](const Player&, int i) { return Input{.jump = bhop && i % 2 == 0}; });
        return p.speed2D();
    };
    const double withHop = measure(true);
    const double without = measure(false);
    CHECK(withHop > 490, "bhop=%.1f", withHop);
    CHECK(without < 250, "no-bhop=%.1f", without);
}

TEST("슬라이드: 빠를 때 웅크리면 부스트, 쿨다운 중엔 재부스트 없음") {
    Player p = grounded({}, {CFG.sprintSpeed, 0, 0});
    run(p, {floorBox()}, DT, [](const Player&, int) { return Input{.crouch = true}; });
    CHECK(p.sliding, "sliding=false");
    CHECK(p.speed2D() > CFG.sprintSpeed + CFG.slideBoost - 10, "speed=%.1f", p.speed2D());

    run(p, {floorBox()}, DT);  // 일어섰다가
    const double before = p.speed2D();
    run(p, {floorBox()}, DT, [](const Player&, int) { return Input{.crouch = true}; });  // 곧바로 다시
    CHECK(p.sliding, "sliding=false");
    CHECK(p.speed2D() < before, "%.1f -> %.1f", before, p.speed2D());
}

TEST("슬라이드는 일반 마찰보다 훨씬 멀리 미끄러진다") {
    auto distance = [](bool crouch) {
        Player p = grounded({}, {CFG.sprintSpeed, 0, 0});
        run(p, {floorBox()}, 3.0, [&](const Player&, int) { return Input{.crouch = crouch}; });
        return p.pos.x;
    };
    const double slide = distance(true);
    const double stop = distance(false);
    CHECK(slide > stop * 3, "slide=%.0f stop=%.0f", slide, stop);
}

TEST("슬라이드 점프는 슬라이드 속도를 공중으로 가져간다") {
    Player p = grounded({}, {CFG.sprintSpeed, 0, 0});
    run(p, {floorBox()}, 0.1, [](const Player&, int) { return Input{.crouch = true}; });
    run(p, {floorBox()}, DT, [](const Player&, int) { return Input{.jump = true, .crouch = true}; });
    CHECK(!p.onGround, "still on ground");
    CHECK(p.speed2D() > CFG.sprintSpeed + 50, "speed=%.1f", p.speed2D());
}

TEST("벽에 막히면 벽 앞에서 멈춘다") {
    const AABB wall = AABB::fromSize(100, -500, 0, 20, 1000, 200);
    Player p = grounded();
    run(p, {floorBox(), wall}, 2.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(approxEq(p.pos.x, 100 - CFG.hullHalfWidth, kSurfaceTol), "x=%f", p.pos.x);
    CHECK(p.vel.x == 0.0, "vel.x=%f", p.vel.x);
}

TEST("벽에 비스듬히 부딪히면 벽을 따라 미끄러진다") {
    const AABB wall = AABB::fromSize(100, -5000, 0, 20, 10000, 200);
    Player p = grounded();
    run(p, {floorBox(), wall}, 2.0, [](const Player&, int) {
        return Input{.forward = 1, .yaw = std::numbers::pi / 4};
    });
    CHECK(approxEq(p.pos.x, 100 - CFG.hullHalfWidth, kSurfaceTol), "x=%f", p.pos.x);
    CHECK(p.pos.y > 150, "y=%.1f", p.pos.y);
}

TEST("천장이 낮으면 웅크리기를 풀어도 일어서지 않는다") {
    const AABB ceiling = AABB::fromSize(-100, -100, 60, 200, 200, 20);  // 앉은 키 48 통과, 선 키 72 불가
    Player p = grounded();
    run(p, {floorBox(), ceiling}, 0.1, [](const Player&, int) { return Input{.crouch = true}; });
    run(p, {floorBox(), ceiling}, 0.1);
    CHECK(p.crouched, "천장을 뚫고 일어섬");
}

TEST("낮은 단(48u) 위로 점프해서 올라가 정확히 윗면에 선다") {
    const AABB block = AABB::fromSize(60, -100, 0, 200, 200, 48);
    Player p = grounded();
    run(p, {floorBox(), block}, 1.5, [](const Player&, int i) { return Input{.forward = 1, .jump = i == 10}; });
    CHECK(p.onGround && approxEq(p.pos.z, 48.0, kSurfaceTol), "z=%f onGround=%d", p.pos.z, p.onGround);
}

TEST("틱 속도(60/120/144/200/240Hz)가 달라도 점프 높이·최고 속도·슬라이드 거리가 비슷하다") {
    struct Result { double peak, sprint, slide; };
    auto measure = [](double hz) {
        MovementConfig cfg;
        cfg.tickRate = hz;
        const std::vector<AABB> world{floorBox()};
        Result r{};
        // 점프 최고 높이
        Simulation jump(cfg, world, {});
        while (jump.time() < 1.5) {
            jump.tick(Input{.jump = jump.tickCount() == 0});
            r.peak = std::max(r.peak, jump.player().pos.z);
        }
        // 달리기 최고 속도 → 앉아서 슬라이드 2초 동안 이동 거리
        Simulation run(cfg, world, {});
        bool first = true;
        while (run.time() < 2.0) { run.tick(Input{.forward = 1, .sprintToggle = first}); first = false; }
        r.sprint = run.player().speed2D();
        const double x0 = run.player().pos.x;
        const double t0 = run.time();
        while (run.time() < t0 + 2.0) run.tick(Input{.forward = 1, .crouch = true});
        r.slide = run.player().pos.x - x0;
        return r;
    };
    const Result base = measure(60);
    for (double hz : {120.0, 144.0, 200.0, 240.0}) {
        const Result r = measure(hz);
        CHECK(approxEq(r.peak, base.peak, 2.0), "%gHz peak %.2f vs %.2f", hz, r.peak, base.peak);
        CHECK(approxEq(r.sprint, base.sprint, 1.0), "%gHz sprint %.1f vs %.1f", hz, r.sprint, base.sprint);
        CHECK(std::abs(r.slide - base.slide) < base.slide * 0.05, "%gHz slide %.1f vs %.1f", hz, r.slide, base.slide);
    }
}

TEST("Simulation: 실행 중 틱 속도를 바꿔도 위치·속도·달리기 상태가 유지된다") {
    Simulation sim(CFG, {floorBox()}, {});
    bool first = true;
    for (int i = 0; i < 60; ++i) { sim.tick(Input{.forward = 1, .sprintToggle = first}); first = false; }
    const Vec3 pos = sim.player().pos;
    const double speed = sim.player().speed2D();
    const double t = sim.time();
    sim.setTickRate(240);
    CHECK(sim.config().tickRate == 240.0, "rate=%f", sim.config().tickRate);
    CHECK(sim.player().pos.x == pos.x && sim.player().speed2D() == speed && sim.player().sprinting, "state changed");
    sim.tick(Input{.forward = 1});
    CHECK(approxEq(sim.time(), t + 1.0 / 240.0, 1e-12), "time=%f", sim.time());
    CHECK(approxEq(sim.player().pos.x - pos.x, speed / 240.0, 0.01), "moved %f", sim.player().pos.x - pos.x);
}

// ---------------------------------------------------------------------------
// trace / 충돌 인터페이스
// ---------------------------------------------------------------------------

TEST("BoxWorld trace: 벽 앞에서 멈추고 법선을 돌려준다") {
    const BoxWorld world({AABB::fromSize(100, -50, 0, 20, 100, 100)});
    const Hull hull{16, 72};
    const TraceResult tr = world.trace({0, 0, 0}, {200, 0, 0}, hull);
    CHECK(tr.hit && !tr.startSolid, "hit=%d", tr.hit);
    CHECK(approxEq(tr.endPos.x, 100 - 16, kSurfaceTol) && tr.endPos.x < 100 - 16, "x=%f", tr.endPos.x);
    CHECK(tr.normal.x == -1.0 && tr.normal.y == 0.0 && tr.normal.z == 0.0, "normal=%f,%f,%f", tr.normal.x, tr.normal.y, tr.normal.z);
}

TEST("BoxWorld trace: 비켜가면 끝까지 가고, 벽 속에서 시작하면 startSolid") {
    const BoxWorld world({AABB::fromSize(100, -50, 0, 20, 100, 100)});
    const Hull hull{16, 72};
    const TraceResult miss = world.trace({0, 200, 0}, {300, 200, 0}, hull);
    CHECK(!miss.hit && miss.fraction == 1.0 && miss.endPos.x == 300.0, "hit=%d x=%f", miss.hit, miss.endPos.x);
    const TraceResult inside = world.trace({110, 0, 10}, {110, 0, 10}, hull);
    CHECK(inside.startSolid, "startSolid=false");
}

/// 테스트용 월드: 원점을 지나는 무한한 경사면 하나. 법선 n 쪽이 빈 공간이다.
class SlopeWorld final : public CollisionWorld {
public:
    explicit SlopeWorld(double degrees) {
        const double r = degrees * std::numbers::pi / 180.0;
        n_ = {-std::sin(r), 0.0, std::cos(r)};  // +x 쪽으로 올라가는 경사
    }
    TraceResult trace(const Vec3& start, const Vec3& end, const Hull& hull) const override {
        // 박스에서 경사면에 가장 가까운 꼭짓점까지의 거리로 판정 (발 중앙 기준)
        const double support = -hull.halfWidth * (std::abs(n_.x) + std::abs(n_.y)) + std::min(0.0, n_.z * hull.height);
        const double d0 = n_.dot(start) + support;
        const double d1 = n_.dot(end) + support;
        TraceResult r;
        if (d0 < -1e-9) {
            r.hit = r.startSolid = true;
            r.fraction = 0.0;
            r.endPos = start;
            return r;
        }
        if (d1 >= 0.0) {
            r.endPos = end;
            return r;
        }
        r.hit = true;
        r.fraction = std::max(0.0, (d0 - kCollisionSkin) / (d0 - d1));
        r.endPos = start + (end - start) * r.fraction;
        r.normal = n_;
        return r;
    }

private:
    Vec3 n_;
};

TEST("경사로(30도): 걸어서 올라가고 계속 지상 판정을 유지한다") {
    const SlopeWorld world(30);
    Player p;
    p.pos = {0, 0, 40};
    for (int i = 0; i < 60; ++i) tickPlayer(p, Input{}, world, CFG, DT);  // 경사면에 착지
    CHECK(p.onGround, "착지 못 함 z=%f", p.pos.z);
    const double z0 = p.pos.z;
    int airborne = 0;
    for (int i = 0; i < 120; ++i) {
        tickPlayer(p, Input{.forward = 1, .sprintToggle = i == 0}, world, CFG, DT);
        if (!p.onGround) ++airborne;
    }
    CHECK(airborne == 0, "공중에 뜬 틱=%d", airborne);
    CHECK(p.pos.z > z0 + 150, "z %.1f -> %.1f", z0, p.pos.z);
}

TEST("경사로(60도): 너무 가팔라서 서지 못하고 미끄러져 내려간다") {
    const SlopeWorld world(60);
    Player p;
    p.pos = {0, 0, 60};
    for (int i = 0; i < 120; ++i) tickPlayer(p, Input{}, world, CFG, DT);
    CHECK(!p.onGround, "가파른 경사에 서 있음");
    CHECK(p.pos.x < -50, "x=%.1f (아래쪽 -x 로 미끄러져야 함)", p.pos.x);
}

TEST("Simulation: 프레임 속도와 무관하게 같은 틱 수를 실행한다") {
    auto ticksAfterOneSecond = [](double fps) {
        Simulation sim(CFG, {floorBox()}, {});
        const int frames = static_cast<int>(std::lround(fps));
        for (int i = 0; i < frames; ++i) sim.advance(1.0 / fps, Input{.forward = 1});
        return sim.tickCount();
    };
    const auto a = ticksAfterOneSecond(30);
    const auto b = ticksAfterOneSecond(144);
    CHECK(a >= 59 && a <= 60 && b >= 59 && b <= 60, "30fps=%llu 144fps=%llu",
          static_cast<unsigned long long>(a), static_cast<unsigned long long>(b));
}

/// 높이 16u 짜리 3단 계단 (꼭대기 z=48). 계단 시작 x=40, 한 단 깊이 40u.
std::vector<AABB> stairsWorld() {
    return {floorBox(),
            AABB::fromSize(40, -200, 0, 1000, 400, 16),
            AABB::fromSize(80, -200, 0, 960, 400, 32),
            AABB::fromSize(120, -200, 0, 920, 400, 48)};
}

TEST("계단: 걸어서 올라간다 (stepHeight 이하의 턱)") {
    Player p = grounded();
    run(p, stairsWorld(), 2.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(p.onGround && approxEq(p.pos.z, 48.0, kSurfaceTol), "z=%f onGround=%d", p.pos.z, p.onGround);
    CHECK(p.pos.x > 200, "x=%.1f", p.pos.x);
}

TEST("계단: stepHeight 보다 높은 턱은 걸어서 못 올라간다") {
    const AABB ledge = AABB::fromSize(60, -200, 0, 400, 400, CFG.stepHeight + 6);
    Player p = grounded();
    run(p, {floorBox(), ledge}, 1.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(approxEq(p.pos.z, 0.0, kSurfaceTol) && approxEq(p.pos.x, 60 - CFG.hullHalfWidth, kSurfaceTol), "x=%f z=%f", p.pos.x, p.pos.z);
}

TEST("계단: 내려갈 때 공중에 뜨지 않고 바닥에 붙어 있다") {
    Player p = grounded({500, 0, 48});
    int airborneTicks = 0;
    run(p, stairsWorld(), 3.0, [&](const Player& pl, int) {
        if (!pl.onGround) ++airborneTicks;
        return Input{.forward = 1, .yaw = std::numbers::pi};
    });
    CHECK(airborneTicks == 0, "airborne ticks=%d", airborneTicks);
    CHECK(approxEq(p.pos.z, 0.0, kSurfaceTol) && p.pos.x < 0, "x=%.1f z=%f", p.pos.x, p.pos.z);
}

TEST("초고속(6000u/s)에서도 얇은 벽(4u)을 뚫지 않는다") {
    const AABB thin = AABB::fromSize(200, -500, 0, 4, 1000, 200);
    Player p = grounded({}, {6000, 0, 0});  // 한 틱에 100u 이동
    run(p, {floorBox(), thin}, 0.2);
    CHECK(approxEq(p.pos.x, 200 - CFG.hullHalfWidth, kSurfaceTol), "x=%f", p.pos.x);
}

TEST("웅크리며 점프하면 다리를 끌어올려 더 높은 턱(70u)을 넘는다") {
    const AABB ledge = AABB::fromSize(100, -200, 0, 1000, 400, 70);
    auto tryJump = [&](bool crouchJump) {
        Player p = grounded({}, {200, 0, 0});
        run(p, {floorBox(), ledge}, 1.5, [&](const Player&, int i) {
            return Input{.forward = 1, .jump = i == 0, .crouch = crouchJump && i >= 10};
        });
        return p;
    };
    const Player normal = tryJump(false);
    const Player crouch = tryJump(true);
    CHECK(approxEq(normal.pos.z, 0.0, kSurfaceTol), "일반 점프가 올라감: z=%f", normal.pos.z);
    CHECK(crouch.onGround && approxEq(crouch.pos.z, 70.0, kSurfaceTol), "웅크린 점프 실패: z=%f", crouch.pos.z);
}

TEST("공중에서 웅크렸다 풀면 다리를 다시 내린다 (머리 높이 유지)") {
    Player p;
    p.pos = {0, 0, 1000};
    run(p, {}, DT, [](const Player&, int) { return Input{.crouch = true}; });
    const double headCrouched = p.pos.z + p.height(CFG);
    run(p, {}, DT);
    const double headStanding = p.pos.z + p.height(CFG);
    CHECK(!p.crouched, "일어서지 않음");
    // 한 틱 동안 떨어진 거리만큼만 차이 나야 한다
    CHECK(approxEq(headCrouched, headStanding, 1.0), "%.2f vs %.2f", headCrouched, headStanding);
}

// ---------------------------------------------------------------------------
// 벽점프 (월 바운스)
// ---------------------------------------------------------------------------

/// 면이 x=100 인 큰 벽 (+x 쪽이 벽 속). 벽 바깥 법선은 -x.
AABB bigWall() { return AABB::fromSize(100, -5000, -1000, 50, 10000, 3000); }

/// 공중에서 벽에 붙은 플레이어를 만든다: 벽 쪽으로 한 틱 밀어 접촉을 기록시킨다
Player airborneAgainstWall(Vec3 vel) {
    Player p;
    p.pos = {100 - CFG.hullHalfWidth - 0.2, 0, 500};
    p.vel = vel;
    run(p, {bigWall()}, DT);
    return p;
}

TEST("벽점프: 벽을 향해 점프한 뒤 벽에 닿아 다시 점프하면 벽 반대로 튕겨 나간다") {
    Player p = grounded({}, {CFG.walkSpeed, 0, 0});
    bool wallJumped = false;
    run(p, {floorBox(), bigWall()}, 0.8, [&](const Player& pl, int i) {
        const bool atWall = !pl.onGround && pl.wallContactTimer > 0.0 && !wallJumped;
        if (pl.wallJumped) wallJumped = true;
        // 벽에 닿기 전까지 W, 벽점프 순간 이후로는 입력 없음
        return Input{.forward = wallJumped ? 0.0 : 1.0, .jump = i == 0 || atWall};
    });
    CHECK(wallJumped, "벽점프가 일어나지 않음");
    CHECK(p.vel.x < -150, "vel.x=%.1f (벽 반대로 튕겨야 함)", p.vel.x);
    CHECK(p.pos.x < 100 - CFG.hullHalfWidth - 40, "x=%.1f", p.pos.x);
}

TEST("벽점프: 벽을 따라가던 속도는 유지하고 바깥·위쪽 속도가 더해진다") {
    Player p = airborneAgainstWall({100, 300, 0});
    CHECK(p.wallContactTimer > 0.0, "벽 접촉 기록 안 됨");
    run(p, {bigWall()}, DT, [](const Player&, int) { return Input{.jump = true}; });
    CHECK(p.wallJumped && p.wallJumpCount == 1, "wallJumped=%d count=%d", p.wallJumped, p.wallJumpCount);
    CHECK(approxEq(p.vel.x, -CFG.wallJumpPush, 1.0), "vel.x=%.1f", p.vel.x);
    CHECK(approxEq(p.vel.y, 300.0, 1.0), "vel.y=%.1f", p.vel.y);
    CHECK(approxEq(p.vel.z, CFG.wallJumpSpeed - CFG.gravity * DT, 1.0), "vel.z=%.1f", p.vel.z);
}

TEST("벽점프: 벽이 없으면 공중 점프(더블 점프)는 안 된다") {
    Player p;
    p.pos = {0, 0, 500};
    run(p, {}, DT, [](const Player&, int) { return Input{.jump = true}; });
    CHECK(!p.wallJumped && p.vel.z < 0.0, "vel.z=%.1f", p.vel.z);
}

TEST("벽점프: 벽에서 떨어진 직후 유예 시간 안에는 되고, 지나면 안 된다") {
    auto tryAfter = [](double seconds) {
        Player p = airborneAgainstWall({50, 0, 0});
        p.vel = {-100, 0, 0};  // 벽에서 멀어진다
        run(p, {bigWall()}, seconds);
        run(p, {bigWall()}, DT, [](const Player&, int) { return Input{.jump = true}; });
        return p.wallJumped;
    };
    CHECK(tryAfter(CFG.wallJumpGraceTime * 0.5), "유예 시간 안인데 실패");
    CHECK(!tryAfter(CFG.wallJumpGraceTime + 0.05), "유예 시간이 지났는데 성공");
}

TEST("벽점프: 체공 중 횟수 제한(maxWallJumps), 착지하면 초기화된다") {
    Player p = airborneAgainstWall({50, 0, 0});
    p.wallJumpCount = CFG.maxWallJumps;
    run(p, {bigWall()}, DT, [](const Player&, int) { return Input{.jump = true}; });
    CHECK(!p.wallJumped, "횟수를 넘었는데 벽점프함");

    Player q;
    q.pos = {0, 0, 10};
    q.wallJumpCount = CFG.maxWallJumps;
    run(q, {floorBox()}, 0.5);
    CHECK(q.onGround && q.wallJumpCount == 0, "onGround=%d count=%d", q.onGround, q.wallJumpCount);
}

TEST("벽점프: 바닥(완만한 면)은 벽으로 치지 않는다") {
    Player p;
    p.pos = {0, 0, 1};
    p.vel = {0, 0, -300};
    run(p, {floorBox()}, DT);
    CHECK(p.wallContactTimer == 0.0, "바닥을 벽으로 기록함");
}

// ---------------------------------------------------------------------------
// 기술 성공 판정 (game::MoveTracker)
// ---------------------------------------------------------------------------

/// run() 과 같지만 매 틱 MoveTracker 에 결과를 넣는다
game::MoveTracker runTracked(Player& p, const std::vector<AABB>& solids, double seconds,
                             const std::function<Input(const Player&, int)>& inputFn) {
    game::MoveTracker t;
    const BoxWorld world(solids);
    t.onTick(p, Input{}, 0.0, CFG);  // 시작 상태
    const int n = static_cast<int>(std::lround(seconds / DT));
    for (int i = 0; i < n; ++i) {
        const Input in = inputFn(p, i);
        tickPlayer(p, in, world, CFG, DT);
        t.onTick(p, in, DT * (i + 1), CFG);
    }
    return t;
}

Player sprinting(double speed = CFG.sprintSpeed) {
    Player p = grounded({}, {speed, 0, 0});
    p.sprinting = true;
    return p;
}

TEST("판정: 달리다 웅크리면 SLIDE 1회 (점프 슬라이드 아님)") {
    Player p = sprinting();
    const auto t = runTracked(p, {floorBox()}, 0.5, [](const Player&, int) { return Input{.forward = 1, .crouch = true}; });
    CHECK(t.count(game::Move::Slide) == 1 && t.count(game::Move::JumpSlide) == 0, "slide=%d jumpSlide=%d",
          t.count(game::Move::Slide), t.count(game::Move::JumpSlide));
}

TEST("판정: 슬라이드 중 점프하면 SLIDE JUMP") {
    Player p = sprinting();
    const auto t = runTracked(p, {floorBox()}, 0.3, [](const Player&, int i) {
        return Input{.forward = 1, .jump = i == 10, .crouch = true};
    });
    CHECK(t.count(game::Move::SlideJump) == 1, "slideJump=%d", t.count(game::Move::SlideJump));
    CHECK(t.count(game::Move::BunnyHop) == 0, "bhop=%d", t.count(game::Move::BunnyHop));
}

TEST("판정: 점프 후 공중에서 웅크린 채 착지하면 JUMP SLIDE") {
    Player p = sprinting();
    const auto t = runTracked(p, {floorBox()}, 1.2, [](const Player&, int i) {
        return Input{.forward = 1, .jump = i == 0, .crouch = i >= 10};
    });
    CHECK(t.count(game::Move::JumpSlide) == 1 && t.count(game::Move::Slide) == 0, "jumpSlide=%d slide=%d",
          t.count(game::Move::JumpSlide), t.count(game::Move::Slide));
}

TEST("판정: 착지 순간마다 점프하면 BHOP 이 연속으로 쌓인다") {
    Player p = sprinting();
    const auto t = runTracked(p, {floorBox()}, 3.0, [](const Player&, int i) { return Input{.jump = i % 2 == 0}; });
    CHECK(t.count(game::Move::BunnyHop) >= 2, "bhop=%d", t.count(game::Move::BunnyHop));
    CHECK(t.bhopChain() >= 2, "chain=%d", t.bhopChain());
}

TEST("판정: 땅에서 잠깐 멈췄다 점프하면 BHOP 이 아니다") {
    Player p = grounded();
    const auto t = runTracked(p, {floorBox()}, 3.0, [](const Player&, int i) { return Input{.jump = i % 60 == 0}; });
    CHECK(t.count(game::Move::BunnyHop) == 0, "bhop=%d", t.count(game::Move::BunnyHop));
}

TEST("판정: 공중에서 A/D + 시선 회전으로 빨라지면 AIR STRAFE") {
    Player p = sprinting();
    const auto t = runTracked(p, {floorBox()}, 1.0, [](const Player& pl, int i) {
        // 시선을 속도 방향에 맞춰 돌리면 D(오른쪽)가 항상 진행 방향에 수직 → 매 틱 가속
        return Input{.right = i == 0 ? 0.0 : 1.0, .jump = i == 0, .yaw = std::atan2(pl.vel.y, pl.vel.x)};
    });
    CHECK(t.count(game::Move::AirStrafe) == 1, "airStrafe=%d", t.count(game::Move::AirStrafe));
}

TEST("판정: 그냥 점프만 하면 AIR STRAFE 가 아니다") {
    Player p = sprinting();
    const auto t = runTracked(p, {floorBox()}, 1.0, [](const Player&, int i) { return Input{.forward = 1, .jump = i == 0}; });
    CHECK(t.count(game::Move::AirStrafe) == 0, "airStrafe=%d", t.count(game::Move::AirStrafe));
}

TEST("판정: 벽점프하면 WALL BOUNCE") {
    Player p = grounded({}, {CFG.walkSpeed, 0, 0});
    bool done = false;
    const auto t = runTracked(p, {floorBox(), bigWall()}, 0.8, [&](const Player& pl, int i) {
        const bool atWall = !pl.onGround && pl.wallContactTimer > 0.0 && !done;
        if (pl.wallJumped) done = true;
        return Input{.forward = done ? 0.0 : 1.0, .jump = i == 0 || atWall};
    });
    CHECK(t.count(game::Move::WallBounce) == 1, "wallBounce=%d", t.count(game::Move::WallBounce));
    CHECK(!t.events().empty() && t.events().back().move == game::Move::WallBounce, "events=%zu", t.events().size());
}

TEST("커맨드 목록: 8개 기술, 미구현 2개(탭 스트레이프·슈퍼글라이드) 표시") {
    const auto& g = game::moveGuides();
    int notInEngine = 0;
    for (std::size_t i = 0; i < g.size(); ++i) {
        CHECK(game::index(g[i].id) == i, "%s 순서가 enum 과 다름", g[i].name);
        CHECK(!g[i].steps.empty() && g[i].steps[0][0] != '\0', "%s 입력 순서 없음", g[i].name);
        if (!g[i].inEngine) ++notInEngine;
    }
    CHECK(notInEngine == 2 && !g[game::index(game::Move::TapStrafe)].inEngine &&
              !g[game::index(game::Move::Superglide)].inEngine, "notInEngine=%d", notInEngine);
}

// ---------------------------------------------------------------------------
// 가이드맵 (game/map.cpp): 각 레인을 목표 무빙으로 실제로 통과할 수 있는가
// ---------------------------------------------------------------------------

const game::TestMap& guideMap() {
    static const game::TestMap m = game::buildTestMap();
    return m;
}

/// 가이드맵 i 의 출발점에서 inputFn 대로 seconds 동안 달린다. lx = 레인 출발점 기준 x
struct LaneRun {
    Player p;
    game::MoveTracker t;
};
LaneRun runLane(int guide, double seconds, const std::function<Input(const Player&, double lx, int tick)>& inputFn) {
    const game::TestMap& m = guideMap();
    const BoxWorld world(m.solids(), m.ziplines);
    LaneRun r;
    r.p.pos = m.spawns[static_cast<std::size_t>(guide)].pos;
    r.p.onGround = true;
    const double x0 = r.p.pos.x + 60;  // 레인 출발점 (lx = 0)
    r.t.onTick(r.p, Input{}, 0.0, CFG);
    const int n = static_cast<int>(std::lround(seconds / DT));
    for (int i = 0; i < n; ++i) {
        const Input in = inputFn(r.p, r.p.pos.x - x0, i);
        tickPlayer(r.p, in, world, CFG, DT);
        r.t.onTick(r.p, in, DT * (i + 1), CFG);
    }
    return r;
}
double laneX(const LaneRun& r, int guide) { return r.p.pos.x - (guideMap().spawns[static_cast<std::size_t>(guide)].pos.x + 60); }

TEST("가이드맵: 11개 (슬라이드 ~ 수직 집라인, 줄로 뛰어들기, 슈퍼 점프, 집 크라우치)") {
    const game::TestMap& m = guideMap();
    const game::Move order[] = {game::Move::Slide,       game::Move::SlideJump, game::Move::JumpSlide,
                                game::Move::AirStrafe,   game::Move::BunnyHop,  game::Move::WallBounce,
                                game::Move::ZipJump,     game::Move::VerticalZip, game::Move::ZipEntry,
                                game::Move::ZipSuperJump, game::Move::ZipCrouch};
    CHECK(m.guides.size() == 11, "guides=%zu", m.guides.size());
    const BoxWorld world(m.solids());
    for (std::size_t i = 0; i < 11; ++i) {
        CHECK(m.guides[i].target == order[i], "guide %zu target", i);
        const game::SpawnPoint& s = m.spawns[i];
        CHECK(s.guide == static_cast<int>(i), "spawn %zu guide=%d", i, s.guide);
        CHECK(m.guideAt(s.pos) == static_cast<int>(i), "spawn %zu guideAt=%d", i, m.guideAt(s.pos));
        CHECK(world.isFree(s.pos, Hull{CFG.hullHalfWidth, CFG.standHeight}), "spawn %zu 이 벽 속", i);
    }
    CHECK(m.guideAt({0, 0, 0}) == -1, "테스트 구역이 가이드맵으로 판정됨");
}

TEST("가이드맵 슬라이드: 달리다 주황 띠에서 웅크리면 터널을 미끄러져 통과") {
    const LaneRun r = runLane(0, 7.0, [](const Player&, double lx, int i) {
        return Input{.forward = 1, .crouch = lx >= 700, .sprintToggle = i == 0};
    });
    CHECK(r.t.count(game::Move::Slide) == 1, "slide=%d", r.t.count(game::Move::Slide));
    CHECK(laneX(r, 0) > 1320, "터널 통과 못 함 lx=%.0f", laneX(r, 0));
}

TEST("가이드맵 슬라이드: 서서는 터널에 못 들어간다") {
    const LaneRun r = runLane(0, 6.0, [](const Player&, double, int i) { return Input{.forward = 1, .sprintToggle = i == 0}; });
    CHECK(laneX(r, 0) < 1000, "서서 터널 통과 lx=%.0f", laneX(r, 0));
}

TEST("가이드맵 슬라이드 점프: 슬라이드 점프는 금색에, 그냥 달리기 점프는 용암에 착지") {
    double landSlideJump = 0, landRunJump = 0;
    {
        bool air = false;
        const LaneRun r = runLane(1, 5.0, [&](const Player& pl, double lx, int i) {
            if (air && pl.onGround && landSlideJump == 0) landSlideJump = lx;
            air = !pl.onGround;
            return Input{.forward = 1, .jump = lx >= 810, .crouch = lx >= 700, .sprintToggle = i == 0};
        });
        CHECK(r.t.count(game::Move::SlideJump) >= 1, "slideJump=%d", r.t.count(game::Move::SlideJump));
    }
    {
        bool air = false;
        runLane(1, 5.0, [&](const Player& pl, double lx, int i) {
            if (air && pl.onGround && landRunJump == 0) landRunJump = lx;
            air = !pl.onGround;
            return Input{.forward = 1, .jump = lx >= 810, .sprintToggle = i == 0};
        });
    }
    CHECK(landSlideJump >= 1080, "슬라이드 점프 착지 lx=%.0f (금색 1080~)", landSlideJump);
    CHECK(landRunJump > 990 && landRunJump < 1080, "달리기 점프 착지 lx=%.0f (용암 990~1080)", landRunJump);
}

TEST("가이드맵 점프 슬라이드: 점프 후 공중에서 웅크리면 착지 슬라이드로 터널 통과") {
    const LaneRun r = runLane(2, 7.0, [](const Player& pl, double lx, int i) {
        return Input{.forward = 1, .jump = lx >= 720 && lx < 800, .crouch = lx >= 800 && !pl.onGround ? true : lx >= 900,
                     .sprintToggle = i == 0};
    });
    CHECK(r.t.count(game::Move::JumpSlide) == 1, "jumpSlide=%d slide=%d", r.t.count(game::Move::JumpSlide),
          r.t.count(game::Move::Slide));
    CHECK(laneX(r, 2) > 1600, "터널 통과 못 함 lx=%.0f", laneX(r, 2));
}

TEST("가이드맵 에어 스트레이프: 정면은 막혀 있고 왼쪽 틈으로는 지나갈 수 있다") {
    const game::TestMap& m = guideMap();
    const BoxWorld world(m.solids());
    const Hull hull{CFG.hullHalfWidth, CFG.standHeight};
    const double x0 = m.spawns[3].pos.x + 60;
    const double yLo = m.guides[3].region.min.y;
    CHECK(!world.isFree({x0 + 770, yLo + 300, 0}, hull), "레인 가운데가 막혀 있지 않음");
    CHECK(world.isFree({x0 + 770, yLo + 490, 0}, hull), "왼쪽 틈으로 지나갈 수 없음");
    // 직진하면 벽에 막힌다
    const LaneRun r = runLane(3, 4.0, [](const Player&, double lx, int i) {
        return Input{.forward = 1, .jump = lx >= 520, .sprintToggle = i == 0};
    });
    CHECK(laneX(r, 3) < 760, "직진으로 벽을 통과함 lx=%.0f", laneX(r, 3));
}

TEST("가이드맵 월 바운스: 벽에 닿아 점프하면 뒤로 튕겨 나온다") {
    bool bounced = false;
    const LaneRun r = runLane(5, 5.0, [&](const Player& pl, double lx, int i) {
        const bool atWall = !pl.onGround && pl.wallContactTimer > 0.0 && !bounced;
        if (pl.wallJumped) bounced = true;
        return Input{.forward = bounced ? 0.0 : 1.0, .jump = (lx >= 810 && lx < 880) || atWall,
                     .crouch = !bounced && lx >= 600 && lx < 880, .sprintToggle = i == 0};
    });
    CHECK(r.t.count(game::Move::WallBounce) == 1, "wallBounce=%d", r.t.count(game::Move::WallBounce));
    CHECK(laneX(r, 5) < 1000 - CFG.hullHalfWidth - 40, "튕겨 나오지 않음 lx=%.0f", laneX(r, 5));
}

// ---------------------------------------------------------------------------
// 집라인
// ---------------------------------------------------------------------------

Player standing() { return grounded({}, {}); }

/// 바닥 위 높이 h 에 x 방향으로 걸린 줄 하나
struct RopeWorld {
    BoxWorld world;
    explicit RopeWorld(double h, double x0 = 0, double x1 = 2000)
        : world({floorBox()}, {Zipline{{x0, 0, h}, {x1, 0, h}}}) {}
};

TEST("집라인: 서서는 못 잡고, 점프해서 E 를 누르면 잡는다") {
    const RopeWorld rw(200);
    Player p = standing();
    p.pos = {100, 0, 0};
    CHECK(findGrabbableZipline(p, rw.world, CFG) == -1, "서서 잡힘");
    for (int i = 0; i < 30 && !p.onZipline(); ++i) tickPlayer(p, Input{.jump = i == 0, .use = true}, rw.world, CFG, DT);
    CHECK(p.onZipline(), "점프해도 못 잡음 z=%.1f", p.pos.z);
    CHECK(std::abs(p.pos.z - (200 - CFG.ziplineHangHeight)) < 1e-6, "매달린 높이 z=%.1f", p.pos.z);
}

TEST("집라인: 바라보는 방향으로 타고 ziplineSpeed 까지 가속, 중력 없음") {
    const RopeWorld rw(150);
    Player p = standing();
    p.pos = {1000, 0, 0};
    p.yaw = std::numbers::pi;  // -x 를 본다
    tickPlayer(p, Input{.use = true, .yaw = std::numbers::pi}, rw.world, CFG, DT);
    CHECK(p.onZipline(), "못 잡음");
    for (int i = 0; i < 60; ++i) tickPlayer(p, Input{.yaw = std::numbers::pi}, rw.world, CFG, DT);
    CHECK(p.vel.x < 0 && std::abs(p.speed2D() - CFG.ziplineSpeed) < 1e-6, "vx=%.1f", p.vel.x);
    CHECK(std::abs(p.pos.z - (150 - CFG.ziplineHangHeight)) < 1e-6, "높이가 변함 z=%.1f", p.pos.z);
}

TEST("집라인 점프: 줄 속도를 그대로 들고 위로 뛰어내린다, 바로 다시 잡히지 않음") {
    const RopeWorld rw(150);
    Player p = standing();
    p.pos = {100, 0, 0};
    tickPlayer(p, Input{.use = true}, rw.world, CFG, DT);
    for (int i = 0; i < 60; ++i) tickPlayer(p, Input{.use = true}, rw.world, CFG, DT);
    tickPlayer(p, Input{.jump = true, .use = true}, rw.world, CFG, DT);
    CHECK(!p.onZipline() && p.zipEvent == ZipEvent::Jump, "점프로 안 내려짐");
    CHECK(std::abs(p.vel.x - CFG.ziplineSpeed) < 1e-6 && std::abs(p.vel.z - CFG.ziplineJumpSpeed) < 1e-6, "v=(%.1f, %.1f)",
          p.vel.x, p.vel.z);
    tickPlayer(p, Input{.use = true}, rw.world, CFG, DT);
    CHECK(!p.onZipline(), "점프 직후 다시 잡힘");
}

TEST("집라인: Ctrl 을 누른 순간 놓고 떨어진다, 줄 끝에서는 날아간다") {
    const RopeWorld rw(150, 0, 300);
    Player p = standing();
    p.pos = {100, 0, 0};
    tickPlayer(p, Input{.use = true}, rw.world, CFG, DT);
    tickPlayer(p, Input{.crouch = true}, rw.world, CFG, DT);
    CHECK(!p.onZipline() && p.zipEvent == ZipEvent::Drop, "Ctrl 로 안 내려짐");

    Player q = standing();
    q.pos = {100, 0, 0};
    tickPlayer(q, Input{.use = true}, rw.world, CFG, DT);
    bool ended = false;
    for (int i = 0; i < 120 && !ended; ++i) {
        tickPlayer(q, Input{}, rw.world, CFG, DT);
        ended = q.zipEvent == ZipEvent::End;
    }
    CHECK(ended && !q.onZipline() && q.vel.x > 300, "줄 끝 처리 ended=%d vx=%.1f", ended, q.vel.x);
}

TEST("수직 집라인: 위로 올라가 꼭대기에서 앞으로 밀려 턱 위에 선다") {
    // 높이 280 턱 (x 40~400), 그 앞 x=0 에 수직 줄
    const BoxWorld world({floorBox(), AABB::fromSize(40, -200, 0, 360, 400, 280)}, {Zipline{{0, 0, 10}, {0, 0, 390}}});
    Player p = standing();
    p.pos = {0, 0, 0};
    tickPlayer(p, Input{.use = true}, world, CFG, DT);
    CHECK(p.onZipline() && p.zipVertical, "수직 줄 못 잡음");
    bool top = false;
    for (int i = 0; i < 240; ++i) {
        tickPlayer(p, Input{}, world, CFG, DT);  // 손 놓고 있어도 꼭대기에서 앞으로 밀려 올라선다
        top = top || p.zipEvent == ZipEvent::TopExit;
    }
    CHECK(top, "꼭대기 도착 못 함");
    CHECK(p.onGround && std::abs(p.pos.z - 280) < 0.5 && p.pos.x > 40, "턱 위가 아님 pos=(%.1f, %.1f)", p.pos.x, p.pos.z);
}

TEST("집라인: 판정 - 집라인 점프 / 수직 집라인 이벤트") {
    const RopeWorld rw(150);
    game::MoveTracker t;
    Player p = standing();
    p.pos = {100, 0, 0};
    t.onTick(p, Input{}, 0.0, CFG);
    for (int i = 0; i < 40; ++i) {
        const Input in{.jump = i == 30, .use = i == 0};
        tickPlayer(p, in, rw.world, CFG, DT);
        t.onTick(p, in, DT * (i + 1), CFG);
    }
    CHECK(t.count(game::Move::ZipJump) == 1, "zipJump=%d", t.count(game::Move::ZipJump));
}

TEST("가이드맵 집라인 점프: 줄 끝 빨간 띠에서 점프하면 금색, 그냥 끝까지 가면 용암") {
    auto run = [](bool jumpOff) {
        double land = 0;
        bool air = false;
        bool rode = false;
        runLane(6, 8.0, [&](const Player& pl, double lx, int i) {
            rode = rode || pl.onZipline();
            if (rode && air && pl.onGround && land == 0) land = lx;
            air = !pl.onGround && !pl.onZipline();
            return Input{.forward = pl.onZipline() ? 0.0 : (rode ? 0.0 : 1.0),
                         .jump = (lx >= 400 && lx < 480 && !rode) || (jumpOff && pl.onZipline() && lx >= 1790),
                         .sprintToggle = i == 0,
                         .use = !rode};
        });
        return land;
    };
    const double withJump = run(true);
    const double noJump = run(false);
    CHECK(withJump >= 2180 && withJump <= 2600, "집라인 점프 착지 lx=%.0f (금색 2180~2600)", withJump);
    CHECK(noJump > 1900 && noJump < 2180, "끝까지 탄 착지 lx=%.0f (용암 1900~2180)", noJump);
}

TEST("가이드맵 수직 집라인: 줄을 잡고 올라가 턱 위 금색에 선다") {
    const LaneRun r = runLane(7, 6.0, [](const Player& pl, double lx, int i) {
        // 줄 아래(lx 545)까지 걸어가 E, 꼭대기에서 앞으로 밀려 턱 위에 서면 멈춘다
        const bool onLedge = pl.onGround && pl.pos.z > 270;
        const bool waitAtRope = pl.onGround && pl.pos.z < 1 && lx >= 545;
        (void)i;
        return Input{.forward = (onLedge || waitAtRope) ? 0.0 : 1.0, .use = lx >= 540 && !onLedge};
    });
    CHECK(r.t.count(game::Move::VerticalZip) == 1, "verticalZip=%d", r.t.count(game::Move::VerticalZip));
    CHECK(r.p.onGround && std::abs(r.p.pos.z - 280) < 0.5 && laneX(r, 7) > 600, "턱 위가 아님 lx=%.0f z=%.0f", laneX(r, 7),
          r.p.pos.z);
}

TEST("줄로 뛰어들기: 200 u/s 넘게 들어온 만큼 한 번 더 얹고, 천천히 줄어든다") {
    const RopeWorld rw(150);
    Player p = standing();
    p.pos = {100, 0, 0};
    p.vel = {420, 0, 0};
    p.onGround = false;
    tickPlayer(p, Input{.use = true}, rw.world, CFG, DT);
    CHECK(p.onZipline() && std::abs(p.zipSpeed - (420 + 220)) < 1e-6, "zipSpeed=%.1f", p.zipSpeed);
    for (int i = 0; i < 60; ++i) tickPlayer(p, Input{}, rw.world, CFG, DT);
    CHECK(std::abs(p.zipSpeed - (640 - CFG.ziplineOverspeedDecay)) < 1.0, "1초 뒤 zipSpeed=%.1f", p.zipSpeed);
}

TEST("슈퍼 점프: 잡고 0.1초 안에 점프하면 높이·시선 방향으로, 늦으면 보통 점프") {
    auto jumpAfter = [](int ticks) {
        const RopeWorld rw(150);
        Player p = standing();
        p.pos = {100, 0, 0};
        tickPlayer(p, Input{.use = true}, rw.world, CFG, DT);
        for (int i = 0; i < ticks; ++i) tickPlayer(p, Input{}, rw.world, CFG, DT);
        tickPlayer(p, Input{.jump = true}, rw.world, CFG, DT);
        return p;
    };
    const Player fast = jumpAfter(3);
    const Player late = jumpAfter(12);
    CHECK(fast.zipEvent == ZipEvent::SuperJump && std::abs(fast.vel.z - CFG.ziplineSuperJumpSpeed) < 1e-6, "fast vz=%.1f",
          fast.vel.z);
    CHECK(late.zipEvent == ZipEvent::Jump && std::abs(late.vel.z - CFG.ziplineJumpSpeed) < 1e-6, "late vz=%.1f", late.vel.z);
}

TEST("집라인: 방금 내린 줄만 잠깐 못 잡고, 다른 줄은 바로 잡는다") {
    const BoxWorld world({floorBox()}, {Zipline{{0, 0, 150}, {2000, 0, 150}}, Zipline{{0, 40, 150}, {2000, 40, 150}}});
    Player p = standing();
    p.pos = {100, 0, 0};
    tickPlayer(p, Input{.use = true}, world, CFG, DT);
    CHECK(p.zipline == 0, "첫 줄 zipline=%d", p.zipline);
    tickPlayer(p, Input{.crouch = true}, world, CFG, DT);
    tickPlayer(p, Input{.use = true}, world, CFG, DT);
    CHECK(p.zipline == 1, "옆 줄을 바로 못 잡음 zipline=%d", p.zipline);
}

/// 가이드맵 레인에서 줄을 탄 뒤 처음 착지한 lx
struct ZipRun {
    double land = 0;
    LaneRun r;
};
ZipRun runZipLane(int guide, double seconds,
                  const std::function<Input(const Player&, double lx, int tick, bool rode)>& inputFn) {
    ZipRun z;
    bool air = false;
    bool rode = false;
    z.r = runLane(guide, seconds, [&](const Player& pl, double lx, int i) {
        rode = rode || pl.onZipline();
        if (rode && air && pl.onGround && z.land == 0) z.land = lx;
        air = !pl.onGround && !pl.onZipline();
        return inputFn(pl, lx, i, rode);
    });
    return z;
}

TEST("가이드맵 줄로 뛰어들기: 슬라이드 점프로 잡으면 금색, 그냥 점프로 잡으면 용암 (끝에서 점프해도)") {
    auto run = [](bool slide, bool jumpAtEnd) {
        return runZipLane(8, 8.0, [=](const Player& pl, double lx, int i, bool rode) {
            return Input{.forward = rode ? 0.0 : 1.0,
                         .jump = (!rode && lx >= 610 && lx < 690) || (jumpAtEnd && pl.onZipline() && lx >= 1250),
                         .crouch = slide && !rode && lx >= 500,
                         .sprintToggle = i == 0,
                         .use = !rode};
        });
    };
    const ZipRun entry = run(true, false);
    const ZipRun plain = run(false, false);
    const ZipRun plainJump = run(false, true);
    CHECK(entry.r.t.count(game::Move::ZipEntry) == 1, "zipEntry=%d", entry.r.t.count(game::Move::ZipEntry));
    CHECK(entry.land >= 1820, "뛰어들기 착지 lx=%.0f (금색 1820~)", entry.land);
    CHECK(plain.land > 1300 && plain.land < 1820, "그냥 잡기 착지 lx=%.0f (용암)", plain.land);
    CHECK(plainJump.land > 1300 && plainJump.land < 1820, "그냥 잡고 끝에서 점프 착지 lx=%.0f (용암)", plainJump.land);
}

TEST("가이드맵 슈퍼 점프: 잡자마자 뛰면 발판 위, 늦게 뛰면 발판에 막힌다") {
    auto run = [](int delayTicks) {
        int grabbedAt = -1;
        return runZipLane(9, 6.0, [&](const Player& pl, double lx, int i, bool rode) {
            if (pl.onZipline() && grabbedAt < 0) grabbedAt = i;
            const bool jumpNow = grabbedAt >= 0 && i == grabbedAt + delayTicks;
            return Input{.forward = rode ? 0.0 : 1.0, .jump = (!rode && lx >= 1160 && lx < 1230) || jumpNow,
                         .sprintToggle = i == 0, .use = !rode};
        }).r;
    };
    const LaneRun fast = run(2);
    const LaneRun late = run(15);
    CHECK(fast.t.count(game::Move::ZipSuperJump) == 1, "superjump=%d", fast.t.count(game::Move::ZipSuperJump));
    CHECK(fast.p.onGround && std::abs(fast.p.pos.z - 200) < 0.5, "슈퍼 점프로 발판에 못 올라감 z=%.1f lx=%.0f", fast.p.pos.z,
          laneX(fast, 9));
    CHECK(late.p.pos.z < 1.0, "늦은 점프로 발판에 올라감 z=%.1f", late.p.pos.z);
}

TEST("가이드맵 집 크라우치: 칸 225u 앞에서 Ctrl 이면 금색 칸에 착지") {
    const ZipRun z = runZipLane(10, 6.0, [](const Player& pl, double lx, int i, bool rode) {
        return Input{.forward = rode ? 0.0 : 1.0, .jump = !rode && lx >= 410 && lx < 480,
                     .crouch = pl.onZipline() && lx >= 1700 - 225 + 75, .sprintToggle = i == 0, .use = !rode};
    });
    CHECK(z.r.t.count(game::Move::ZipCrouch) == 1, "zipCrouch=%d", z.r.t.count(game::Move::ZipCrouch));
    CHECK(z.land >= 1700 && z.land <= 1850, "착지 lx=%.0f (금색 1700~1850)", z.land);
}

TEST("판정: 가이드맵 목표와 같은 무빙이면 isTarget, 다르면 아님") {
    game::MoveTracker t;
    Player p = sprinting();
    const BoxWorld world({floorBox()});
    t.onTick(p, Input{}, 0.0, CFG);
    for (int i = 0; i < 20; ++i) {
        const Input in{.forward = 1, .jump = i == 10, .crouch = true};
        tickPlayer(p, in, world, CFG, DT);
        t.onTick(p, in, DT * (i + 1), CFG);
    }
    const double now = DT * 20;
    const game::Move slideJump = game::Move::SlideJump;
    const game::Move wall = game::Move::WallBounce;
    const game::Judgement good = game::judgeLatest(t, &slideJump, now);
    const game::Judgement bad = game::judgeLatest(t, &wall, now);
    const game::Judgement free = game::judgeLatest(t, nullptr, now);
    CHECK(good.active && good.isTarget && good.event->move == game::Move::SlideJump, "good");
    CHECK(bad.active && !bad.isTarget, "bad");
    CHECK(free.active && !free.onGuide, "free");
    CHECK(!game::judgeLatest(t, &slideJump, now + game::kJudgementTime + 0.1).active, "시간이 지나도 표시됨");
}

}  // namespace

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    int passed = 0;
    for (const TestCase& t : registry()) {
        try {
            t.fn();
            ++passed;
            std::printf("PASS  %s\n", t.name);
        } catch (const Failure& f) {
            std::printf("FAIL  %s\n      -> %s\n", t.name, f.msg.c_str());
        }
    }
    std::printf("\n%d/%zu passed\n", passed, registry().size());
    return passed == static_cast<int>(registry().size()) ? 0 : 1;
}
