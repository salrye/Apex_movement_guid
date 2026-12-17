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
#include <string>

#include "map.hpp"
#include "moves.hpp"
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
// 마우스 감도: Apex(Source 계열)와 같은 공식. 마우스 1카운트당 회전 = 0.022도 x 감도.
// 같은 DPI 라면 Apex 의 감도 숫자를 그대로 넣으면 같은 회전량이 된다.
constexpr double kDegPerCount = 0.022;
constexpr double kDefaultSensitivity = 5.0;  // Apex 기본값
constexpr double kMinSensitivity = 0.1;
constexpr double kMaxSensitivity = 20.0;
constexpr const char* kSettingsFile = "movephys_settings.ini";  // 실행 파일 옆에 저장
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
    if (p.onZipline()) return p.zipVertical ? "ZIPLINE (vertical)" : "ZIPLINE";
    if (p.sliding) return "SLIDE";
    if (!p.onGround) return p.crouched ? "AIR (crouch)" : "AIR";
    return p.crouched ? "CROUCH" : "GROUND";
}

Color stateColor(const Player& p) {
    if (p.onZipline()) return {60, 170, 220, 255};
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

void drawHelp(int x, int y, const char* areaName) {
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
        "E                   grab zipline (Space = jump off, Ctrl = drop)",
        "",
        "R                   respawn here",
        "P                   pause,  N = step 1 tick",
        "T                   slow motion x0.25",
        "V                   1st / 3rd person",
        "F8                  menu (sensitivity / tick rate)",
        "F1                  hide help",
        "F2                  move commands (Up/Down)",
        "F3                  key display on/off",
        "",
        "1-6                 guide lanes (1 = slide lane, 3 sections)",
        "7-9                 courses: beginner / intermediate / advanced",
        "[ / ]               previous / next area (sections, test areas)",
    };
    const int lineH = 20;
    const int count = static_cast<int>(std::size(lines)) + 1;
    DrawRectangle(x - 10, y - 10, 420, count * lineH + 20, {0, 0, 0, 160});
    int row = 0;
    for (const char* line : lines) DrawText(line, x, y + lineH * row++, 16, RAYWHITE);
    DrawText(TextFormat("now: %s", areaName), x, y + lineH * row, 16, SKYBLUE);
}

// ---------------------------------------------------------------------------
// 가이드맵 안내 (위쪽 가운데) + 판정 (화면 가운데)
// ---------------------------------------------------------------------------

Color moveColor(game::Move m);

void drawGuidePanel(int sw, const game::GuideArea& area, int guideIndex, int guideCount, const game::MoveTracker& tracker) {
    const game::MoveGuide& g = game::moveGuides()[game::index(area.target)];
    int steps = 0;
    for (const char* s : g.steps) {
        if (s && *s) ++steps;
    }
    const int w = 620;
    const int x = (sw - w) / 2;
    const int y = 12;
    const int h = 66 + steps * 22 + 50;
    DrawRectangle(x, y, w, h, {12, 14, 20, 210});
    DrawRectangle(x, y, 6, h, moveColor(area.target));
    DrawText(TextFormat("GUIDE %d/%d", guideIndex + 1, guideCount), x + 18, y + 10, 16, GRAY);
    DrawText(area.name.c_str(), x + 18, y + 30, 28, moveColor(area.target));
    const int success = tracker.count(area.target);
    const char* s = TextFormat("success %d", success);
    DrawText(s, x + w - 18 - MeasureText(s, 22), y + 34, 22, success > 0 ? GREEN : GRAY);
    int sy = y + 68;
    int step = 1;
    for (const char* line : g.steps) {
        if (!line || !*line) continue;
        DrawText(TextFormat("%d.  %s", step++, line), x + 22, sy, 18, RAYWHITE);
        sy += 22;
    }
    DrawText(g.tip, x + 22, sy + 4, 16, {200, 200, 140, 255});
    // 바닥 색 띠 범례
    const struct {
        game::Rgba c;
        const char* t;
    } legend[] = {{game::strip::kSprint, "sprint"}, {game::strip::kCrouch, "crouch"}, {game::strip::kJump, "jump"},
                  {game::strip::kWall, "wall"}, {game::strip::kGoal, "goal"}};
    int lx = x + 22;
    for (const auto& l : legend) {
        DrawRectangle(lx, sy + 30, 14, 10, {l.c.r, l.c.g, l.c.b, 255});
        DrawText(l.t, lx + 20, sy + 27, 16, LIGHTGRAY);
        lx += 100;
    }
}

