#include "trainer.hpp"

#include <algorithm>
#include <cmath>
#include <optional>


namespace game {

using movephys::MovementConfig;

const char* keyName(Key k) {
    switch (k) {
        case Key::W: return "W";
        case Key::A: return "A";
        case Key::S: return "S";
        case Key::D: return "D";
        case Key::Shift: return "Shift";
        case Key::Ctrl: return "Ctrl";
        case Key::Space: return "Space";
        case Key::E: return "E";
        case Key::WheelUp: return "Wheel up";
        case Key::WheelDown: return "Wheel dn";
        case Key::MouseLeft: return "Mouse L";
        case Key::MouseRight: return "Mouse R";
    }
    return "?";
}

Key mirrorKey(Key k) {
    switch (k) {
        case Key::A: return Key::D;
        case Key::D: return Key::A;
        case Key::MouseLeft: return Key::MouseRight;
        case Key::MouseRight: return Key::MouseLeft;
        default: return k;
    }
}

int keySide(Key k) {
    switch (k) {
        case Key::A:
        case Key::MouseLeft: return -1;
        case Key::D:
        case Key::MouseRight: return 1;
        default: return 0;
    }
}

bool tokenKeyIs(const Token& t, Key k, int side) {
    if (t.anySide && (k == t.key || k == mirrorKey(t.key))) return side == 0 || keySide(k) == 0 || keySide(k) == side;
    if (k == t.key) return true;
    return !t.release && t.key == Key::Space && k == Key::WheelDown;
}

std::string tokenKeyName(const Token& t) {
    if (!t.anySide || mirrorKey(t.key) == t.key) return keyName(t.key);
    if (isMouse(t.key)) return "Mouse L/R";
    return std::string(keyName(Key::A)) + "/" + keyName(Key::D);
}

bool heldCounts(const ComboStep& s, const Token& t) {
    if (t.release) return false;
    return isMouse(t.key) || (t.hold && !s.earlyFails);
}

bool tokenMatches(const Token& t, const KeyEvent& e, int side) {
    if (t.release) return !e.down && tokenKeyIs(t, e.key, side);
    if (!e.down) return false;
    return tokenKeyIs(t, e.key, side);
}

namespace {

/// 지금 눌려 있는 토큰 키 (anySide 면 side 쪽만, side 가 0 이면 어느 쪽이든). 없으면 nullopt
std::optional<Key> downKey(const std::array<bool, kKeyCount>& down, const Token& t, int side) {
    if (down[index(t.key)] && tokenKeyIs(t, t.key, side)) return t.key;
    const Key m = mirrorKey(t.key);
    if (t.anySide && m != t.key && down[index(m)] && tokenKeyIs(t, m, side)) return m;
    return std::nullopt;
}

/// anySide 토큰을 키 k 로 맞췄으면 이번 시도는 그쪽으로 고정한다 (A 를 골랐으면 마우스도 L)
void lockSide(int& side, const Token& t, Key k) {
    if (t.anySide && side == 0) side = keySide(k);
}

const char* sideName(int side) { return side < 0 ? "left (A + Mouse L)" : "right (D + Mouse R)"; }

ComboStep makeStep(std::vector<Token> tokens, double time, double early, double late, bool earlyFails, const char* hint) {
    ComboStep s;
    s.tokens = std::move(tokens);
    s.time = time;
    s.early = early;
    s.late = late;
    s.earlyFails = earlyFails;
    s.hint = hint;
    return s;
}

Token press(Key k, bool hold = false) { return Token{k, false, hold}; }
Token release(Key k) { return Token{k, true, false}; }
/// 좌우 아무 쪽이나 (A/D, Mouse L/R)
Token pressAny(Key k, bool hold = false) { return Token{k, false, hold, true}; }

/// 휠 업 칸 count 개: gap 간격으로 빈틈없이 이어진 창 (초당 1/gap 번 이상 굴리면 모든 칸에 하나씩 들어간다)
void addTaps(Combo& c, double first, int count, double gap) {
    for (int n = 0; n < count; ++n) {
        c.steps.push_back(
            makeStep({press(Key::WheelUp)}, first + gap * static_cast<double>(n), gap * 0.5, gap * 0.5, false, "spam Wheel up"));
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// 물리 엔진으로 기준 시간 재기
// ---------------------------------------------------------------------------

ComboTimings measureTimings(const MovementConfig& cfg, const FlatTick& tick) {
    using movephys::Input;
    using movephys::Player;

    const double dt = cfg.dt();
    ComboTimings t;
    t.tick = dt;

    // 서 있다가 W 를 누르며 Shift → 슬라이드 가능 속도까지
    Player run;
    run.onGround = true;
    int n = 0;
    for (; n < 1000 && run.speed2D() < cfg.slideStartSpeed; ++n) {
        Input in;
        in.forward = 1.0;
        in.sprintToggle = n == 0;
        tick(run, in);
    }
    t.reach = static_cast<double>(n) * dt;

    // 평지 점프 → 착지
    Player hop;
    hop.onGround = true;
    int m = 0;
    for (; m < 1000; ++m) {
        Input in;
        in.jump = m == 0;
        tick(hop, in);
        if (m > 0 && hop.onGround) break;
    }
    t.air = static_cast<double>(m) * dt;

    // 버니합: 착지한 틱에 바로 다시 점프 (착지 틱 i 에서 땅에 닿음 → 틱 i+1 에 점프)
    Player bh;
    bh.onGround = true;
    bool wasGround = true;
    for (int i = 0; i < 2000 && t.hopLands.size() < 3; ++i) {
        Input in;
        in.jump = i == 0 || (bh.onGround && !wasGround);
        wasGround = bh.onGround;
        tick(bh, in);
        if (bh.onGround && !wasGround) t.hopLands.push_back(static_cast<double>(i) * dt);
    }
    // 슬라이딩 버니합: 같은 방법, Ctrl 을 계속 누른 채 (공중 웅크리기는 다리를 당겨서 착지가 조금 달라진다)
    Player sh;
    sh.onGround = true;
    wasGround = true;
    for (int i = 0; i < 2000 && t.slideHopLands.size() < 3; ++i) {
        Input in;
        in.crouch = true;
        in.jump = i == 0 || (sh.onGround && !wasGround);
        wasGround = sh.onGround;
        tick(sh, in);
        if (sh.onGround && !wasGround) t.slideHopLands.push_back(static_cast<double>(i) * dt);
    }
    return t;
}

// ---------------------------------------------------------------------------
// 기본 무빙 커맨드
// ---------------------------------------------------------------------------

std::vector<Combo> buildCombos(const MovementConfig& cfg, const ComboTimings& t) {
    const double R = t.reach;  // 슬라이드 가능 속도 도달
    const double A = t.air;    // 점프 체공
    const double k = t.tick;

    // 공통 시작: W 를 누른 채 Shift (W 보다 Shift 를 먼저 누르면 달리기가 바로 꺼진다)
    auto sprint = [] {
        // earlyFails = false: W 를 미리 누르고 있었어도 된다 (Shift 는 W 다음 또는 동시)
        ComboStep s = makeStep({press(Key::W, true), press(Key::Shift)}, 0.0, 0.15, 0.15, false, "hold W, tap Shift (sprint)");
        s.ordered = true;
        return s;
    };
    // 슬라이드: 250 u/s 가 된 다음 틱부터
    const double slideAt = R + k + 0.05;
    auto slide = [&](double late) {
        return makeStep({press(Key::Ctrl, true)}, slideAt, 0.05, late, true, "at 250+ u/s: hold Ctrl (slide)");
    };

    std::vector<Combo> combos;

    combos.push_back({Move::Slide, "Slide",
                      {sprint(), slide(0.30)},
                      {{R, "250 u/s"}},
                      "Ctrl before 250 u/s = crouch walk, no slide."});

    {
        const double jumpAt = slideAt + 0.10;
        combos.push_back({Move::SlideJump, "Slide Jump",
                          {sprint(), slide(0.25),
                           makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "jump early in the slide")},
                          {{R, "250 u/s"}, {slideAt, "SLIDE"}},
                          "Space before the slide starts = plain jump. Wheel down also jumps."});
    }
    {
        const double jumpAt = R + 0.08;
        combos.push_back({Move::JumpSlide, "Jump Slide",
                          {sprint(),
                           makeStep({press(Key::Space)}, jumpAt, 0.08, 0.30, true, "jump at 250+ u/s"),
                           makeStep({press(Key::Ctrl, true)}, jumpAt + A - 0.15, A - 0.15 - k, 0.15, false,
                                    "hold Ctrl before landing")},
                          {{R, "250 u/s"}, {jumpAt + A, "LAND"}},
                          "Ctrl can go down any time in the air, but it must be down when you land."});
    }
    {
        const double jumpAt = R + 0.08;
        combos.push_back({Move::AirStrafe, "Air Strafe",
                          {sprint(),
                           makeStep({press(Key::Space)}, jumpAt, 0.08, 0.40, false, "jump"),
                           makeStep({release(Key::W), pressAny(Key::A, true), pressAny(Key::MouseLeft)}, jumpAt + 0.12, 0.12 - k, 0.25, false,
                                    "release W, hold A or D, turn the mouse the same way")},
                          {{R, "250 u/s"}, {jumpAt + A, "LAND"}},
                          "Turn the mouse smoothly toward the A/D side. Turning too fast loses speed."});
    }
    {
        // 슬라이딩 버니합: 슬라이드 → 휠 다운으로 점프 → Ctrl 을 계속 누른 채 착지할 때마다 휠 다운.
        // 점프는 Space 가 아니라 휠 다운 (연타로 착지 틱을 맞추기 쉽다)
        const double jumpAt = slideAt + 0.10;
        Combo c{Move::BunnyHop, "Bunny Hop",
                {sprint(), slide(0.25),
                 makeStep({press(Key::WheelDown)}, jumpAt, 0.10 - k, 0.25, true, "slide jump with Wheel down")},
                {{R, "250 u/s"}, {slideAt, "SLIDE"}},
                "Keep Ctrl held the whole time. A jump up to 0.1s before landing is buffered: spam Wheel down near the ground."};
        // 착지 틱(또는 그 다음 틱)에 점프. 착지 전 jumpBufferTime 안에 누른 점프도 착지 틱에 나간다
        for (const double land : t.slideHopLands) {
            c.steps.push_back(makeStep({press(Key::WheelDown)}, jumpAt + land, cfg.jumpBufferTime - k, k, false,
                                       "keep Ctrl, Wheel down on landing"));
            c.cues.push_back({jumpAt + land, "LAND"});
        }
        combos.push_back(std::move(c));
    }
    {
        const double jumpAt = slideAt + 0.10;
        const double wallAt = jumpAt + 0.35;
        combos.push_back({Move::WallBounce, "Wall Bounce",
                          {sprint(), slide(0.25),
                           makeStep({press(Key::WheelDown)}, jumpAt, 0.10 - k, 0.25, true, "slide jump at the wall"),
                           makeStep({press(Key::WheelDown)}, wallAt + 0.02, cfg.jumpBufferTime + 0.02,
                                    cfg.wallJumpGraceTime - 0.02, false, "jump as you touch the wall"),
                           makeStep({release(Key::W), pressAny(Key::A), pressAny(Key::MouseLeft)}, wallAt + 0.15, 0.10, 0.30, false,
                                    "release W, steer: A or D + mouse the same way")},
                          {{R, "250 u/s"}, {slideAt, "SLIDE"}, {wallAt, "WALL"}},
                          "Up to 3 wall jumps per airtime. Speed along the wall is kept."});
    }
    {
        // 수직 집라인: 걸어서 줄 아래로 → E 를 누른 채 위로 → 꼭대기에서 바라보는 턱 위로 내려진다
        const double grabAt = 0.6;
        const double ride = 380.0 / cfg.verticalZiplineSpeed;
        combos.push_back({Move::VerticalZip, "Vertical Zipline",
                          {makeStep({press(Key::W, true)}, 0.0, 0.15, 0.15, false, "walk to the rope (hold W)"),
                           makeStep({press(Key::E, true)}, grabAt, 0.6, 1.0, false,
                                    "at the rope: hold E (grab, ride up, look at the ledge)")},
                          {{grabAt, "GRAB"}, {grabAt + ride, "TOP"}},
                          "Keep looking at the ledge: at the top you are pushed onto it. Space mid-rope jumps off."});
    }
    {
        // 집라인 슈퍼 점프: 달려서 점프 → 공중에서 E 로 줄을 잡자마자 (0.1초 안) 점프
        const double jumpAt = R + 0.30;
        const double grabAt = jumpAt + 0.20;
        const double window = cfg.ziplineSuperJumpWindow;
        combos.push_back({Move::ZipSuperJump, "Zipline Superjump",
                          {sprint(),
                           makeStep({press(Key::Space)}, jumpAt, 0.30, 0.40, false, "jump at the red strip"),
                           makeStep({press(Key::E, true)}, grabAt, 0.20 - k, 0.30, false, "hold E: grab the rope"),
                           makeStep({press(Key::Space)}, grabAt + window * 0.5, window * 0.5, window * 0.5, true,
                                    "jump right after the grab (within 0.1s)")},
                          {{R, "250 u/s"}, {grabAt, "GRAB"}},
                          "Wheel down makes the timing easy. Look at the platform while you jump."});
    }
    {
        // 탭 스트레이프: 슬라이드 점프 → 공중에서 W 떼고 A + 마우스 왼쪽 → 휠 업 연타 (0.08초 간격 칸 4개)
        const double jumpAt = slideAt + 0.10;
        const double turnAt = jumpAt + 0.12;
        Combo c{Move::TapStrafe, "Tap Strafe",
                {sprint(), slide(0.25),
                 makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "slide jump"),
                 makeStep({release(Key::W), pressAny(Key::A, true), pressAny(Key::MouseLeft)}, turnAt, 0.12 - k, 0.25, false,
                          "in the air: release W, hold A or D, turn the mouse the same way")},
                {{R, "250 u/s"}, {slideAt, "SLIDE"}, {jumpAt + A, "LAND"}},
                "Holding W does nothing: only NEW forward presses (Wheel up) turn you. Mouse and A/D the same way."};
        addTaps(c, turnAt + 0.15, 4, 0.08);
        c.course = "Course: Beginner";
        combos.push_back(std::move(c));
    }

    // ---- 중급 ----
    {
        // 논 슬라이딩 벽 점프: 슬라이드 없이 달리며 점프해서 벽에 붙고, 닿는 순간 다시 점프
        const double jumpAt = R + 0.15;
        const double wallAt = jumpAt + 0.30;
        Combo c{Move::WallBounce, "Wall Jump (no slide)",
                {sprint(),
                 makeStep({press(Key::WheelDown)}, jumpAt, 0.15, 0.40, false, "run at the wall at an angle, jump"),
                 makeStep({press(Key::WheelDown)}, wallAt, cfg.jumpBufferTime + 0.02, cfg.wallJumpGraceTime - 0.02, false,
                          "jump again as you touch the wall"),
                 makeStep({press(Key::Ctrl, true)}, wallAt + 0.20, 0.15, 0.20, false, "tuck (Ctrl) to clear the ledge")},
                {{R, "250 u/s"}, {wallAt, "WALL"}},
                "No slide needed. The wall jump goes up (+52u) and away from the wall."};
        c.tier = Tier::Intermediate;
        c.course = "Course: Intermediate";
        combos.push_back(std::move(c));
    }
    {
        // 180도 벽 점프: 벽으로 점프 → 닿기 직전부터 마우스를 돌려 등을 벽에 대고 벽 점프 → 바로 앞으로 달린다
        const double jumpAt = R + 0.15;
        const double wallAt = jumpAt + 0.35;
        Combo c{Move::WallBounce, "180 Wall Jump",
                {sprint(),
                 makeStep({press(Key::WheelDown)}, jumpAt, 0.15, 0.40, false, "jump at the wall"),
                 makeStep({press(Key::MouseLeft)}, wallAt - 0.15, 0.15, 0.10, false, "turn the mouse around (180)"),
                 makeStep({press(Key::WheelDown)}, wallAt, cfg.jumpBufferTime + 0.02, cfg.wallJumpGraceTime - 0.02, false,
                          "jump as you touch the wall"),
                 makeStep({press(Key::W, true)}, wallAt + 0.10, 0.10, 0.25, false, "W: run on the way you came")},
                {{R, "250 u/s"}, {wallAt, "WALL"}},
                "Finish the turn before the wall jump, so you already face where you are going."};
        c.tier = Tier::Intermediate;
        c.course = "Course: Intermediate";
        combos.push_back(std::move(c));
    }
    {
        // 옆 탭스: 오른쪽으로 약 90도
        const double jumpAt = slideAt + 0.10;
        const double turnAt = jumpAt + 0.12;
        Combo c{Move::TapStrafe, "Side Tap (90)",
                {sprint(), slide(0.25),
                 makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "slide jump"),
                 makeStep({release(Key::W), press(Key::D, true), press(Key::MouseRight)}, turnAt, 0.12 - k, 0.25, false,
                          "release W, hold D, turn mouse right")},
                {{R, "250 u/s"}, {slideAt, "SLIDE"}, {jumpAt + A, "LAND"}},
                "Each Wheel up turns up to 20 degrees: 5 taps for a corner. Keep turning the mouse with it."};
        addTaps(c, turnAt + 0.15, 5, 0.07);
        c.tier = Tier::Intermediate;
        c.course = "Course: Intermediate";
        combos.push_back(std::move(c));
    }
    {
        // 180도 탭스: 한 번 체공 안에 9번 (20도 x 9 = 180도)
        const double jumpAt = slideAt + 0.10;
        const double turnAt = jumpAt + 0.12;
        Combo c{Move::TapStrafe, "180 Tap Strafe",
                {sprint(), slide(0.25),
                 makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "slide jump"),
                 makeStep({release(Key::W), pressAny(Key::A, true), pressAny(Key::MouseLeft)}, turnAt, 0.12 - k, 0.25, false,
                          "release W, hold A or D, turn the mouse all the way around")},
                {{R, "250 u/s"}, {slideAt, "SLIDE"}, {jumpAt + A, "LAND"}},
                "9 taps in one jump: roll the wheel fast (18+ per second) while the mouse turns 180."};
        addTaps(c, turnAt + 0.15, 9, 0.055);
        c.tier = Tier::Intermediate;
        c.course = "Course: Intermediate";
        combos.push_back(std::move(c));
    }

