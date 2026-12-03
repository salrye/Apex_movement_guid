// 그래픽 샌드박스: 엔진(movephys)을 1인칭으로 직접 조작해 본다.
// 렌더링/입력만 담당하고, 물리는 전부 엔진의 고정 틱(60Hz)에서 계산된다.
//
// 좌표 변환: 엔진은 z-up(인치 단위), raylib 는 y-up(미터 단위)
//   raylib(x, y, z) = (engine.x, engine.z, -engine.y) * 0.0254
#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

#include "map.hpp"
#include "movephys/simulation.hpp"

using movephys::AABB;
using movephys::Input;
using movephys::MovementConfig;
using movephys::Player;
using movephys::Simulation;
using movephys::Vec3;

namespace {

constexpr double kUnitToMeter = 0.0254;
constexpr double kStandEye = 64.0;   // 선 자세 눈높이 (키 72)
constexpr double kCrouchEye = 40.0;  // 앉은 자세 눈높이 (키 48)
constexpr double kMouseSensitivity = 0.0022;  // 라디안 / 픽셀
constexpr double kMaxPitch = 89.0 * std::numbers::pi / 180.0;

float f(double v) { return static_cast<float>(v); }

Vector3 toRl(const Vec3& v) {
    return {f(v.x * kUnitToMeter), f(v.z * kUnitToMeter), f(-v.y * kUnitToMeter)};
}

Color toColor(game::Rgba c) { return {c.r, c.g, c.b, c.a}; }

Vec3 lookDir(double yaw, double pitch) {
    const double cp = std::cos(pitch);
    return {cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch)};
}