void drawJudgement(int sw, int sh, const game::Judgement& j) {
    if (!j.active) return;
    const float alpha = f(std::clamp((game::kJudgementTime - j.age) / 0.5, 0.0, 1.0));
    const int y = sh / 2 + 90;
    Color c = Fade(moveColor(j.event->move), alpha);
    DrawText(j.event->text.c_str(), (sw - MeasureText(j.event->text.c_str(), 40)) / 2, y, 40, c);
    if (!j.onGuide) return;
    const char* msg = j.isTarget ? "GOOD!  this map's move"
                                 : TextFormat("NOT THIS MAP'S MOVE  -  target: %s", game::moveGuides()[game::index(j.target)].name);
    DrawText(msg, (sw - MeasureText(msg, 26)) / 2, y + 48, 26, Fade(j.isTarget ? GREEN : ORANGE, alpha));
}

// ---------------------------------------------------------------------------
// 입력 키 표시: 지금 누르고 있는 키(와 휠)를 키보드 모양으로 보여준다
// ---------------------------------------------------------------------------

struct KeyDisplay {
    double wheelUpFlash = 0.0;    // 휠은 "누르고 있는" 상태가 없으므로 굴린 뒤 잠깐 켜 둔다
    double wheelDownFlash = 0.0;
    double mouseTurn = 0.0;       // 좌우 시선 회전 (부드럽게 한 값, 픽셀/프레임)

    static constexpr double kFlashTime = 0.15;

    void update(double frameTime, float wheel, float mouseDx) {
        wheelUpFlash = std::max(0.0, wheelUpFlash - frameTime);
        wheelDownFlash = std::max(0.0, wheelDownFlash - frameTime);
        if (wheel > 0.0f) wheelUpFlash = kFlashTime;
        if (wheel < 0.0f) wheelDownFlash = kFlashTime;
        mouseTurn += (mouseDx - mouseTurn) * std::min(1.0, 12.0 * frameTime);
    }
};

void drawKey(Rectangle r, const char* label, bool down, const char* sub = nullptr, Color onColor = {60, 150, 85, 255}) {
    DrawRectangleRec(r, down ? onColor : Color{28, 30, 38, 210});
    DrawRectangleLinesEx(r, 2.0f, down ? RAYWHITE : Color{90, 95, 110, 255});
    const int fs = f(MeasureText(label, 18)) > r.width - 6 ? 14 : 18;
    const float ty = sub ? r.y + 6 : r.y + (r.height - f(fs)) * 0.5f;
    DrawText(label, static_cast<int>(r.x + (r.width - f(MeasureText(label, fs))) * 0.5f), static_cast<int>(ty), fs,
             down ? RAYWHITE : LIGHTGRAY);
    if (sub) {
        DrawText(sub, static_cast<int>(r.x + (r.width - f(MeasureText(sub, 12))) * 0.5f),
                 static_cast<int>(r.y + r.height - 18), 12, down ? RAYWHITE : GRAY);
    }
}

