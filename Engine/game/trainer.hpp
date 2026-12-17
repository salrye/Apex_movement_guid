// 무빙 트레이너: 캐릭터 없이 "키 입력"만으로 기술을 익히는 3단계 연습.
//   1단계 커맨드: 기술의 키 조합(예: W + Shift > Ctrl > Space)을 보여주고, 사용자가 실제로 누른 순서를 검사한다.
//   2단계 리듬:   각 입력의 타이밍 창(물리 엔진에서 구한 최소/최대 틱)을 리듬게임처럼 따라 누른다.
//                 처음 10회는 슬로 모션(점점 빨라짐), 그 뒤(또는 Enter) 실제 속도.
//   3단계 맵 테스트: 캐릭터로 맵에서 직접 해 본다 (연습한 기술의 커맨드만 표시). 이 부분은 각 플랫폼 코드가 맡는다.
// 렌더링·플랫폼과 무관하므로 테스트에서도 그대로 쓴다.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "moves.hpp"
#include "movephys/collision.hpp"
#include "movephys/config.hpp"
#include "movephys/movement.hpp"

namespace game {

// ---------------------------------------------------------------------------
// 키와 입력 이벤트
// ---------------------------------------------------------------------------

/// MouseLeft / MouseRight = 마우스를 왼쪽/오른쪽으로 돌리는 중 (누름 = 돌리기 시작, 뗌 = 멈춤)
enum class Key : std::uint8_t { W, A, S, D, Shift, Ctrl, Space, E, WheelUp, WheelDown, MouseLeft, MouseRight };
inline constexpr std::size_t kKeyCount = 12;
inline std::size_t index(Key k) { return static_cast<std::size_t>(k); }
inline bool isMouse(Key k) { return k == Key::MouseLeft || k == Key::MouseRight; }
const char* keyName(Key k);

struct KeyEvent {
    Key key;
    bool down;    // true = 누름, false = 뗌 (휠은 누름만 있다)
    double time;  // 실제 시간(초)
};

// ---------------------------------------------------------------------------
// 커맨드 정의
// ---------------------------------------------------------------------------

/// 커맨드 한 칸 안의 동작 하나
struct Token {
    Key key;
    bool release = false;  // true = 떼기
    bool hold = false;     // 누른 뒤 다음 칸을 다 누를 때까지 누르고 있어야 한다
    bool anySide = false;  // 좌우 아무 쪽이나: A 는 D, Mouse L 은 Mouse R 도 된다 ("A/D", "Mouse L/R" 로 표시)
};

/// 좌우 짝 키 (A ↔ D, Mouse L ↔ Mouse R). 짝이 없으면 그대로
Key mirrorKey(Key k);
/// 좌우 쪽: A, Mouse L = -1 (왼쪽), D, Mouse R = +1 (오른쪽), 나머지 = 0
int keySide(Key k);
/// 토큰 키에 이 키가 해당하는가 (Space ← 휠 다운, anySide 면 반대쪽 키도).
/// side 가 0 이 아니면 anySide 토큰은 그쪽 키만 된다 (한 시도 안에서 A 를 골랐으면 마우스도 L 만)
bool tokenKeyIs(const Token& t, Key k, int side = 0);
/// "A", "A/D", "Mouse L/R"
std::string tokenKeyName(const Token& t);

/// Space 토큰은 휠 다운으로도 된다 (Apex 처럼 점프를 휠에 묶은 경우)
bool tokenMatches(const Token& t, const KeyEvent& e, int side = 0);

/// 커맨드 한 칸 = 함께 누르는 키들 + 타이밍 창
struct ComboStep {
    std::vector<Token> tokens;
    double time = 0.0;        // 이상적인 시각 (초, 커맨드 시작 기준, 실제 속도)
    double early = 0.1;       // 판정 창 = [time - early, time + late]
    double late = 0.1;
    bool earlyFails = true;   // 창보다 일찍 누르면 실패 (false = 일찍 누른 것은 무시: 점프 버퍼처럼 게임이 받아 줌)
    bool ordered = false;     // 칸 안의 키를 적힌 순서대로 눌러야 한다 (동시는 허용)
    const char* hint = "";