    // ---- 상급 ----
    {
        // 연속 탭스: 한 번 체공 안에 왼쪽으로 꺾었다가 오른쪽으로 다시 꺾는다
        const double jumpAt = slideAt + 0.10;
        const double turnAt = jumpAt + 0.12;
        const double switchAt = turnAt + 0.15 + 0.07 * 3 + 0.02;
        Combo c{Move::TapStrafe, "Chain Tap (L > R)",
                {sprint(), slide(0.25),
                 makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "slide jump"),
                 makeStep({release(Key::W), press(Key::A, true), press(Key::MouseLeft)}, turnAt, 0.12 - k, 0.20, false,
                          "release W, hold A, turn mouse left")},
                {{R, "250 u/s"}, {slideAt, "SLIDE"}, {jumpAt + A, "LAND"}},
                "Switch A to D and mouse left to right in one move, then keep rolling the wheel."};
        addTaps(c, turnAt + 0.15, 3, 0.07);
        c.steps.push_back(makeStep({release(Key::A), press(Key::D, true), press(Key::MouseRight)}, switchAt, 0.05, 0.10, false,
                                   "switch: release A, hold D, mouse right"));
        addTaps(c, switchAt + 0.10, 3, 0.07);
        c.tier = Tier::Advanced;
        c.course = "Course: Advanced";
        combos.push_back(std::move(c));
    }
    return combos;
}

