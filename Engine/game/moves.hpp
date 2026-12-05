// 무브먼트 기술 안내와 성공 판정.
//  - moveGuides(): 기술별 입력 순서(이 샌드박스의 키 배치 기준). 커맨드 창에 그대로 보여준다.
//  - MoveTracker: 매 틱 플레이어 상태 변화를 보고 "방금 슬라이드 점프 성공" 같은 이벤트를 만든다.
// 렌더링과 무관하므로 테스트에서도 그대로 쓴다.
#pragma once

#include <array>
#include <cstddef>
#include <deque>
#include <string>
#include <vector>

#include "movephys/movement.hpp"

namespace game {

enum class Move {
    Slide,
    SlideJump,
    JumpSlide,
    AirStrafe,
    BunnyHop,
    WallBounce,
    ZipJump,
    VerticalZip,
    ZipEntry,
    ZipSuperJump,
    ZipCrouch,
    TapStrafe,
    Superglide
};
inline constexpr std::size_t kMoveCount = 13;

inline std::size_t index(Move m) { return static_cast<std::size_t>(m); }

struct MoveGuide {
    Move id;
    const char* name;
    bool inEngine;                    // 엔진이 이 기술을 재현하는가 (false 면 안내만)
    std::vector<const char*> steps;   // 입력 순서
    const char* tip;
};

/// 기술 목록 (Research/mechanics/무브먼트내용.txt 순서)
const std::array<MoveGuide, kMoveCount>& moveGuides();

struct MoveEvent {
    Move move;
    std::string text;  // 예: "SLIDE JUMP  412 u/s"
    double time;       // 시뮬레이션 시간(초)
};

class MoveTracker {
public:
    MoveTracker() { reset(); }
    void reset();

    /// 물리 한 틱이 끝난 뒤 호출한다. in 은 그 틱에 들어간 입력.
    void onTick(const movephys::Player& p, const movephys::Input& in, double time,
                const movephys::MovementConfig& cfg);

    /// 최근 이벤트 (오래된 것부터, 최대 kMaxEvents 개)
    const std::deque<MoveEvent>& events() const { return events_; }
    int count(Move m) const { return counts_[index(m)]; }
    /// 마지막 성공 시각. 한 번도 없으면 음수
    double lastTime(Move m) const { return lastTime_[index(m)]; }
    int bhopChain() const { return bhopChain_; }

    static constexpr std::size_t kMaxEvents = 6;
    /// 착지했을 때 이 이상 빨라졌으면 에어 스트레이프 성공으로 본다 (u/s)
    static constexpr double kStrafeMinGain = 15.0;
    /// 줄을 잡을 때 기본 줄 속도보다 이만큼 빨라야 "줄로 뛰어들기" 성공 (u/s)
    static constexpr double kZipEntryMinGain = 30.0;
    /// 한 번 체공 중 탭 스트레이프로 꺾은 각도 합이 이 이상이면 "탭 스트레이프" 성공 (도)
    static constexpr double kTapStrafeMinTurn = 40.0;

private:
    void push(Move m, std::string text, double time);

    movephys::Player prev_;
    bool hasPrev_ = false;
    int groundTicks_ = 0;           // 연속으로 지상에 있던 틱 수 (직전 틱 기준)
    double takeoffSpeed_ = 0.0;     // 이번 체공을 시작할 때의 수평 속도
    bool strafed_ = false;          // 이번 체공 중 A/D 입력이 있었나
    bool wallJumpedInAir_ = false;  // 이번 체공 중 벽점프를 했나 (속도 증가가 스트레이프 때문이 아님)
    double tapTurn_ = 0.0;          // 이번 체공 중 탭 스트레이프로 꺾은 각도 합 (도, 부호 포함)
    bool tapShown_ = false;         // 이번 체공의 탭 스트레이프를 이미 알렸나
    int bhopChain_ = 0;
    std::array<int, kMoveCount> counts_{};
    std::array<double, kMoveCount> lastTime_{};
    std::deque<MoveEvent> events_;
};

// ---------------------------------------------------------------------------
// 입력 기록: "어떤 키를 어떤 순서·간격으로 눌렀나" (커맨드를 제대로 넣었는지 확인용)
// ---------------------------------------------------------------------------

struct InputPress {
    const char* key;  // "W", "Space", "Wheel dn" ... (정적 문자열)
    double time;      // 누른 시각(초, 실제 시간)
};

class InputLog {
public:
    void push(const char* key, double time) {
        entries_.push_back({key, time});
        while (entries_.size() > kMax) entries_.pop_front();
    }
    void clear() { entries_.clear(); }
    /// 오래된 것부터
    const std::deque<InputPress>& entries() const { return entries_; }

    static constexpr std::size_t kMax = 10;

private:
    std::deque<InputPress> entries_;
};

// ---------------------------------------------------------------------------
// 판정: 방금 한 무빙이 지금 가이드맵의 목표 무빙과 맞는가
// ---------------------------------------------------------------------------

struct Judgement {
    bool active = false;      // 보여줄 이벤트가 있는가
    const MoveEvent* event = nullptr;
    bool onGuide = false;     // 가이드맵 안에 있는가
    bool isTarget = false;    // 이 맵의 목표 무빙인가
    Move target{};            // 이 맵의 목표 (onGuide 일 때)
    double age = 0.0;         // 이벤트 후 경과 시간(초)
};

/// 화면에 판정을 띄워 둘 시간(초)
inline constexpr double kJudgementTime = 1.8;

/// guideTarget: 가이드맵의 목표 기술 (가이드맵이 아니면 nullptr)
Judgement judgeLatest(const MoveTracker& tracker, const Move* guideTarget, double now);

}  // namespace game