    double windowStart() const { return time - early; }
    double windowEnd() const { return time + late; }
};

/// 입력이 아닌 게임 상황 표시 (예: "250 u/s", "LAND", "WALL")
struct ComboCue {
    double time;
    const char* label;
};

/// 난이도 (참고 강의: 에이펙스 무빙 강의 초급자편 / 중급자편 / 상급자편 의 챕터 구성)
enum class Tier { Beginner, Intermediate, Advanced };
inline const char* tierName(Tier t) {
    switch (t) {
        case Tier::Beginner: return "BEGINNER";
        case Tier::Intermediate: return "INTERMEDIATE";
        case Tier::Advanced: return "ADVANCED";
    }
    return "";
}

struct Combo {
    Move move;  // 맵 테스트 판정에 쓰는 기술 (변형 기술은 원래 기술: 180도 탭스 → TapStrafe)
    const char* name;
    std::vector<ComboStep> steps;
    std::vector<ComboCue> cues;
    const char* tip;
    Tier tier = Tier::Beginner;
    const char* course = nullptr;  // 맵 테스트 시작 위치 (TestMap::spawns 이름). nullptr = move 의 가이드맵
};

/// 물리 엔진으로 잰 기준 시간
struct ComboTimings {
    double reach = 0.0;  // 서 있다가 W + Shift 로 슬라이드 가능 속도(slideStartSpeed)까지 걸리는 시간
    double air = 0.0;    // 평지에서 점프 → 착지까지 걸리는 시간
    double tick = 0.0;   // 물리 한 틱
    std::vector<double> hopLands;  // 0초에 점프하고 착지할 때마다 바로 다시 뛸 때, 착지 시각 3개 (버니합)
    std::vector<double> slideHopLands;  // 같은데 Ctrl 을 계속 누르고 (슬라이딩 버니합: 웅크린 채 착지)
};
/// 넓은 평지에서 물리 한 틱을 진행하는 함수 (엔진을 어떻게 링크했는지는 호출하는 쪽이 정한다: Unreal 은 플러그인 함수)
using FlatTick = std::function<void(movephys::Player&, const movephys::Input&)>;
ComboTimings measureTimings(const movephys::MovementConfig& cfg, const FlatTick& tick);

/// 엔진을 직접 링크한 경우 (raylib 샌드박스, 테스트)
inline ComboTimings measureTimings(const movephys::MovementConfig& cfg) {
    auto world = std::make_shared<movephys::BoxWorld>(
        std::vector<movephys::AABB>{movephys::AABB::fromSize(-100000, -100000, -50, 200000, 200000, 50)});
    return measureTimings(cfg, [world, &cfg](movephys::Player& p, const movephys::Input& in) {
        movephys::tickPlayer(p, in, *world, cfg, cfg.dt());
    });
}

/// 집라인을 뺀 무빙 커맨드. 난이도 순서 (초급 → 중급 → 상급), 같은 난이도 안에서는 쉬운 것부터
std::vector<Combo> buildCombos(const movephys::MovementConfig& cfg, const ComboTimings& t);
inline std::vector<Combo> buildCombos(const movephys::MovementConfig& cfg) { return buildCombos(cfg, measureTimings(cfg)); }

/// "W + Shift", "release W + A"
std::string stepText(const ComboStep& s);
/// "W + Shift  >  Ctrl  >  Space"
std::string comboText(const Combo& c);

// ---------------------------------------------------------------------------
// 사용자가 누른 키를 "조합 + 순서"로 묶어서 보여주기
// ---------------------------------------------------------------------------

struct InputGroup {
    std::string text;  // "W + Shift"
    double time;       // 묶음의 첫 입력 시각
    double gap;        // 앞 묶음과의 간격(초). 첫 묶음은 0
};

/// window 초 안에 연달아 누른 키는 "+" 로 묶는다. 뗀 입력은 showRelease[key] 인 키만 "release X" 로 넣는다.
std::vector<InputGroup> groupInputs(const std::vector<KeyEvent>& events, const std::array<bool, kKeyCount>& showRelease,
                                    double window = 0.08);

/// 커맨드에 "떼기"가 들어 있는 키 (입력 표시에서 뗀 것도 보여줄 키). includeHolds = 누르고 있어야 하는 키도 포함
std::array<bool, kKeyCount> releaseKeysOf(const Combo& c, bool includeHolds = false);

// ---------------------------------------------------------------------------
// 1단계: 순서 검사
// ---------------------------------------------------------------------------

class CommandCheck {
public:
    enum class State { Waiting, Running, Success, Fail };

    /// held = 시작할 때 이미 누르고 있는 키
    void start(const Combo* combo, const std::array<bool, kKeyCount>& held = {});
    void onKey(const KeyEvent& e);
    void update(double now);