std::string stepText(const ComboStep& s) {
    std::string out;
    for (const Token& t : s.tokens) {
        if (!out.empty()) out += " + ";
        if (t.release) out += "release ";
        out += tokenKeyName(t);
    }
    return out;
}

std::string comboText(const Combo& c) {
    std::string out;
    std::string prev;
    std::string prevHint;
    for (const ComboStep& s : c.steps) {
        const std::string text = stepText(s);
        // 같은 휠 연타 칸(설명도 같음)이 이어지면 한 번만 쓴다 ("Wheel up"). 다른 동작이면 따로 쓴다 (월 바운스: 점프 > 벽 점프)
        const bool wheel = s.tokens.size() == 1 && (s.tokens[0].key == Key::WheelUp || s.tokens[0].key == Key::WheelDown);
        if (wheel && text == prev && std::string(s.hint) == prevHint) continue;
        if (!out.empty()) out += "  >  ";
        out += text;
        prev = text;
        prevHint = s.hint;
    }
    return out;
}

// ---------------------------------------------------------------------------
// 입력 묶기
// ---------------------------------------------------------------------------

std::vector<InputGroup> groupInputs(const std::vector<KeyEvent>& events, const std::array<bool, kKeyCount>& showRelease,
                                    double window) {
    // 묶음마다 이름 목록을 모은 뒤 "W + Shift" 처럼 만든다. 같은 키 연타는 한 번만 쓴다 ("Wheel up")
    std::vector<InputGroup> groups;
    std::vector<std::vector<std::string>> parts;
    std::vector<double> lastOf;  // 묶음의 마지막 입력 시각
    double prevTime = 0.0;
    for (const KeyEvent& e : events) {
        if (!e.down && !showRelease[index(e.key)]) continue;
        std::string text = e.down ? keyName(e.key) : std::string("release ") + keyName(e.key);
        if (groups.empty() || e.time - groups.back().time > window) {
            const double gap = groups.empty() ? 0.0 : e.time - prevTime;
            groups.push_back({std::string(), e.time, gap});
            parts.emplace_back();
            lastOf.push_back(e.time);
        }
        lastOf.back() = e.time;
        auto& list = parts.back();
        if (std::find(list.begin(), list.end(), text) == list.end()) list.push_back(std::move(text));
        prevTime = e.time;
    }
    for (std::size_t g = 0; g < groups.size(); ++g) {
        for (const std::string& name : parts[g]) {
            if (!groups[g].text.empty()) groups[g].text += " + ";
            groups[g].text += name;
        }
    }
    // 연타: 바로 앞 묶음과 같은 키를 kRepeatMerge 초 안에 또 눌렀으면 앞 묶음에 합친다
    constexpr double kRepeatMerge = 0.25;
    std::vector<InputGroup> merged;
    double mergedLast = 0.0;  // 합친 마지막 묶음의 마지막 입력 시각
    for (std::size_t g = 0; g < groups.size(); ++g) {
        if (!merged.empty() && merged.back().text == groups[g].text && groups[g].gap <= kRepeatMerge) {
            mergedLast = lastOf[g];
            continue;
        }
        if (!merged.empty()) groups[g].gap = groups[g].time - mergedLast;
        mergedLast = lastOf[g];
        merged.push_back(std::move(groups[g]));
    }
    return merged;
}