/// (x, y) = 왼쪽 위. 크기 약 285 x 350 (키 + 최근 입력 순서)
void drawKeyDisplay(float x, float y, const KeyDisplay& kd, const Player& p, const game::InputLog& log, double now) {
    constexpr float k = 50.0f;  // 키 한 칸
    constexpr float g = 6.0f;   // 간격
    DrawRectangleRec({x - 10, y - 30, 3 * (k + g) + 96 + 20, 3 * (k + g) + 66 + 140}, {0, 0, 0, 120});

    // 최근 입력 순서: 위가 최신. +초 = 바로 앞 입력과의 간격
    const float hy = y + 3 * (k + g) + 46;
    DrawText("RECENT INPUT (gap)", static_cast<int>(x), static_cast<int>(hy), 14, GRAY);
    const auto& entries = log.entries();
    int row = 0;
    for (int i = static_cast<int>(entries.size()) - 1; i >= 0 && row < 6; --i, ++row) {
        const game::InputPress& e = entries[static_cast<std::size_t>(i)];
        const double age = now - e.time;
        const float a = f(std::clamp(1.0 - (age - 3.0) / 3.0, 0.25, 1.0));
        const int ry = static_cast<int>(hy) + 20 + 18 * row;
        DrawText(e.key, static_cast<int>(x) + 6, ry, 16, Fade(RAYWHITE, a));
        if (i > 0) {
            DrawText(TextFormat("+%.2fs", e.time - entries[static_cast<std::size_t>(i - 1)].time), static_cast<int>(x) + 100,
                     ry, 16, Fade(SKYBLUE, a));
        }
        DrawText(TextFormat("%.1fs ago", age), static_cast<int>(x) + 180, ry, 14, Fade(GRAY, a));
    }
    DrawText("INPUT", static_cast<int>(x), static_cast<int>(y) - 22, 16, GRAY);

    const float wx = x + 3 * (k + g);  // 휠 열
    drawKey({x + (k + g), y, k, k}, "W", IsKeyDown(KEY_W));
    drawKey({x + 2 * (k + g), y, k, k}, "E", IsKeyDown(KEY_E), p.onZipline() ? "ZIP" : "use",
            p.onZipline() ? Color{60, 170, 220, 255} : Color{60, 150, 85, 255});
    drawKey({wx, y, 96, k}, "Wheel up", kd.wheelUpFlash > 0.0, "forward");
    drawKey({x, y + (k + g), k, k}, "A", IsKeyDown(KEY_A));
    drawKey({x + (k + g), y + (k + g), k, k}, "S", IsKeyDown(KEY_S));
    drawKey({x + 2 * (k + g), y + (k + g), k, k}, "D", IsKeyDown(KEY_D));
    drawKey({wx, y + (k + g), 96, k}, "Wheel dn", kd.wheelDownFlash > 0.0, "jump");

    // Shift 는 토글: 켜져 있으면(달리는 중) 초록, 손으로 누르는 순간은 테두리만 강조
    const float row3 = y + 2 * (k + g);
    const Rectangle shift{x, row3, 72, k};
    drawKey(shift, "Shift", p.sprinting, p.sprinting ? "SPRINT ON" : "sprint off");
    if (IsKeyDown(KEY_LEFT_SHIFT)) DrawRectangleLinesEx(shift, 3.0f, YELLOW);
    drawKey({x + 72 + g, row3, 62, k}, "Ctrl", IsKeyDown(KEY_LEFT_CONTROL), p.sliding ? "SLIDE" : "crouch",
            p.sliding ? Color{200, 120, 40, 255} : Color{60, 150, 85, 255});
    drawKey({x + 140 + 2 * g, row3, wx + 96 - (x + 140 + 2 * g), k}, "Space", IsKeyDown(KEY_SPACE), "jump");

    // 마우스 좌우 회전 막대 (에어 스트레이프 때 A/D 와 같은 방향인지 확인용)
    const float by = row3 + k + 10;
    const float bw = wx + 96 - x;
    const float cx = x + bw * 0.5f;
    DrawRectangleRec({x, by, bw, 10}, {28, 30, 38, 210});
    const float turn = std::clamp(f(kd.mouseTurn) * 4.0f, -bw * 0.5f, bw * 0.5f);
    DrawRectangleRec({turn < 0 ? cx + turn : cx, by, std::abs(turn), 10}, SKYBLUE);
    DrawLineV({cx, by - 2}, {cx, by + 12}, RAYWHITE);
    DrawText("mouse L", static_cast<int>(x), static_cast<int>(by) + 12, 12, GRAY);
    DrawText("mouse R", static_cast<int>(x + bw) - MeasureText("mouse R", 12), static_cast<int>(by) + 12, 12, GRAY);
}

// ---------------------------------------------------------------------------
// 무빙 커맨드 창 (F2): 기술별 입력 순서 + 성공 횟수
// ---------------------------------------------------------------------------

Color moveColor(game::Move m) {
    switch (m) {
        case game::Move::Slide: return ORANGE;
        case game::Move::SlideJump: return GOLD;
        case game::Move::JumpSlide: return {255, 170, 90, 255};
        case game::Move::AirStrafe: return SKYBLUE;
        case game::Move::BunnyHop: return GREEN;
        case game::Move::WallBounce: return {230, 120, 230, 255};
        case game::Move::ZipJump: return {90, 200, 240, 255};
        case game::Move::VerticalZip: return {120, 230, 200, 255};
        case game::Move::ZipSuperJump: return {255, 240, 120, 255};
        default: return LIGHTGRAY;
    }
}

