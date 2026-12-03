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

/// 최근 5초 수평 속도 그래프. 틱 속도와 상관없이 초당 60개씩 기록한다.
constexpr double kGraphInterval = 1.0 / 60.0;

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
        "W / Wheel up        forward (wheel = 1 tick)",
        "S                   back",
        "A                   left",
        "D                   right",
        "Mouse               look",
        "Shift               sprint (press once = on/off)",
        "                    (jump / crouch / stop = off)",
        "Space / Wheel down  jump (wheel = bhop)",
        "  ...at a wall      wall jump (in air)",
        "Ctrl                crouch, slide when fast",
        "",
        "R                   respawn here",
        "P                   pause,  N = step 1 tick",
        "T                   slow motion x0.25",
        "V                   1st / 3rd person",
        "Esc                 menu (tick rate / quit)",
        "F1                  hide help",
        "",
        "Areas:",
    };
    const int lineH = 20;
    const int count = static_cast<int>(std::size(lines)) + static_cast<int>(map.spawns.size());
    DrawRectangle(x - 10, y - 10, 420, count * lineH + 20, {0, 0, 0, 160});
    int row = 0;
    for (const char* line : lines) DrawText(line, x, y + lineH * row++, 16, RAYWHITE);
    char buf[96];
    for (std::size_t i = 0; i < map.spawns.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%zu                   %s", i + 1, map.spawns[i].name.c_str());
        DrawText(buf, x, y + lineH * row++, 16, SKYBLUE);
    }
}

// ---------------------------------------------------------------------------
// Esc 메뉴: 계속하기 / 물리 틱 속도 / 종료
// ---------------------------------------------------------------------------

constexpr std::array<double, 5> kTickRates{60.0, 120.0, 144.0, 200.0, 240.0};

enum class MenuAction { None, Resume, Quit, SetTickRate };

struct PauseMenu {
    bool open = false;
    int selected = 0;            // 0 = Resume, 1 = Tick rate, 2 = Quit
    std::size_t rateIndex = 0;   // kTickRates 의 현재 선택
};

/// 입력 처리와 그리기가 같은 위치를 쓰도록 버튼 배치를 한 곳에서 계산한다
struct MenuLayout {
    Rectangle panel;
    Rectangle resume;
    std::array<Rectangle, kTickRates.size()> rates;
    Rectangle quit;
};

MenuLayout menuLayout(int screenW, int screenH) {
    MenuLayout l{};
    const float pw = 520.0f;
    const float ph = 340.0f;
    const float px = (f(screenW) - pw) * 0.5f;
    const float py = (f(screenH) - ph) * 0.5f;
    l.panel = {px, py, pw, ph};
    l.resume = {px + 40, py + 76, pw - 80, 44};
    const float gap = 8.0f;
    const float rw = (pw - 80 - gap * f(kTickRates.size() - 1)) / f(kTickRates.size());
    for (std::size_t i = 0; i < kTickRates.size(); ++i) {
        l.rates[i] = {px + 40 + static_cast<float>(i) * (rw + gap), py + 172, rw, 40};
    }
    l.quit = {px + 40, py + 240, pw - 80, 44};
    return l;
}

MenuAction updateMenu(PauseMenu& m, const MenuLayout& l) {
    // 키보드: 위/아래 = 항목 선택, 좌/우 = 틱 속도 변경, Enter = 실행
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) m.selected = (m.selected + 2) % 3;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) m.selected = (m.selected + 1) % 3;
    if (m.selected == 1) {
        if ((IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) && m.rateIndex > 0) {
            --m.rateIndex;
            return MenuAction::SetTickRate;
        }
        if ((IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) && m.rateIndex + 1 < kTickRates.size()) {
            ++m.rateIndex;
            return MenuAction::SetTickRate;
        }
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        if (m.selected == 0) return MenuAction::Resume;
        if (m.selected == 2) return MenuAction::Quit;
    }

    // 마우스: 올리면 선택, 클릭하면 실행
    const Vector2 mouse = GetMousePosition();
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (CheckCollisionPointRec(mouse, l.resume)) {
        m.selected = 0;
        if (click) return MenuAction::Resume;
    }
    for (std::size_t i = 0; i < l.rates.size(); ++i) {
        if (!CheckCollisionPointRec(mouse, l.rates[i])) continue;
        m.selected = 1;
        if (click && m.rateIndex != i) {
            m.rateIndex = i;
            return MenuAction::SetTickRate;
        }
    }
    if (CheckCollisionPointRec(mouse, l.quit)) {
        m.selected = 2;
        if (click) return MenuAction::Quit;
    }
    return MenuAction::None;
}

void drawButton(Rectangle r, const char* label, bool highlighted, Color fill, int fontSize = 22) {
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, highlighted ? 3.0f : 1.0f, highlighted ? RAYWHITE : Color{90, 95, 110, 255});
    const int tw = MeasureText(label, fontSize);
    DrawText(label, static_cast<int>(r.x + (r.width - f(tw)) * 0.5f),
             static_cast<int>(r.y + (r.height - f(fontSize)) * 0.5f), fontSize, RAYWHITE);
}