std::array<bool, kKeyCount> releaseKeysOf(const Combo& c, bool includeHolds) {
    std::array<bool, kKeyCount> out{};
    for (const ComboStep& s : c.steps)
        for (const Token& t : s.tokens)
            if (t.release || (includeHolds && t.hold)) out[index(t.key)] = out[index(t.anySide ? mirrorKey(t.key) : t.key)] = true;
    return out;
}

// ---------------------------------------------------------------------------
// 1단계: 순서 검사
// ---------------------------------------------------------------------------

void CommandCheck::start(const Combo* combo, const std::array<bool, kKeyCount>& held) {
    combo_ = combo;
    state_ = State::Waiting;
    step_ = 0;
    done_.clear();
    failReason_.clear();
    keys_.clear();
    successCount_ = 0;
    attemptCount_ = 0;
    down_ = held;
}

bool CommandCheck::tokenDone(std::size_t i, std::size_t j) const {
    return i < done_.size() && j < done_[i].size() && done_[i][j];
}

bool CommandCheck::stepDone(std::size_t i) const {
    if (i >= done_.size()) return false;
    return std::all_of(done_[i].begin(), done_[i].end(), [](bool b) { return b; });
}

bool CommandCheck::relevant(const KeyEvent& e) const {
    for (const ComboStep& s : combo_->steps)
        for (const Token& t : s.tokens)
            if (tokenKeyIs(t, e.key)) return true;
    return false;
}