void drawMoveWindow(int sw, int sh, std::size_t selected, const game::MoveTracker& tracker, double now) {
    const auto& guides = game::moveGuides();
    const float pw = 780.0f;
    const float ph = 330.0f;
    // 오른쪽 위 (도움말 자리). 아래쪽 가운데의 키 표시, 왼쪽의 속도 HUD 와 겹치지 않게
    const float px = f(sw) - pw - 20.0f;
    const float py = std::min(130.0f, f(sh) - ph - 260.0f);
    DrawRectangleRec({px, py, pw, ph}, {16, 18, 24, 225});
    DrawRectangleLinesEx({px, py, pw, ph}, 2.0f, {90, 95, 110, 255});
    DrawText("MOVE COMMANDS", static_cast<int>(px) + 16, static_cast<int>(py) + 12, 20, RAYWHITE);
    DrawText("Up/Down: select   F2: close", static_cast<int>(px + pw) - 16 - MeasureText("Up/Down: select   F2: close", 14),
             static_cast<int>(py) + 16, 14, GRAY);

    // 왼쪽: 기술 목록과 성공 횟수
    const float listX = px + 16;
    const float listY = py + 46;
    const float rowH = 33.0f;
    char buf[96];
    for (std::size_t i = 0; i < guides.size(); ++i) {
        const game::MoveGuide& g = guides[i];
        const Rectangle row{listX, listY + rowH * static_cast<float>(i), 230, rowH - 4};
        const bool sel = i == selected;
        DrawRectangleRec(row, sel ? Color{50, 56, 75, 255} : Color{28, 30, 38, 255});
        if (sel) DrawRectangleLinesEx(row, 2.0f, RAYWHITE);
        const Color nameColor = g.inEngine ? moveColor(g.id) : GRAY;
        DrawText(g.name, static_cast<int>(row.x) + 10, static_cast<int>(row.y) + 7, 18, nameColor);
        if (g.inEngine) {
            std::snprintf(buf, sizeof buf, "%d", tracker.count(g.id));
        } else {
            std::snprintf(buf, sizeof buf, "n/a");
        }
        DrawText(buf, static_cast<int>(row.x + row.width) - 10 - MeasureText(buf, 18), static_cast<int>(row.y) + 7, 18,
                 g.inEngine ? RAYWHITE : DARKGRAY);
    }

    // 오른쪽: 선택한 기술의 입력 순서
    const game::MoveGuide& g = guides[selected];
    const int dx = static_cast<int>(listX + 250);
    int dy = static_cast<int>(listY);
    DrawText(g.name, dx, dy, 28, g.inEngine ? moveColor(g.id) : GRAY);
    if (!g.inEngine) DrawText("NOT IN ENGINE YET", dx + MeasureText(g.name, 28) + 16, dy + 8, 16, RED);
    dy += 42;
    int step = 1;
    for (const char* s : g.steps) {
        if (!s || !*s) continue;
        std::snprintf(buf, sizeof buf, "%d.", step++);
        DrawText(buf, dx, dy, 20, GRAY);
        DrawText(s, dx + 30, dy, 20, RAYWHITE);
        dy += 32;
    }
    dy += 6;
    DrawText(g.tip, dx, dy, 16, {200, 200, 140, 255});
    dy += 34;

    if (g.inEngine) {
        std::snprintf(buf, sizeof buf, "Success: %d", tracker.count(g.id));
        DrawText(buf, dx, dy, 22, RAYWHITE);
        if (g.id == game::Move::BunnyHop && tracker.bhopChain() > 0) {
            std::snprintf(buf, sizeof buf, "chain x%d", tracker.bhopChain());
            DrawText(buf, dx + 160, dy + 2, 20, GREEN);
        }
        // 방금 성공했으면 크게 표시
        const double last = tracker.lastTime(g.id);
        if (last >= 0.0 && now - last < 1.5) DrawText("SUCCESS!", dx + 300, dy - 4, 30, moveColor(g.id));
    }
}

/// 최근 성공한 기술 목록. 4초에 걸쳐 흐려진다.
void drawMoveFeed(int x, int y, const game::MoveTracker& tracker, double now) {
    const auto& events = tracker.events();
    int row = 0;
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
        const double age = now - it->time;
        if (age > 4.0 || age < 0.0) continue;
        Color c = moveColor(it->move);
        c.a = static_cast<unsigned char>(255.0 * std::clamp(1.0 - (age - 2.5) / 1.5, 0.0, 1.0));
        DrawText(it->text.c_str(), x, y + 24 * row++, 20, c);
    }
}

// ---------------------------------------------------------------------------
// F8 메뉴: 계속하기 / 물리 틱 속도 / 마우스 감도 / 종료
// ---------------------------------------------------------------------------

constexpr std::array<double, 5> kTickRates{60.0, 120.0, 144.0, 200.0, 240.0};

enum class MenuAction { None, Resume, Quit, SetTickRate, SetSensitivity };

enum MenuItem { kItemResume, kItemTickRate, kItemSensitivity, kItemQuit, kItemCount };

struct PauseMenu {
    bool open = false;
    int selected = kItemResume;
    std::size_t rateIndex = 0;   // kTickRates 의 현재 선택
    double sensitivity = kDefaultSensitivity;
};

