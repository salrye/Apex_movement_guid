#include "trainer.hpp"

#include <algorithm>
#include <cmath>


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

bool heldCounts(const ComboStep& s, const Token& t) {
    if (t.release) return false;
    return isMouse(t.key) || (t.hold && !s.earlyFails);
}

bool tokenMatches(const Token& t, const KeyEvent& e) {
    if (t.release) return !e.down && e.key == t.key;
    if (!e.down) return false;
    return e.key == t.key || (t.key == Key::Space && e.key == Key::WheelDown);
}

namespace {

bool sameKey(Key tokenKey, Key eventKey) {
    return tokenKey == eventKey || (tokenKey == Key::Space && eventKey == Key::WheelDown);
}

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
                           makeStep({release(Key::W), press(Key::A, true)}, jumpAt + 0.12, 0.12 - k, 0.25, false,
                                    "release W, hold A, turn mouse left")},
                          {{R, "250 u/s"}, {jumpAt + A, "LAND"}},
                          "Turn the mouse smoothly toward A. Turning too fast loses speed."});
    }
    {
        Combo c{Move::BunnyHop, "Bunny Hop",
                {makeStep({press(Key::Space)}, 0.0, 0.15, 0.15, false, "jump")},
                {},
                "A jump up to 0.1s before landing is buffered: spam Wheel down near the ground."};
        // 착지 틱(또는 그 다음 틱)에 점프. 착지 전 jumpBufferTime 안에 누른 점프도 착지 틱에 나간다
        for (const double land : t.hopLands) {
            c.steps.push_back(makeStep({press(Key::Space)}, land, cfg.jumpBufferTime - k, k, false, "jump on landing"));
            c.cues.push_back({land, "LAND"});
        }
        combos.push_back(std::move(c));
    }
    {
        const double jumpAt = slideAt + 0.10;
        const double wallAt = jumpAt + 0.35;
        combos.push_back({Move::WallBounce, "Wall Bounce",
                          {sprint(), slide(0.25),
                           makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "slide jump at the wall"),
                           makeStep({press(Key::Space)}, wallAt + 0.02, cfg.jumpBufferTime + 0.02,
                                    cfg.wallJumpGraceTime - 0.02, false, "jump as you touch the wall"),
                           makeStep({release(Key::W)}, wallAt + 0.15, 0.10, 0.30, false, "release W, steer A/D")},
                          {{R, "250 u/s"}, {slideAt, "SLIDE"}, {wallAt, "WALL"}},
                          "Up to 3 wall jumps per airtime. Speed along the wall is kept."});
    }
    {
        // 탭 스트레이프: 슬라이드 점프 → 공중에서 W 떼고 A + 마우스 왼쪽 → 휠 업 연타 (0.08초 간격 칸 4개)
        const double jumpAt = slideAt + 0.10;
        const double turnAt = jumpAt + 0.12;
        Combo c{Move::TapStrafe, "Tap Strafe",
                {sprint(), slide(0.25),
                 makeStep({press(Key::Space)}, jumpAt, 0.10 - k, 0.25, true, "slide jump"),
                 makeStep({release(Key::W), press(Key::A, true), press(Key::MouseLeft)}, turnAt, 0.12 - k, 0.25, false,
                          "in the air: release W, hold A, turn mouse left")},
                {{R, "250 u/s"}, {slideAt, "SLIDE"}, {jumpAt + A, "LAND"}},
                "Holding W does nothing: only NEW forward presses (Wheel up) turn you. Mouse and A the same way."};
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
                 makeStep({press(Key::Space)}, jumpAt, 0.15, 0.40, false, "run at the wall at an angle, jump"),
                 makeStep({press(Key::Space)}, wallAt, cfg.jumpBufferTime + 0.02, cfg.wallJumpGraceTime - 0.02, false,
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
                 makeStep({press(Key::Space)}, jumpAt, 0.15, 0.40, false, "jump at the wall"),
                 makeStep({press(Key::MouseLeft)}, wallAt - 0.15, 0.15, 0.10, false, "turn the mouse around (180)"),
                 makeStep({press(Key::Space)}, wallAt, cfg.jumpBufferTime + 0.02, cfg.wallJumpGraceTime - 0.02, false,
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
                 makeStep({release(Key::W), press(Key::A, true), press(Key::MouseLeft)}, turnAt, 0.12 - k, 0.25, false,
                          "release W, hold A, turn mouse all the way around")},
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
        out += keyName(t.key);
    }
    return out;
}