void CommandCheck::fail(const std::string& reason, double time) {
    state_ = State::Fail;
    failReason_ = reason;
    resultTime_ = time;
}

void CommandCheck::finishStepIfDone(double time) {
    while (state_ == State::Running && stepDone(step_)) {
        ++step_;
        if (step_ >= combo_->steps.size()) {
            state_ = State::Success;
            ++successCount_;
            resultTime_ = time;
            return;
        }
        applyHeld();
    }
}

void CommandCheck::applyHeld() {
    if (state_ != State::Running) return;
    const ComboStep& cur = combo_->steps[step_];
    for (std::size_t j = 0; j < cur.tokens.size(); ++j) {
        const Token& t = cur.tokens[j];
        if (!heldCounts(cur, t)) continue;
        if (const auto k = downKey(down_, t, side_)) {
            done_[step_][j] = true;
            lockSide(side_, t, *k);
        }
    }
}

void CommandCheck::onKey(const KeyEvent& e) {
    if (!combo_) return;
    const bool wasDown = down_[index(e.key)];
    down_[index(e.key)] = e.down && e.key != Key::WheelUp && e.key != Key::WheelDown;

    if (state_ == State::Success || state_ == State::Fail) {
        if (!e.down || e.time - resultTime_ < kResultHold) return;
        state_ = State::Waiting;
    }
    if (state_ == State::Waiting) {
        if (!e.down || !relevant(e) || isMouse(e.key)) return;  // 마우스는 늘 움직이므로 시도를 시작하지 않는다
        state_ = State::Running;
        step_ = 0;
        done_.assign(combo_->steps.size(), {});
        for (std::size_t i = 0; i < combo_->steps.size(); ++i) done_[i].assign(combo_->steps[i].tokens.size(), false);
        failReason_.clear();
        keys_.clear();
        side_ = 0;
        wrongMouse_ = false;
        ++attemptCount_;
        applyHeld();  // 예: W 를 누르고 있다가 Shift 로 시작
    }
    keys_.push_back(e);
    lastInput_ = e.time;
    if (!relevant(e)) return;
    if (e.down && wasDown) return;  // 키 반복

    const ComboStep& cur = combo_->steps[step_];

    // 1) 지금 칸의 키
    for (std::size_t j = 0; j < cur.tokens.size(); ++j) {
        if (done_[step_][j] || !tokenMatches(cur.tokens[j], e, side_)) continue;
        if (cur.ordered) {
            for (std::size_t jj = 0; jj < j; ++jj) {
                if (!done_[step_][jj]) {
                    fail(std::string(keyName(e.key)) + " before " + tokenKeyName(cur.tokens[jj]) + " - press " +
                             stepText(cur) + " in this order (together is OK)",
                         e.time);
                    return;
                }
            }
        }
        done_[step_][j] = true;
        lockSide(side_, cur.tokens[j], e.key);
        finishStepIfDone(e.time);
        return;
    }
    // 1-1) 고른 쪽의 반대 키: 키보드는 바로 실패, 마우스는 세지 않고 기억만 한다 (마우스는 1카운트만 흔들려도 방향이 바뀐다)
    if (e.down && side_ != 0 && keySide(e.key) == -side_) {
        for (std::size_t j = 0; j < cur.tokens.size(); ++j) {
            if (done_[step_][j] || !tokenMatches(cur.tokens[j], e)) continue;
            if (isMouse(e.key)) {
                wrongMouse_ = true;
                return;
            }
            fail(std::string(keyName(e.key)) + " is the other side - you chose " + sideName(side_) + ", keep the same side", e.time);
            return;
        }
    }
    if (isMouse(e.key)) return;  // 마우스는 순서 위반으로 보지 않는다 (시선은 늘 움직인다)

    // 2) 누르고 있어야 하는 키를 일찍 뗌 (이전 칸의 hold, 또는 이번 칸에서 이미 누른 hold)
    if (!e.down) {
        auto heldViolation = [&](std::size_t stepIndex) {
            const ComboStep& s = combo_->steps[stepIndex];
            for (std::size_t j = 0; j < s.tokens.size(); ++j) {
                const Token& t = s.tokens[j];
                if (t.hold && !t.release && tokenKeyIs(t, e.key, side_) && done_[stepIndex][j]) return true;
            }
            return false;
        };
        if ((step_ > 0 && heldViolation(step_ - 1)) || heldViolation(step_)) {
            fail(std::string("released ") + keyName(e.key) + " too early - keep it down until " + stepText(cur), e.time);
        }
        return;
    }

    // 3) 뒤 칸의 키를 먼저 누름
    for (std::size_t i = step_ + 1; i < combo_->steps.size(); ++i) {
        for (const Token& t : combo_->steps[i].tokens) {
            if (tokenMatches(t, e)) {
                fail(std::string("expected ") + stepText(cur) + ", got " + keyName(e.key), e.time);
                return;
            }
        }
    }
}