/// 입력 처리와 그리기가 같은 위치를 쓰도록 버튼 배치를 한 곳에서 계산한다
struct MenuLayout {
    Rectangle panel;
    Rectangle resume;
    std::array<Rectangle, kTickRates.size()> rates;
    Rectangle sensDown;   // [-]
    Rectangle sensValue;  // 숫자 (마우스 휠로도 조절)
    Rectangle sensUp;     // [+]
    Rectangle quit;
};

MenuLayout menuLayout(int screenW, int screenH) {
    MenuLayout l{};
    const float pw = 520.0f;
    const float ph = 440.0f;
    const float px = (f(screenW) - pw) * 0.5f;
    const float py = (f(screenH) - ph) * 0.5f;
    l.panel = {px, py, pw, ph};
    l.resume = {px + 40, py + 76, pw - 80, 44};
    const float gap = 8.0f;
    const float rw = (pw - 80 - gap * f(kTickRates.size() - 1)) / f(kTickRates.size());
    for (std::size_t i = 0; i < kTickRates.size(); ++i) {
        l.rates[i] = {px + 40 + static_cast<float>(i) * (rw + gap), py + 172, rw, 40};
    }
    l.sensDown = {px + 40, py + 264, 60, 40};
    l.sensUp = {px + pw - 100, py + 264, 60, 40};
    l.sensValue = {px + 40 + 60 + gap, py + 264, pw - 80 - 2 * (60 + gap), 40};
    l.quit = {px + 40, py + 340, pw - 80, 44};
    return l;
}

double clampSensitivity(double s) {
    s = std::round(s * 100.0) / 100.0;  // 소수 둘째 자리까지
    return std::clamp(s, kMinSensitivity, kMaxSensitivity);
}

bool keyPressedOrRepeat(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

MenuAction updateMenu(PauseMenu& m, const MenuLayout& l) {
    // 키보드: 위/아래 = 항목 선택, 좌/우 = 틱 속도·감도 변경, Enter = 실행
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) m.selected = (m.selected + kItemCount - 1) % kItemCount;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) m.selected = (m.selected + 1) % kItemCount;
    if (m.selected == kItemSensitivity) {
        // 좌/우 = 0.1 씩, Shift 를 누른 채면 1.0 씩 (누르고 있으면 반복)
        const double step = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? 1.0 : 0.1;
        double s = m.sensitivity;
        if (keyPressedOrRepeat(KEY_LEFT) || keyPressedOrRepeat(KEY_A)) s -= step;
        if (keyPressedOrRepeat(KEY_RIGHT) || keyPressedOrRepeat(KEY_D)) s += step;
        s = clampSensitivity(s);
        if (s != m.sensitivity) {
            m.sensitivity = s;
            return MenuAction::SetSensitivity;
        }
    }
    if (m.selected == kItemTickRate) {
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
        if (m.selected == kItemResume) return MenuAction::Resume;
        if (m.selected == kItemQuit) return MenuAction::Quit;
    }

    // 마우스: 올리면 선택, 클릭하면 실행
    const Vector2 mouse = GetMousePosition();
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (CheckCollisionPointRec(mouse, l.resume)) {
        m.selected = kItemResume;
        if (click) return MenuAction::Resume;
    }
    for (std::size_t i = 0; i < l.rates.size(); ++i) {
        if (!CheckCollisionPointRec(mouse, l.rates[i])) continue;
        m.selected = kItemTickRate;
        if (click && m.rateIndex != i) {
            m.rateIndex = i;
            return MenuAction::SetTickRate;
        }
    }
    {
        // 감도: [-]/[+] 클릭 = 0.1, 숫자 위에서 마우스 휠 = 0.1 (Shift = 1.0)
        const double step = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? 1.0 : 0.1;
        double s = m.sensitivity;
        const bool overRow = CheckCollisionPointRec(mouse, l.sensDown) || CheckCollisionPointRec(mouse, l.sensValue) ||
                             CheckCollisionPointRec(mouse, l.sensUp);
        if (overRow) {
            m.selected = kItemSensitivity;
            if (click && CheckCollisionPointRec(mouse, l.sensDown)) s -= step;
            if (click && CheckCollisionPointRec(mouse, l.sensUp)) s += step;
            const float wheel = GetMouseWheelMove();
            if (wheel > 0.0f) s += step;
            if (wheel < 0.0f) s -= step;
        }
        s = clampSensitivity(s);
        if (s != m.sensitivity) {
            m.sensitivity = s;
            return MenuAction::SetSensitivity;
        }
    }
    if (CheckCollisionPointRec(mouse, l.quit)) {
        m.selected = kItemQuit;
        if (click) return MenuAction::Quit;
    }
    return MenuAction::None;
}