void drawMenu(const PauseMenu& m, const MenuLayout& l) {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {0, 0, 0, 150});
    DrawRectangleRec(l.panel, {24, 26, 34, 245});
    DrawRectangleLinesEx(l.panel, 2.0f, {90, 95, 110, 255});

    const char* title = "MENU";
    DrawText(title, static_cast<int>(l.panel.x + (l.panel.width - f(MeasureText(title, 32))) * 0.5f),
             static_cast<int>(l.panel.y) + 22, 32, RAYWHITE);

    const Color normal{45, 48, 60, 255};
    const Color active{50, 120, 70, 255};
    drawButton(l.resume, "Resume", m.selected == 0, normal);

    DrawText("Physics tick rate", static_cast<int>(l.rates[0].x), static_cast<int>(l.rates[0].y) - 26, 18,
             m.selected == 1 ? RAYWHITE : LIGHTGRAY);
    char buf[16];
    for (std::size_t i = 0; i < kTickRates.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%.0f Hz", kTickRates[i]);
        drawButton(l.rates[i], buf, m.selected == 1 && i == m.rateIndex, i == m.rateIndex ? active : normal, 18);
    }

    drawButton(l.quit, "Quit", m.selected == 2, {110, 40, 40, 255});

    const char* hint = "Esc: resume   Up/Down: select   Left/Right: tick rate   Enter: confirm";
    DrawText(hint, static_cast<int>(l.panel.x + (l.panel.width - f(MeasureText(hint, 14))) * 0.5f),
             static_cast<int>(l.panel.y + l.panel.height) - 26, 14, GRAY);
}

}  // namespace

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "MovePhys - movement sandbox");
    SetExitKey(KEY_NULL);  // Esc 는 메뉴용. 종료는 메뉴의 Quit 또는 창 닫기
    DisableCursor();
    bool mouseCaptured = true;

    const game::TestMap map = game::buildTestMap();
    const MovementConfig cfg;

    std::size_t spawnIndex = 0;
    Simulation sim(cfg, map.solids(), map.spawns[spawnIndex].pos);
    double dt = sim.config().dt();  // 메뉴에서 틱 속도를 바꾸면 갱신
    PauseMenu menu;
    bool quit = false;
    double graphTimer = 0.0;
    double yaw = map.spawns[spawnIndex].yaw;
    double pitch = 0.0;

    double accumulator = 0.0;
    double timeScale = 1.0;
    bool paused = false;
    bool thirdPerson = false;
    bool showHelp = true;
    // 프레임 사이에 들어온 "누른 순간" 입력을 다음 틱까지 기억 (프레임이 틱보다 빠르면 놓칠 수 있으므로)
    bool pendingJump = false;           // 점프 (특히 휠 다운)
    bool pendingForward = false;        // 휠 업: 다음 한 틱 동안 전진 입력
    bool pendingSprintToggle = false;   // 달리기 토글 (Shift). 켜짐/꺼짐 상태 자체는 엔진(Player::sprinting)이 관리
    double eyeOffset = kStandEye;
    double peakSpeed = 0.0;
    double wallJumpFlash = 0.0;  // 벽점프 직후 HUD 에 "WALL JUMP" 를 잠깐 띄우는 시간(초)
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

    auto setMenuOpen = [&](bool open) {
        menu.open = open;
        if (open) {
            menu.selected = 0;
            EnableCursor();
            mouseCaptured = false;
        } else {
            DisableCursor();
            mouseCaptured = true;
            GetMouseDelta();  // 메뉴에서 움직인 마우스 이동량이 시선에 반영되지 않게 버린다
        }
    };

    while (!quit && !WindowShouldClose()) {
        const double frameTime = std::min(static_cast<double>(GetFrameTime()), 0.25);

        // ---- 메뉴 ----
        if (IsKeyPressed(KEY_ESCAPE)) {
            setMenuOpen(!menu.open);
        } else if (menu.open) {
            switch (updateMenu(menu, menuLayout(GetScreenWidth(), GetScreenHeight()))) {
                case MenuAction::Resume: setMenuOpen(false); break;
                case MenuAction::Quit: quit = true; break;
                case MenuAction::SetTickRate:
                    sim.setTickRate(kTickRates[menu.rateIndex]);
                    dt = sim.config().dt();
                    accumulator = 0.0;
                    break;
                case MenuAction::None: break;
            }
        } else if (!mouseCaptured && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            // 창 밖으로 포커스가 나갔다 돌아온 경우 등: 클릭하면 다시 마우스를 잡는다
            DisableCursor();
            mouseCaptured = true;
        }
        const bool playing = !menu.open;  // 메뉴가 열려 있으면 게임 입력과 물리를 멈춘다

        // ---- 게임 입력 ----
        if (playing && mouseCaptured) {
            const Vector2 md = GetMouseDelta();
            yaw -= md.x * kMouseSensitivity;
            pitch = std::clamp(pitch - md.y * kMouseSensitivity, -kMaxPitch, kMaxPitch);
            // 휠 업 = 전진 한 틱 (탭 스트레이프용), 휠 다운 = 점프 (버니합용)
            const float wheel = GetMouseWheelMove();
            if (wheel > 0.0f) pendingForward = true;
            if (wheel < 0.0f) pendingJump = true;
        }
        Input in;
        in.yaw = yaw;
        bool jumpHeld = false;
        if (playing) {
            if (IsKeyPressed(KEY_SPACE)) pendingJump = true;
            if (IsKeyPressed(KEY_R)) respawn(spawnIndex);
            for (std::size_t i = 0; i < map.spawns.size() && i < 9; ++i) {
                if (IsKeyPressed(KEY_ONE + static_cast<int>(i))) respawn(i);
            }
            if (IsKeyPressed(KEY_P)) paused = !paused;
            if (IsKeyPressed(KEY_T)) timeScale = timeScale == 1.0 ? 0.25 : 1.0;
            if (IsKeyPressed(KEY_V)) thirdPerson = !thirdPerson;
            if (IsKeyPressed(KEY_F1)) showHelp = !showHelp;

            in.forward = (IsKeyDown(KEY_W) ? 1.0 : 0.0) - (IsKeyDown(KEY_S) ? 1.0 : 0.0);
            in.right = (IsKeyDown(KEY_D) ? 1.0 : 0.0) - (IsKeyDown(KEY_A) ? 1.0 : 0.0);
            in.crouch = IsKeyDown(KEY_LEFT_CONTROL);
            if (IsKeyPressed(KEY_LEFT_SHIFT)) pendingSprintToggle = true;
            jumpHeld = IsKeyDown(KEY_SPACE);
        }

        // ---- 고정 틱 물리 ----
        if (playing && !paused) accumulator += frameTime * timeScale;
        if (playing && paused && IsKeyPressed(KEY_N)) accumulator += dt;
        while (accumulator >= dt) {
            Input tickInput = in;
            tickInput.jump = jumpHeld || pendingJump;
            tickInput.sprintToggle = pendingSprintToggle;  // 한 틱에만 전달 → 한 번 누름 = 한 번 토글
            if (pendingForward) tickInput.forward = 1.0;   // 휠 한 칸 = W 를 한 틱 누른 것과 같다
            pendingJump = false;
            pendingForward = false;
            pendingSprintToggle = false;
            sim.tick(tickInput);
            accumulator -= dt;
            if (sim.player().wallJumped) wallJumpFlash = 0.6;

            const double speed = sim.player().speed2D();
            peakSpeed = std::max(peakSpeed, speed);
            graphTimer += dt;
            while (graphTimer >= kGraphInterval) {
                graph.push(speed);
                graphTimer -= kGraphInterval;
            }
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
            const AABB hull = movephys::playerBox(feet, p.hull(cfg));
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
        if (p.sprinting) DrawText("SPRINT", 24 + MeasureText(stateText(p), 28) + 16, 104, 22, GREEN);
        // 웅크렸는데 속도가 모자라 슬라이드가 안 될 때 이유를 보여준다
        if (p.onGround && p.crouched && !p.sliding && in.forward > 0.0 && speed < cfg.slideStartSpeed) {
            std::snprintf(buf, sizeof buf, "slide needs %.0f+ u/s (sprint first)", cfg.slideStartSpeed);
            DrawText(buf, 24 + MeasureText(stateText(p), 28) + 16, 104, 20, YELLOW);
        }
        // 벽점프: 방금 했으면 크게, 공중에서 벽에 닿아 있으면(점프 시 벽점프 가능) 작게 표시
        wallJumpFlash = std::max(0.0, wallJumpFlash - frameTime);
        if (wallJumpFlash > 0.0) {
            std::snprintf(buf, sizeof buf, "WALL JUMP  %d/%d", p.wallJumpCount, cfg.maxWallJumps);
            DrawText(buf, sw / 2 - MeasureText(buf, 32) / 2, sh / 2 + 60, 32, GOLD);
        } else if (!p.onGround && p.wallContactTimer > 0.0 && p.wallJumpCount < cfg.maxWallJumps) {
            DrawText("wall", sw / 2 - MeasureText("wall", 20) / 2, sh / 2 + 60, 20, GOLD);
        }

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

        std::snprintf(buf, sizeof buf, "%d fps  |  %.0f Hz physics", GetFPS(), sim.config().tickRate);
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
        if (menu.open) {
            drawMenu(menu, menuLayout(sw, sh));
        } else if (!mouseCaptured) {
            const char* msg = "Click to capture mouse";
            DrawText(msg, (sw - MeasureText(msg, 28)) / 2, sh / 2 + 30, 28, YELLOW);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