void CommandCheck::update(double now) {
    if (state_ == State::Running && now - lastInput_ > kTimeout) {
        if (wrongMouse_) {
            const ComboStep& cur = combo_->steps[step_];
            for (std::size_t j = 0; j < cur.tokens.size(); ++j) {
                if (!done_[step_][j] && cur.tokens[j].anySide && isMouse(cur.tokens[j].key)) {
                    fail(std::string("turned the mouse the other way - you chose ") + sideName(side_) + ", turn the same way", now);
                    return;
                }
            }
        }
        fail("stopped at step " + std::to_string(step_ + 1) + ": " + stepText(combo_->steps[step_]), now);
    }
}

// ---------------------------------------------------------------------------
// 트레이너 흐름
// ---------------------------------------------------------------------------

Trainer::Trainer(std::vector<Combo> combos) : combos_(std::move(combos)), progress_(combos_.size()) {}

void Trainer::setCombos(std::vector<Combo> combos) {
    combos_ = std::move(combos);
    progress_.resize(combos_.size());
    screen_ = Screen::Menu;
    command_.start(nullptr);
    current_ = std::min(current_, combos_.empty() ? std::size_t{0} : combos_.size() - 1);
    selection_ = std::min(selection_, menuItemCount() - 1);
}

bool Trainer::practiced(Move m) const {
    for (std::size_t i = 0; i < combos_.size(); ++i)
        if (combos_[i].move == m) return progress_[i].practiced;
    return false;
}