// ---------------------------------------------------------------------------
// 설정 파일 (감도, 틱 속도). 형식: 한 줄에 key=value
// ---------------------------------------------------------------------------

struct Settings {
    double sensitivity = kDefaultSensitivity;
    double tickRate = 60.0;
};

std::string settingsPath() { return std::string(GetApplicationDirectory()) + kSettingsFile; }

Settings loadSettings() {
    Settings s;
    std::FILE* file = std::fopen(settingsPath().c_str(), "r");
    if (!file) return s;
    char line[128];
    while (std::fgets(line, sizeof line, file)) {
        double v = 0.0;
        if (std::sscanf(line, "sensitivity=%lf", &v) == 1) s.sensitivity = clampSensitivity(v);
        if (std::sscanf(line, "tick_rate=%lf", &v) == 1) s.tickRate = v;
    }
    std::fclose(file);
    return s;
}

void saveSettings(const Settings& s) {
    std::FILE* file = std::fopen(settingsPath().c_str(), "w");
    if (!file) return;
    std::fprintf(file, "sensitivity=%.2f\ntick_rate=%.0f\n", s.sensitivity, s.tickRate);
    std::fclose(file);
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

    const char* title = "MENU  (F8)";
    DrawText(title, static_cast<int>(l.panel.x + (l.panel.width - f(MeasureText(title, 32))) * 0.5f),
             static_cast<int>(l.panel.y) + 22, 32, RAYWHITE);

    const Color normal{45, 48, 60, 255};
    const Color active{50, 120, 70, 255};
    drawButton(l.resume, "Resume", m.selected == kItemResume, normal);

    DrawText("Physics tick rate", static_cast<int>(l.rates[0].x), static_cast<int>(l.rates[0].y) - 26, 18,
             m.selected == kItemTickRate ? RAYWHITE : LIGHTGRAY);
    char buf[16];
    for (std::size_t i = 0; i < kTickRates.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%.0f Hz", kTickRates[i]);
        drawButton(l.rates[i], buf, m.selected == kItemTickRate && i == m.rateIndex, i == m.rateIndex ? active : normal, 18);
    }

    const bool sensSel = m.selected == kItemSensitivity;
    DrawText("Mouse sensitivity (Apex scale)", static_cast<int>(l.sensDown.x), static_cast<int>(l.sensDown.y) - 26, 18,
             sensSel ? RAYWHITE : LIGHTGRAY);
    drawButton(l.sensDown, "-", false, normal, 28);
    drawButton(l.sensUp, "+", false, normal, 28);
    char sbuf[48];
    std::snprintf(sbuf, sizeof sbuf, "%.2f", m.sensitivity);
    drawButton(l.sensValue, sbuf, sensSel, normal, 24);
    std::snprintf(sbuf, sizeof sbuf, "%.3f deg / count", kDegPerCount * m.sensitivity);
    DrawText(sbuf, static_cast<int>(l.sensValue.x + l.sensValue.width) - MeasureText(sbuf, 12) - 6,
             static_cast<int>(l.sensValue.y + l.sensValue.height) - 14, 12, GRAY);

    drawButton(l.quit, "Quit", m.selected == kItemQuit, {110, 40, 40, 255});

    const char* hint = "Up/Down: select   Left/Right: change (Shift = x10)   Enter: confirm";
    DrawText(hint, static_cast<int>(l.panel.x + (l.panel.width - f(MeasureText(hint, 14))) * 0.5f),
             static_cast<int>(l.panel.y + l.panel.height) - 26, 14, GRAY);
}

}  // namespace

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "MovePhys - movement sandbox");
    SetExitKey(KEY_NULL);  // Esc 로 창이 닫히지 않게 한다. 종료는 F8 메뉴의 Quit 또는 창 닫기
    DisableCursor();
    bool mouseCaptured = true;

    const game::TestMap map = game::buildTestMap();
    const MovementConfig cfg;

    std::size_t spawnIndex = 0;
    Simulation sim(cfg, std::make_shared<movephys::BoxWorld>(map.solids(), map.ziplines), map.spawns[spawnIndex].pos);
    PauseMenu menu;
    // 저장된 설정 불러오기 (감도, 틱 속도)
    Settings settings = loadSettings();
    menu.sensitivity = settings.sensitivity;
    for (std::size_t i = 0; i < kTickRates.size(); ++i) {
        if (kTickRates[i] == settings.tickRate) menu.rateIndex = i;
    }
    sim.setTickRate(kTickRates[menu.rateIndex]);
    double dt = sim.config().dt();  // 메뉴에서 틱 속도를 바꾸면 갱신
    bool quit = false;
    double graphTimer = 0.0;
    double yaw = map.spawns[spawnIndex].yaw;
    double pitch = 0.0;

    double accumulator = 0.0;
    double timeScale = 1.0;
    bool paused = false;
    bool thirdPerson = false;
    bool showHelp = false;  // F1. 가이드맵 안내(위)와 입력 창(오른쪽 아래)이 기본으로 보이므로 처음엔 숨긴다
    // 프레임 사이에 들어온 "누른 순간" 입력을 다음 틱까지 기억 (프레임이 틱보다 빠르면 놓칠 수 있으므로)
    bool pendingJump = false;           // 점프 (특히 휠 다운)
    bool pendingForward = false;        // 휠 업: 다음 한 틱 동안 전진 입력
    bool pendingSprintToggle = false;   // 달리기 토글 (Shift). 켜짐/꺼짐 상태 자체는 엔진(Player::sprinting)이 관리
    double eyeOffset = kStandEye;
    double peakSpeed = 0.0;
    double wallJumpFlash = 0.0;  // 벽점프 직후 HUD 에 "WALL JUMP" 를 잠깐 띄우는 시간(초)
    SpeedGraph graph;
    KeyDisplay keyDisplay;
    bool showKeys = true;
    bool showMoves = false;          // F2 커맨드 창
    std::size_t selectedMove = 0;
    game::MoveTracker tracker;
    game::InputLog inputLog;

    auto respawn = [&](std::size_t index) {
        spawnIndex = index;
        sim.respawn(map.spawns[index].pos);
        yaw = map.spawns[index].yaw;
        pitch = 0.0;
        accumulator = 0.0;
        peakSpeed = 0.0;
        eyeOffset = kStandEye;
        graph.clear();
        tracker.reset();
        inputLog.clear();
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
        if (IsKeyPressed(KEY_F8)) {
            setMenuOpen(!menu.open);
        } else if (menu.open) {
            switch (updateMenu(menu, menuLayout(GetScreenWidth(), GetScreenHeight()))) {
                case MenuAction::Resume: setMenuOpen(false); break;
                case MenuAction::Quit: quit = true; break;
                case MenuAction::SetTickRate:
                    sim.setTickRate(kTickRates[menu.rateIndex]);
                    dt = sim.config().dt();
                    accumulator = 0.0;
                    settings.tickRate = kTickRates[menu.rateIndex];
                    saveSettings(settings);
                    break;
                case MenuAction::SetSensitivity:
                    settings.sensitivity = menu.sensitivity;
                    saveSettings(settings);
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
        float wheel = 0.0f;
        float mouseDx = 0.0f;
        if (playing && mouseCaptured) {
            const Vector2 md = GetMouseDelta();
            mouseDx = md.x;
            const double radPerCount = kDegPerCount * menu.sensitivity * std::numbers::pi / 180.0;
            yaw -= md.x * radPerCount;
            pitch = std::clamp(pitch - md.y * radPerCount, -kMaxPitch, kMaxPitch);
            // 휠 업 = 전진 한 틱 (탭 스트레이프용), 휠 다운 = 점프 (버니합용)
            wheel = GetMouseWheelMove();
            if (wheel > 0.0f) pendingForward = true;
            if (wheel < 0.0f) pendingJump = true;
        }
        keyDisplay.update(frameTime, wheel, mouseDx);
        Input in;
        in.yaw = yaw;
        bool jumpHeld = false;
        if (playing) {
            if (IsKeyPressed(KEY_SPACE)) pendingJump = true;
            if (IsKeyPressed(KEY_R)) respawn(spawnIndex);
            // 구역: 1~6 = 레인 (1 = 슬라이드 세 구간 레인), 7~9 = 코스 초급·중급·상급, [ / ] = 이전 / 다음 (구간·테스트 구역 포함 전체 순환)
            for (std::size_t i = 0; i < map.quickSpawns.size() && i < 9; ++i) {
                if (IsKeyPressed(KEY_ONE + static_cast<int>(i))) respawn(static_cast<std::size_t>(map.quickSpawns[i]));
            }
            if (IsKeyPressed(KEY_RIGHT_BRACKET)) respawn((spawnIndex + 1) % map.spawns.size());
            if (IsKeyPressed(KEY_LEFT_BRACKET)) respawn((spawnIndex + map.spawns.size() - 1) % map.spawns.size());
            // 입력 기록 (커맨드 순서 확인용)
            const double realNow = GetTime();
            const struct {
                int key;
                const char* name;
            } logged[] = {{KEY_W, "W"}, {KEY_A, "A"}, {KEY_S, "S"}, {KEY_D, "D"}, {KEY_LEFT_SHIFT, "Shift"},
                          {KEY_LEFT_CONTROL, "Ctrl"}, {KEY_SPACE, "Space"}, {KEY_E, "E"}};
            for (const auto& k : logged) {
                if (IsKeyPressed(k.key)) inputLog.push(k.name, realNow);
            }
            if (wheel > 0.0f) inputLog.push("Wheel up", realNow);
            if (wheel < 0.0f) inputLog.push("Wheel dn", realNow);
            if (IsKeyPressed(KEY_P)) paused = !paused;
            if (IsKeyPressed(KEY_T)) timeScale = timeScale == 1.0 ? 0.25 : 1.0;
            if (IsKeyPressed(KEY_V)) thirdPerson = !thirdPerson;
            if (IsKeyPressed(KEY_F1)) showHelp = !showHelp;
            if (IsKeyPressed(KEY_F2)) showMoves = !showMoves;
            if (IsKeyPressed(KEY_F3)) showKeys = !showKeys;
            if (showMoves) {
                const std::size_t n = game::kMoveCount;
                if (IsKeyPressed(KEY_UP)) selectedMove = (selectedMove + n - 1) % n;
                if (IsKeyPressed(KEY_DOWN)) selectedMove = (selectedMove + 1) % n;
            }

            in.forward = (IsKeyDown(KEY_W) ? 1.0 : 0.0) - (IsKeyDown(KEY_S) ? 1.0 : 0.0);
            in.right = (IsKeyDown(KEY_D) ? 1.0 : 0.0) - (IsKeyDown(KEY_A) ? 1.0 : 0.0);
            in.crouch = IsKeyDown(KEY_LEFT_CONTROL);
            in.use = IsKeyDown(KEY_E);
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
            tracker.onTick(sim.player(), tickInput, sim.time(), sim.config());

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
        if (const game::MapBlock* fl = map.floor()) {  // 바닥: 테스트 구역 + 가이드맵 구역 전체
            const Vec3 c = (fl->box.min + fl->box.max) * 0.5;
            const Vec3 s = fl->box.max - fl->box.min;
            DrawPlane(toRl({c.x, c.y, -0.4}), {f(s.x * kUnitToMeter), f(s.y * kUnitToMeter)}, toColor(fl->color));
        }
        DrawGrid(64, f(128 * kUnitToMeter));  // 한 칸 = 128u
        for (const game::MapBlock& b : map.blocks) {
            if (b.kind == game::BlockKind::Floor) continue;
            const Color c = toColor(b.color);
            drawBox(b.box, c, darker(c));
        }
        // 집라인: 굵게 보이도록 줄을 3가닥, 잡을 수 있으면 노랑, 타는 중이면 초록
        {
            const int grab = movephys::findGrabbableZipline(p, sim.world(), cfg);
            for (std::size_t i = 0; i < map.ziplines.size(); ++i) {
                const movephys::Zipline& z = map.ziplines[i];
                const Color c = p.zipline == static_cast<int>(i) ? GREEN : (grab == static_cast<int>(i) ? YELLOW : RAYWHITE);
                for (const Vec3 o : {Vec3{0, 0, 0}, Vec3{0, 0, 1.5}, Vec3{1.5, 1.5, 0}}) DrawLine3D(toRl(z.a + o), toRl(z.b + o), c);
            }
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
        if (movephys::findGrabbableZipline(p, sim.world(), cfg) >= 0) {
            const char* hint = "[E] GRAB ZIPLINE";
            DrawText(hint, (sw - MeasureText(hint, 26)) / 2, sh / 2 + 40, 26, YELLOW);
        }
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
        drawMoveFeed(24, 205, tracker, sim.time());
        // 가이드맵: 위쪽에 목표 무빙 안내, 가운데에 판정
        const int guide = map.guideAt(p.pos);
        const game::Move* guideTarget = guide >= 0 ? &map.guides[static_cast<std::size_t>(guide)].target : nullptr;
        if (guide >= 0 && !showMoves) {
            drawGuidePanel(sw, map.guides[static_cast<std::size_t>(guide)], guide, static_cast<int>(map.guides.size()), tracker);
        }
        drawJudgement(sw, sh, game::judgeLatest(tracker, guideTarget, sim.time()));
        if (showKeys) drawKeyDisplay(f(sw - 300), f(sh - 360), keyDisplay, p, inputLog, GetTime());
        if (showMoves) {
            drawMoveWindow(sw, sh, selectedMove, tracker, sim.time());
        } else if (showHelp) {
            drawHelp(sw - 440, 130, map.spawns[spawnIndex].name.c_str());
        }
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