std::string comboText(const Combo& c) {
    std::string out;
    std::string prev;
    for (const ComboStep& s : c.steps) {
        const std::string text = stepText(s);
        // 휠 연타 칸이 이어지면 한 번만 쓴다 ("Wheel up")
        const bool wheel = s.tokens.size() == 1 && (s.tokens[0].key == Key::WheelUp || s.tokens[0].key == Key::WheelDown);
        if (wheel && text == prev) continue;
        if (!out.empty()) out += "  >  ";
        out += text;
        prev = text;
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
            if (t.release || (includeHolds && t.hold)) out[index(t.key)] = true;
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
            if (sameKey(t.key, e.key)) return true;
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
        if (heldCounts(cur, t) && down_[index(t.key)]) done_[step_][j] = true;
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
        if (done_[step_][j] || !tokenMatches(cur.tokens[j], e)) continue;
        if (cur.ordered) {
            for (std::size_t jj = 0; jj < j; ++jj) {
                if (!done_[step_][jj]) {
                    fail(std::string(keyName(e.key)) + " before " + keyName(cur.tokens[jj].key) + " - press " +
                             stepText(cur) + " in this order (together is OK)",
                         e.time);
                    return;
                }
            }
        }
        done_[step_][j] = true;
        finishStepIfDone(e.time);
        return;
    }
    if (isMouse(e.key)) return;  // 마우스는 순서 위반으로 보지 않는다 (시선은 늘 움직인다)

    // 2) 누르고 있어야 하는 키를 일찍 뗌 (이전 칸의 hold, 또는 이번 칸에서 이미 누른 hold)
    if (!e.down) {
        auto heldViolation = [&](std::size_t stepIndex) {
            const ComboStep& s = combo_->steps[stepIndex];
            for (std::size_t j = 0; j < s.tokens.size(); ++j) {
                const Token& t = s.tokens[j];
                if (t.hold && !t.release && t.key == e.key && done_[stepIndex][j]) return true;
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
        fail("stopped at step " + std::to_string(step_ + 1) + ": " + stepText(combo_->steps[step_]), now);
    }
}

// ---------------------------------------------------------------------------
// 2단계: 리듬
// ---------------------------------------------------------------------------

const char* gradeName(Grade g) {
    switch (g) {
        case Grade::None: return "";
        case Grade::Perfect: return "PERFECT";
        case Grade::Good: return "GOOD";
        case Grade::Early: return "EARLY";
        case Grade::Late: return "LATE";
        case Grade::Miss: return "MISS";
    }
    return "";
}

void RhythmRun::start(const Combo* combo, double now, double rate, const std::array<bool, kKeyCount>& held) {
    combo_ = combo;
    startReal_ = now;
    rate_ = rate;
    finished_ = false;
    finishReal_ = 0.0;
    results_.assign(combo->steps.size(), {});
    hitTimes_.assign(combo->steps.size(), {});
    for (std::size_t i = 0; i < combo->steps.size(); ++i) {
        results_[i].assign(combo->steps[i].tokens.size(), TokenResult{});
        hitTimes_[i].assign(combo->steps[i].tokens.size(), 0.0);
    }
    marks_.clear();
    down_ = held;
}

void RhythmRun::onKey(const KeyEvent& e) {
    if (!combo_ || finished_) return;
    const double tau = gameTime(e.time);
    marks_.push_back({e.key, e.down, tau});
    down_[index(e.key)] = e.down && e.key != Key::WheelUp && e.key != Key::WheelDown;
    const auto& steps = combo_->steps;

    // 1) 창 안 → 맞춤
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const ComboStep& s = steps[i];
        if (tau < s.windowStart() || tau > s.windowEnd()) continue;
        for (std::size_t j = 0; j < s.tokens.size(); ++j) {
            TokenResult& r = results_[i][j];
            if (r.grade != Grade::None || !tokenMatches(s.tokens[j], e)) continue;
            r.hasOffset = true;
            r.offset = tau - s.time;
            r.grade = std::abs(r.offset) <= kPerfect ? Grade::Perfect : Grade::Good;
            hitTimes_[i][j] = tau;
            if (s.ordered) {  // 앞 토큰보다 먼저 누름 → 실패 (같은 순간은 허용)
                for (std::size_t jj = 0; jj < j; ++jj) {
                    if (!isHit(results_[i][jj].grade)) {
                        r.grade = Grade::Early;
                        break;
                    }
                }
            }
            return;
        }
    }
    // 2) 창보다 조금 이르게
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const ComboStep& s = steps[i];
        if (tau >= s.windowStart() || tau < s.windowStart() - kMargin) continue;
        for (std::size_t j = 0; j < s.tokens.size(); ++j) {
            TokenResult& r = results_[i][j];
            if (r.grade != Grade::None || !tokenMatches(s.tokens[j], e)) continue;
            r.hasOffset = true;
            r.offset = tau - s.time;
            if (s.earlyFails) r.grade = Grade::Early;  // 아니면 기록만 (게임이 일찍 누른 입력을 받아 준다)
            return;
        }
    }
    // 3) 창이 끝난 직후 = 늦음
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const ComboStep& s = steps[i];
        if (tau <= s.windowEnd() || tau > s.windowEnd() + kMargin) continue;
        for (std::size_t j = 0; j < s.tokens.size(); ++j) {
            TokenResult& r = results_[i][j];
            const bool open = r.grade == Grade::None || (r.grade == Grade::Miss && !r.hasOffset);
            if (!open || !tokenMatches(s.tokens[j], e)) continue;
            r.hasOffset = true;
            r.offset = tau - s.time;
            r.grade = Grade::Late;
            return;
        }
    }
}

