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

AABB floorBox() { return AABB::fromSize(-5000, -5000, -50, 10000, 10000, 50); }  // 윗면 z=0

/// seconds 동안 틱을 돌린다. inputFn(player, tickIndex) 로 매 틱 입력을 만든다.
void run(Player& p, const std::vector<AABB>& solids, double seconds,
         const std::function<Input(const Player&, int)>& inputFn = nullptr) {
    const int n = static_cast<int>(std::lround(seconds / DT));
    for (int i = 0; i < n; ++i) tickPlayer(p, inputFn ? inputFn(p, i) : Input{}, solids, CFG, DT);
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
    CHECK(p.pos.z == 0.0, "z=%f", p.pos.z);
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

TEST("전력질주는 sprintSpeed 에 도달한다") {
    Player p = grounded();
    run(p, {floorBox()}, 2.0, [](const Player&, int) { return Input{.forward = 1, .sprint = true}; });
    CHECK(approxEq(p.speed2D(), CFG.sprintSpeed, 1.0), "speed=%f", p.speed2D());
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
    CHECK(p.onGround && p.pos.z == 0.0, "z=%f", p.pos.z);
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
    CHECK(p.pos.x == 100 - CFG.hullHalfWidth, "x=%f", p.pos.x);
    CHECK(p.vel.x == 0.0, "vel.x=%f", p.vel.x);
}

TEST("벽에 비스듬히 부딪히면 벽을 따라 미끄러진다") {
    const AABB wall = AABB::fromSize(100, -5000, 0, 20, 10000, 200);
    Player p = grounded();
    run(p, {floorBox(), wall}, 2.0, [](const Player&, int) {
        return Input{.forward = 1, .yaw = std::numbers::pi / 4};
    });
    CHECK(p.pos.x == 100 - CFG.hullHalfWidth, "x=%f", p.pos.x);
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
    CHECK(p.onGround && p.pos.z == 48.0, "z=%f onGround=%d", p.pos.z, p.onGround);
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
    CHECK(p.onGround && p.pos.z == 48.0, "z=%f onGround=%d", p.pos.z, p.onGround);
    CHECK(p.pos.x > 200, "x=%.1f", p.pos.x);
}

TEST("계단: stepHeight 보다 높은 턱은 걸어서 못 올라간다") {
    const AABB ledge = AABB::fromSize(60, -200, 0, 400, 400, CFG.stepHeight + 6);
    Player p = grounded();
    run(p, {floorBox(), ledge}, 1.0, [](const Player&, int) { return Input{.forward = 1}; });
    CHECK(p.pos.z == 0.0 && p.pos.x == 60 - CFG.hullHalfWidth, "x=%f z=%f", p.pos.x, p.pos.z);
}

TEST("계단: 내려갈 때 공중에 뜨지 않고 바닥에 붙어 있다") {
    Player p = grounded({500, 0, 48});
    int airborneTicks = 0;
    run(p, stairsWorld(), 3.0, [&](const Player& pl, int) {
        if (!pl.onGround) ++airborneTicks;
        return Input{.forward = 1, .yaw = std::numbers::pi};
    });
    CHECK(airborneTicks == 0, "airborne ticks=%d", airborneTicks);
    CHECK(p.pos.z == 0.0 && p.pos.x < 0, "x=%.1f z=%f", p.pos.x, p.pos.z);
}

TEST("초고속(6000u/s)에서도 얇은 벽(4u)을 뚫지 않는다") {
    const AABB thin = AABB::fromSize(200, -500, 0, 4, 1000, 200);
    Player p = grounded({}, {6000, 0, 0});  // 한 틱에 100u 이동
    run(p, {floorBox(), thin}, 0.2);
    CHECK(p.pos.x == 200 - CFG.hullHalfWidth, "x=%f", p.pos.x);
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
    CHECK(normal.pos.z == 0.0, "일반 점프가 올라감: z=%f", normal.pos.z);
    CHECK(crouch.onGround && crouch.pos.z == 70.0, "웅크린 점프 실패: z=%f", crouch.pos.z);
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