void drawBox(const AABB& b, Color fill, Color edge) {
    const Vector3 lo = toRl(b.min);
    const Vector3 hi = toRl(b.max);
    const Vector3 center{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    const Vector3 size{std::abs(hi.x - lo.x), std::abs(hi.y - lo.y), std::abs(hi.z - lo.z)};
    DrawCubeV(center, size, fill);
    DrawCubeWiresV(center, size, edge);
}

Color darker(Color c) {
    return {static_cast<unsigned char>(c.r / 2), static_cast<unsigned char>(c.g / 2),
            static_cast<unsigned char>(c.b / 2), 255};
}

const char* stateText(const Player& p) {
    if (p.sliding) return "SLIDE";
    if (!p.onGround) return p.crouched ? "AIR (crouch)" : "AIR";
    return p.crouched ? "CROUCH" : "GROUND";
}

Color stateColor(const Player& p) {
    if (p.sliding) return ORANGE;
    if (!p.onGround) return SKYBLUE;
    return p.crouched ? YELLOW : LIGHTGRAY;
}

/// 최근 5초(300틱) 수평 속도 그래프
class SpeedGraph {
public:
    void push(double speed) {
        samples_[head_] = f(speed);
        head_ = (head_ + 1) % samples_.size();
    }
    void clear() { samples_.fill(0.0f); }

    void draw(float x, float y, float w, float h, const MovementConfig& cfg) const {
        DrawRectangleRec({x, y, w, h}, {0, 0, 0, 150});
        const float top = std::max(600.0f, *std::max_element(samples_.begin(), samples_.end()) * 1.1f);
        auto yOf = [&](double v) { return y + h - f(v) / top * h; };

        // 기준선: 걷기 / 전력질주 최고 속도
        DrawLineV({x, yOf(cfg.walkSpeed)}, {x + w, yOf(cfg.walkSpeed)}, {120, 120, 120, 160});
        DrawLineV({x, yOf(cfg.sprintSpeed)}, {x + w, yOf(cfg.sprintSpeed)}, {200, 200, 120, 160});
        DrawText("walk", static_cast<int>(x + w - 40), static_cast<int>(yOf(cfg.walkSpeed)) - 14, 12, GRAY);
        DrawText("sprint", static_cast<int>(x + w - 48), static_cast<int>(yOf(cfg.sprintSpeed)) - 14, 12, {200, 200, 120, 255});

        const std::size_t n = samples_.size();
        for (std::size_t i = 1; i < n; ++i) {
            const float a = samples_[(head_ + i - 1) % n];
            const float b = samples_[(head_ + i) % n];
            const float xa = x + w * f(static_cast<double>(i - 1) / static_cast<double>(n - 1));
            const float xb = x + w * f(static_cast<double>(i) / static_cast<double>(n - 1));
            DrawLineEx({xa, yOf(a)}, {xb, yOf(b)}, 2.0f, GREEN);
        }
        DrawText("speed (last 5s)", static_cast<int>(x) + 6, static_cast<int>(y) + 4, 14, LIGHTGRAY);
    }

private:
    std::array<float, 300> samples_{};
    std::size_t head_ = 0;
};

void drawHelp(int x, int y, const game::TestMap& map) {
    static const char* lines[] = {
        "WASD        move",
        "Mouse       look",
        "Shift       sprint (hold)",
        "Space/Wheel jump (wheel = bhop)",
        "Ctrl / C    crouch, slide when fast",
        "",
        "R           respawn here",
        "P           pause,  N = step 1 tick",
        "T           slow motion x0.25",
        "V           1st / 3rd person",
        "Esc         release mouse (click = capture)",
        "F1          hide help",
        "",
        "Areas:",
    };
    const int lineH = 20;
    const int count = static_cast<int>(std::size(lines)) + static_cast<int>(map.spawns.size());
    DrawRectangle(x - 10, y - 10, 360, count * lineH + 20, {0, 0, 0, 160});
    int row = 0;
    for (const char* line : lines) DrawText(line, x, y + lineH * row++, 16, RAYWHITE);
    char buf[96];
    for (std::size_t i = 0; i < map.spawns.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%zu           %s", i + 1, map.spawns[i].name.c_str());
        DrawText(buf, x, y + lineH * row++, 16, SKYBLUE);
    }
}

}  // namespace

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "MovePhys - movement sandbox");
    SetExitKey(KEY_NULL);  // Esc 는 마우스 해제용으로 쓴다. 종료는 창 닫기
    DisableCursor();
    bool mouseCaptured = true;

    const game::TestMap map = game::buildTestMap();
    const MovementConfig cfg;
    const double dt = cfg.dt();

    std::size_t spawnIndex = 0;
    Simulation sim(cfg, map.solids(), map.spawns[spawnIndex].pos);
    double yaw = map.spawns[spawnIndex].yaw;
    double pitch = 0.0;

    double accumulator = 0.0;
    double timeScale = 1.0;
    bool paused = false;
    bool thirdPerson = false;
    bool showHelp = true;
    bool pendingJump = false;  // 프레임 사이에 들어온 점프(특히 휠)를 다음 틱까지 기억
    double eyeOffset = kStandEye;
    double peakSpeed = 0.0;
    SpeedGraph graph;

    auto respawn = [&](std::size_t index) {
        spawnIndex = index;
        sim.respawn(map.spawns[index].pos);
        yaw = map.spawns[index].yaw;
        pitch = 0.0;
        accumulator = 0.0;
        peakSpeed = 0.0;
        eyeOffset = kStandEye;
        graph.clear();
    };

    while (!WindowShouldClose()) {
        const double frameTime = std::min(static_cast<double>(GetFrameTime()), 0.25);

        // ---- 입력 ----
        if (mouseCaptured && IsKeyPressed(KEY_ESCAPE)) {
            EnableCursor();
            mouseCaptured = false;
        } else if (!mouseCaptured && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            DisableCursor();
            mouseCaptured = true;
        }
        if (mouseCaptured) {
            const Vector2 md = GetMouseDelta();
            yaw -= md.x * kMouseSensitivity;
            pitch = std::clamp(pitch - md.y * kMouseSensitivity, -kMaxPitch, kMaxPitch);
            if (GetMouseWheelMove() != 0.0f) pendingJump = true;
        }
        if (IsKeyPressed(KEY_SPACE)) pendingJump = true;

        if (IsKeyPressed(KEY_R)) respawn(spawnIndex);
        for (std::size_t i = 0; i < map.spawns.size() && i < 9; ++i) {
            if (IsKeyPressed(KEY_ONE + static_cast<int>(i))) respawn(i);
        }
        if (IsKeyPressed(KEY_P)) paused = !paused;
        if (IsKeyPressed(KEY_T)) timeScale = timeScale == 1.0 ? 0.25 : 1.0;
        if (IsKeyPressed(KEY_V)) thirdPerson = !thirdPerson;
        if (IsKeyPressed(KEY_F1)) showHelp = !showHelp;

        Input in;
        in.forward = (IsKeyDown(KEY_W) ? 1.0 : 0.0) - (IsKeyDown(KEY_S) ? 1.0 : 0.0);
        in.right = (IsKeyDown(KEY_D) ? 1.0 : 0.0) - (IsKeyDown(KEY_A) ? 1.0 : 0.0);
        in.crouch = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_C);
        in.sprint = IsKeyDown(KEY_LEFT_SHIFT);
        in.yaw = yaw;
        const bool jumpHeld = IsKeyDown(KEY_SPACE);

        // ---- 고정 틱 물리 ----
        if (!paused) accumulator += frameTime * timeScale;
        if (paused && IsKeyPressed(KEY_N)) accumulator += dt;
        while (accumulator >= dt) {
            Input tickInput = in;
            tickInput.jump = jumpHeld || pendingJump;
            pendingJump = false;
            sim.tick(tickInput);
            accumulator -= dt;

            const double speed = sim.player().speed2D();
            graph.push(speed);
            peakSpeed = std::max(peakSpeed, speed);
        }
        const double alpha = accumulator / dt;

        // ---- 카메라 ----
        const Player& p = sim.player();
        const Vec3 feet = sim.interpolatedPos(alpha);
        const double eyeTarget = p.crouched ? kCrouchEye : kStandEye;
        // 지상에서는 눈높이를 부드럽게, 공중 웅크리기는 발이 올라가므로 즉시 맞춘다
        eyeOffset = p.onGround ? eyeOffset + (eyeTarget - eyeOffset) * std::min(1.0, 15.0 * frameTime) : eyeTarget;
        const Vec3 eye = feet + Vec3{0, 0, eyeOffset};
        const Vec3 dir = lookDir(yaw, pitch);

        Camera3D cam{};
        cam.up = {0.0f, 1.0f, 0.0f};
        cam.fovy = 75.0f;
        cam.projection = CAMERA_PERSPECTIVE;
        if (thirdPerson) {
            cam.position = toRl(eye - dir * 160.0 + Vec3{0, 0, 30});
            cam.target = toRl(eye);
        } else {
            cam.position = toRl(eye);
            cam.target = toRl(eye + dir * 100.0);
        }

        // ---- 그리기 ----
        BeginDrawing();
        ClearBackground({18, 20, 26, 255});

        BeginMode3D(cam);
        DrawPlane({0.0f, -0.01f, 0.0f}, {f(8192 * kUnitToMeter), f(8192 * kUnitToMeter)}, {40, 44, 52, 255});
        DrawGrid(64, f(128 * kUnitToMeter));  // 한 칸 = 128u
        for (const game::MapBlock& b : map.blocks) {
            if (b.kind == game::BlockKind::Floor) continue;
            const Color c = toColor(b.color);
            drawBox(b.box, c, darker(c));
        }
        if (thirdPerson) {
            const AABB hull = movephys::playerBox(feet, cfg.hullHalfWidth, p.height(cfg));
            DrawCubeWiresV(toRl((hull.min + hull.max) * 0.5),
                           {f(2 * cfg.hullHalfWidth * kUnitToMeter), f(p.height(cfg) * kUnitToMeter),
                            f(2 * cfg.hullHalfWidth * kUnitToMeter)},
                           stateColor(p));
            // 속도 벡터 (0.25초 뒤 위치)
            const Vec3 mid = feet + Vec3{0, 0, p.height(cfg) * 0.5};
            DrawLine3D(toRl(mid), toRl(mid + p.vel * 0.25), RED);
        }
        EndMode3D();

        // HUD
        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        char buf[128];
        const double speed = p.speed2D();
        std::snprintf(buf, sizeof buf, "%.0f u/s", speed);
        DrawText(buf, 24, 20, 48, RAYWHITE);
        std::snprintf(buf, sizeof buf, "%.1f km/h    peak %.0f u/s", speed * kUnitToMeter * 3.6, peakSpeed);
        DrawText(buf, 24, 72, 20, LIGHTGRAY);
        DrawText(stateText(p), 24, 100, 28, stateColor(p));

        const float barW = 220.0f;
        if (p.slideBoostTimer <= 0.0) {
            DrawRectangleRec({24, 140, barW, 8}, GREEN);
            DrawText("slide boost ready", 24, 152, 16, GREEN);
        } else {
            const double ready = 1.0 - p.slideBoostTimer / cfg.slideBoostCooldown;
            DrawRectangleRec({24, 140, barW, 8}, {60, 60, 60, 255});
            DrawRectangleRec({24, 140, barW * f(ready), 8}, ORANGE);
            std::snprintf(buf, sizeof buf, "slide boost %.1fs", p.slideBoostTimer);
            DrawText(buf, 24, 152, 16, ORANGE);
        }
        std::snprintf(buf, sizeof buf, "pos %.0f %.0f %.0f   area: %s", p.pos.x, p.pos.y, p.pos.z,
                      map.spawns[spawnIndex].name.c_str());
        DrawText(buf, 24, 176, 16, GRAY);

        std::snprintf(buf, sizeof buf, "%d fps  |  %.0f Hz physics", GetFPS(), cfg.tickRate);
        DrawText(buf, sw - MeasureText(buf, 16) - 20, 20, 16, GRAY);
        int flagY = 44;
        auto flag = [&](const char* text, Color c) {
            DrawText(text, sw - MeasureText(text, 20) - 20, flagY, 20, c);
            flagY += 26;
        };
        if (paused) flag("PAUSED  (N: step)", RED);
        if (timeScale != 1.0) flag("SLOW x0.25", ORANGE);
        if (thirdPerson) flag("3RD PERSON", SKYBLUE);

        graph.draw(24.0f, f(sh - 150), 420.0f, 126.0f, cfg);
        if (showHelp) drawHelp(sw - 360, 140, map);
        if (!thirdPerson) DrawCircle(sw / 2, sh / 2, 2.5f, RAYWHITE);
        if (!mouseCaptured) {
            const char* msg = "Click to capture mouse";
            DrawText(msg, (sw - MeasureText(msg, 28)) / 2, sh / 2 + 30, 28, YELLOW);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