int Trainer::practicedCount() const {
    int n = 0;
    for (const MoveProgress& p : progress_) n += p.practiced ? 1 : 0;
    return n;
}

bool Trainer::takeMapTestRequest() {
    const bool r = mapTestRequest_;
    mapTestRequest_ = false;
    return r;
}

void Trainer::openCommand(std::size_t i) {
    current_ = i;
    screen_ = Screen::Command;
    command_.start(&combos_[i], keysDown_);
    lastCommandSuccess_ = 0;
}

void Trainer::onNav(Nav n, double) {
    switch (screen_) {
        case Screen::Menu: {
            const std::size_t count = menuItemCount();
            if (n == Nav::Up) selection_ = (selection_ + count - 1) % count;
            if (n == Nav::Down) selection_ = (selection_ + 1) % count;
            if (n == Nav::Enter) {
                if (selection_ < combos_.size()) {
                    openCommand(selection_);
                } else {
                    mapTestRequest_ = true;
                }
            }
            break;
        }
        case Screen::Command:
            if (n == Nav::Enter) mapTestRequest_ = true;
            if (n == Nav::Back) screen_ = Screen::Menu;
            break;
    }
}

void Trainer::onKey(const KeyEvent& e) {
    keysDown_[index(e.key)] = e.down && e.key != Key::WheelUp && e.key != Key::WheelDown;
    if (screen_ == Screen::Command) command_.onKey(e);
}

void Trainer::update(double now) {
    if (screen_ != Screen::Command) return;
    command_.update(now);
    if (command_.successCount() != lastCommandSuccess_) {
        MoveProgress& p = progress_[current_];
        p.commandOk += command_.successCount() - lastCommandSuccess_;
        p.practiced = p.commandOk > 0;
        lastCommandSuccess_ = command_.successCount();
    }
}

}  // namespace game