    State state() const { return state_; }
    std::size_t currentStep() const { return step_; }
    /// 칸 i 의 토큰 j 를 눌렀나
    bool tokenDone(std::size_t i, std::size_t j) const;
    bool stepDone(std::size_t i) const;
    const std::string& failReason() const { return failReason_; }
    /// 이번 시도에 누른 키 (화면 표시용)
    const std::vector<KeyEvent>& attemptKeys() const { return keys_; }
    int successCount() const { return successCount_; }
    int attemptCount() const { return attemptCount_; }
    double resultTime() const { return resultTime_; }

    /// 마지막 입력 뒤 이만큼 아무것도 안 누르면 실패 처리 (초)
    static constexpr double kTimeout = 3.0;
    /// 결과를 보여준 뒤 이 시간이 지나야 다음 입력이 새 시도가 된다 (초)
    static constexpr double kResultHold = 0.6;

private:
    bool relevant(const KeyEvent& e) const;
    void fail(const std::string& reason, double time);
    void finishStepIfDone(double time);
    /// 지금 칸의 "미리 누르고 있어도 되는 키"(마우스 방향, 일찍 눌러도 되는 칸의 hold 키)를 이미 누르고 있으면 맞춘 것으로 본다
    void applyHeld();

    const Combo* combo_ = nullptr;
    State state_ = State::Waiting;
    std::size_t step_ = 0;
    std::vector<std::vector<bool>> done_;
    std::array<bool, kKeyCount> down_{};
    int side_ = 0;          // 이번 시도에 고른 쪽 (-1 왼쪽, +1 오른쪽, 0 아직). 좌우 아무 쪽 토큰은 이쪽만 된다
    bool wrongMouse_ = false;  // 고른 쪽 반대로 마우스를 돌렸다 (멈췄을 때 이유로 알려 준다)
    std::string failReason_;
    std::vector<KeyEvent> keys_;
    double lastInput_ = 0.0;
    double resultTime_ = 0.0;
    int successCount_ = 0;
    int attemptCount_ = 0;
};

/// 미리 누르고 있어도 되는 토큰: 마우스 방향, 또는 일찍 눌러도 되는 칸의 hold 키 (예: 달리기 칸의 W)
bool heldCounts(const ComboStep& s, const Token& t);

// ---------------------------------------------------------------------------
// 트레이너 전체 흐름 (메뉴 → 커맨드 → 맵 테스트 요청)
// ---------------------------------------------------------------------------

class Trainer {
public:
    enum class Screen { Menu, Command };
    enum class Nav { Up, Down, Enter, Back };

    explicit Trainer(std::vector<Combo> combos = {});

    /// 커맨드를 다시 만든 경우 (물리 틱 속도가 바뀜). 진행 기록은 그대로 두고 화면은 목록으로
    void setCombos(std::vector<Combo> combos);
    /// 목록 화면으로 (맵 테스트에서 돌아올 때)
    void showMenu() { screen_ = Screen::Menu; }

    void onNav(Nav n, double now);
    void onKey(const KeyEvent& e);
    void update(double now);

    /// 메뉴에서 "MAP TEST" 를 고르거나 커맨드 화면에서 Enter → true 를 한 번 돌려준다
    bool takeMapTestRequest();

    Screen screen() const { return screen_; }
    const std::vector<Combo>& combos() const { return combos_; }
    /// 메뉴 선택 (0..combos-1 = 기술, combos.size() = MAP TEST)
    std::size_t selection() const { return selection_; }
    std::size_t menuItemCount() const { return combos_.size() + 1; }
    const Combo& current() const { return combos_[current_]; }
    std::size_t currentIndex() const { return current_; }

    const CommandCheck& command() const { return command_; }

    struct MoveProgress {
        int commandOk = 0;       // 커맨드 순서를 맞춘 횟수
        bool practiced = false;  // 커맨드를 한 번이라도 맞춤 → 맵 테스트에 커맨드 표시
    };
    const MoveProgress& progress(std::size_t i) const { return progress_[i]; }
    bool practiced(Move m) const;
    int practicedCount() const;

    static constexpr int kCommandGoal = 3;  // 권장 성공 횟수

private:
    void openCommand(std::size_t i);

    std::vector<Combo> combos_;
    std::vector<MoveProgress> progress_;
    Screen screen_ = Screen::Menu;
    std::size_t selection_ = 0;
    std::size_t current_ = 0;
    CommandCheck command_;
    std::array<bool, kKeyCount> keysDown_{};  // 지금 누르고 있는 키 (화면을 옮겨도 이어진다)
    bool mapTestRequest_ = false;
    int lastCommandSuccess_ = 0;
};

}  // namespace game