void RhythmRun::update(double now) {
    if (!combo_ || finished_) return;
    const double tau = gameTime(now);
    // 미리 누르고 있어도 되는 키(마우스 방향, 달리기 칸의 W 등): 창 안에서 누르고 있으면 맞춤
    for (std::size_t i = 0; i < combo_->steps.size(); ++i) {
        const ComboStep& s = combo_->steps[i];
        if (tau < s.windowStart() || tau > s.windowEnd()) continue;
        for (std::size_t j = 0; j < s.tokens.size(); ++j) {
            const Token& t = s.tokens[j];
            TokenResult& r = results_[i][j];
            if (!heldCounts(s, t) || r.grade != Grade::None || !down_[index(t.key)]) continue;
            r.hasOffset = true;
            r.offset = tau - s.time;
            r.grade = std::abs(r.offset) <= kPerfect ? Grade::Perfect : Grade::Good;
        }
    }
    double lastEnd = 0.0;
    for (std::size_t i = 0; i < combo_->steps.size(); ++i) {
        const ComboStep& s = combo_->steps[i];
        lastEnd = std::max(lastEnd, s.windowEnd());
        if (tau <= s.windowEnd()) continue;
        for (TokenResult& r : results_[i]) {
            if (r.grade != Grade::None) continue;
            r.grade = (r.hasOffset && r.offset < 0.0) ? Grade::Early : Grade::Miss;
        }
    }
    if (tau > lastEnd + kTail) {
        finished_ = true;
        finishReal_ = now;
    }
}

Grade RhythmRun::stepGrade(std::size_t step) const {
    auto rank = [](Grade g) {
        switch (g) {
            case Grade::Perfect: return 1;
            case Grade::Good: return 2;
            case Grade::Early:
            case Grade::Late: return 3;
            case Grade::Miss: return 4;
            case Grade::None: return 0;
        }
        return 0;
    };
    Grade worst = Grade::None;
    bool pending = false;
    for (const TokenResult& r : results_[step]) {
        if (r.grade == Grade::None) {
            pending = true;
            continue;
        }
        if (rank(r.grade) > rank(worst)) worst = r.grade;
    }
    if (pending && (worst == Grade::None || isHit(worst))) return Grade::None;
    return worst;
}

bool RhythmRun::success() const {
    if (!finished_) return false;
    for (const auto& step : results_)
        for (const TokenResult& r : step)
            if (!isHit(r.grade)) return false;
    return true;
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
    rhythm_ = RhythmRun{};
    current_ = std::min(current_, combos_.empty() ? std::size_t{0} : combos_.size() - 1);
    selection_ = std::min(selection_, menuItemCount() - 1);
}

double Trainer::slowRate(int attempt) { return std::min(0.25 + 0.05 * static_cast<double>(attempt), 0.70); }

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

void Trainer::openRhythm(double now) {
    screen_ = Screen::Rhythm;
    stage_ = progress_[current_].slowAttempts >= kSlowAttempts ? Stage::Real : Stage::Slow;
    startRhythmAttempt(now);
}

void Trainer::startRhythmAttempt(double now) {
    const double rate = stage_ == Stage::Slow ? slowRate(progress_[current_].slowAttempts) : 1.0;
    rhythm_.start(&combos_[current_], now, rate, keysDown_);
    recorded_ = false;
}

void Trainer::onNav(Nav n, double now) {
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
            if (n == Nav::Enter) openRhythm(now);
            if (n == Nav::Back) screen_ = Screen::Menu;
            break;
        case Screen::Rhythm:
            if (n == Nav::Enter) {
                if (stage_ == Stage::Slow) {
                    stage_ = Stage::Real;  // 슬로 모션 건너뛰기
                    startRhythmAttempt(now);
                } else {
                    mapTestRequest_ = true;
                }
            }
            if (n == Nav::Back) screen_ = Screen::Menu;
            break;
    }
}

void Trainer::onKey(const KeyEvent& e) {
    keysDown_[index(e.key)] = e.down && e.key != Key::WheelUp && e.key != Key::WheelDown;
    if (screen_ == Screen::Command) command_.onKey(e);
    if (screen_ == Screen::Rhythm) rhythm_.onKey(e);
}

void Trainer::update(double now) {
    if (screen_ == Screen::Command) {
        command_.update(now);
        if (command_.successCount() != lastCommandSuccess_) {
            progress_[current_].commandOk += command_.successCount() - lastCommandSuccess_;
            lastCommandSuccess_ = command_.successCount();
        }
        return;
    }
    if (screen_ != Screen::Rhythm) return;

    rhythm_.update(now);
    if (!rhythm_.finished()) return;
    MoveProgress& p = progress_[current_];
    if (!recorded_) {
        recorded_ = true;
        if (stage_ == Stage::Slow) {
            ++p.slowAttempts;
        } else {
            ++p.rhythmTries;
            p.practiced = true;
            if (rhythm_.success()) {
                ++p.rhythmHits;
                ++p.streak;
                p.bestStreak = std::max(p.bestStreak, p.streak);
            } else {
                p.streak = 0;
            }
        }
    }
    if (now - rhythm_.finishTime() >= kResultShow) {
        if (stage_ == Stage::Slow && p.slowAttempts >= kSlowAttempts) stage_ = Stage::Real;
        startRhythmAttempt(now);
    }
}

}  // namespace game
