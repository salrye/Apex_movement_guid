#include "moves.hpp"

#include <cmath>
#include <cstdio>

namespace game {

using movephys::Input;
using movephys::MovementConfig;
using movephys::Player;

const std::array<MoveGuide, kMoveCount>& moveGuides() {
    // 키 이름은 샌드박스 배치 기준: W / Wheel up = 전진, Space / Wheel down = 점프, Ctrl = 웅크리기, Shift = 달리기 토글
    static const std::array<MoveGuide, kMoveCount> guides{{
        {Move::Slide, "Slide", true,
         {"Shift (once) = sprint ON, hold W",
          "Reach 250+ u/s (sprint = 300)",
          "Hold Ctrl -> slide (+boost if ready)",
          "Release Ctrl to stand up"},
         "Boost has a 2s cooldown. Slide ends below 120 u/s."},
        {Move::SlideJump, "Slide Jump", true,
         {"Sprint (Shift once) + W",
          "Hold Ctrl -> slide",
          "Space / Wheel down while sliding",
          "Keep the slide speed in the air"},
         "Jump early in the slide, before friction eats the boost."},
        {Move::JumpSlide, "Jump Slide", true,
         {"Sprint (Shift once) + W",
          "Space / Wheel down -> jump",
          "Hold Ctrl BEFORE landing",
          "Land at 250+ u/s -> slide starts"},
         "Crouching in the air also pulls your legs up."},
        {Move::AirStrafe, "Air Strafe", true,
         {"Jump (Space / Wheel down)",
          "Release W",
          "Hold A (or D)",
          "Turn mouse smoothly the same way"},
         "Turn too fast = speed loss. Gain shows on landing."},
        {Move::BunnyHop, "Bunny Hop", true,
         {"Slide jump to get speed",
          "Spam Wheel down as you land",
          "Jump on the landing tick = no friction",
          "Air strafe between hops (A/D + mouse)"},
         "A jump pressed up to 0.1s before landing still counts."},
        {Move::WallBounce, "Wall Bounce", true,
         {"Run at a wall, slide jump",
          "Touch the wall in the air ('wall' shows)",
          "Space / Wheel down (0.12s grace)",
          "Release W, steer with A/D + mouse"},
         "Up to 3 per airtime. Speed along the wall is kept."},
        {Move::ZipJump, "Zipline Jump", true,
         {"Jump under the rope, hold E to grab",
          "Look the way you want to ride",
          "Ride to the red strip (450 u/s)",
          "Space / Wheel down: jump off with rope speed"},
         "Ctrl drops off. Rope speed carries into the jump -> slide / bhop."},
        {Move::VerticalZip, "Vertical Zipline", true,
         {"Walk to the vertical rope, hold E",
          "Ride up (550 u/s)",
          "Look at the ledge while riding",
          "At the top you are pushed onto the ledge"},
         "Space mid-rope jumps off toward where you look."},
        {Move::ZipEntry, "Zip Entry", true,
         {"Sprint, slide jump toward the rope",
          "Hold E in the air -> grab with speed",
          "Speed over 200 u/s is added again",
          "Ride to the end: fly over the lava"},
         "Extra rope speed fades slowly (75 u/s per second)."},
        {Move::ZipSuperJump, "Zipline Superjump", true,
         {"Run, jump at the red strip",
          "Hold E -> grab the rope",
          "Space / Wheel down within 0.1s",
          "Look at the platform while jumping"},
         "Wheel down makes the timing easy. Grab->jump ms shows on screen."},
        {Move::ZipCrouch, "Zip Crouch", true,
         {"Jump, hold E -> ride",
          "Watch the gold pads below",
          "Ctrl ~225u before a pad -> drop",
          "Land on the pad, jump + E to regrab"},
         "You fly forward with rope speed after dropping."},
        {Move::TapStrafe, "Tap Strafe", true,
         {"Slide jump",
          "In air: release W, hold A (or D)",
          "Turn mouse the same way",
          "Spam Wheel up: each tap turns you up to 20 deg"},
         "Holding W does nothing: only NEW forward presses turn you. 40+ deg in one airtime = success."},
        {Move::Superglide, "Superglide", false,
         {"Mantle onto a ledge",
          "At the top: Space + Ctrl together",
          "Check the forward speed burst",
          ""},
         "NOT in the engine yet: needs mantle first."},
    }};
    return guides;
}

void MoveTracker::reset() {
    hasPrev_ = false;
    groundTicks_ = 0;
    takeoffSpeed_ = 0.0;
    strafed_ = false;
    wallJumpedInAir_ = false;
    tapTurn_ = 0.0;
    tapShown_ = false;
    bhopChain_ = 0;
    counts_.fill(0);
    lastTime_.fill(-1.0);
    events_.clear();
}

void MoveTracker::push(Move m, std::string text, double time) {
    ++counts_[index(m)];
    lastTime_[index(m)] = time;
    events_.push_back({m, std::move(text), time});
    while (events_.size() > kMaxEvents) events_.pop_front();
}

void MoveTracker::onTick(const Player& p, const Input& in, double time, const MovementConfig& cfg) {
    if (!hasPrev_) {
        prev_ = p;
        hasPrev_ = true;
        groundTicks_ = p.onGround ? 2 : 0;  // 처음부터 서 있었다면 "방금 착지"로 보지 않는다
        return;
    }
    const double speed = p.speed2D();
    char buf[64];

    // 슬라이드 시작. 착지한 바로 다음 틱에 시작했으면 공중에서 웅크린 채 내려온 것 = 점프 슬라이드
    if (p.sliding && !prev_.sliding) {
        if (groundTicks_ <= 1) {
            std::snprintf(buf, sizeof buf, "JUMP SLIDE  %.0f u/s", speed);
            push(Move::JumpSlide, buf, time);
        } else {
            const bool boosted = p.slideBoostTimer > prev_.slideBoostTimer;  // 부스트를 쓰면 쿨다운이 다시 찬다
            std::snprintf(buf, sizeof buf, "SLIDE  %.0f u/s%s", speed, boosted ? "  +boost" : "");
            push(Move::Slide, buf, time);
        }
    }

    // 지면을 떠남
    if (prev_.onGround && !p.onGround) {
        takeoffSpeed_ = speed;
        strafed_ = false;
        wallJumpedInAir_ = false;
        tapTurn_ = 0.0;
        tapShown_ = false;
        if (p.vel.z > 0.0) {  // 점프 (걸어서 떨어진 것은 제외)
            if (groundTicks_ <= 1) {
                // 착지한 다음 틱에 바로 점프 = 마찰을 받지 않은 버니합
                ++bhopChain_;
                std::snprintf(buf, sizeof buf, "BHOP x%d  %.0f u/s", bhopChain_, speed);
                push(Move::BunnyHop, buf, time);
            } else {
                bhopChain_ = 0;
                if (prev_.sliding) {
                    std::snprintf(buf, sizeof buf, "SLIDE JUMP  %.0f u/s", speed);
                    push(Move::SlideJump, buf, time);
                }
            }
        }
    }

    // 공중
    if (!p.onGround) {
        if (in.right != 0.0) strafed_ = true;
        if (p.wallJumped) {
            wallJumpedInAir_ = true;
            std::snprintf(buf, sizeof buf, "WALL BOUNCE %d/%d  %.0f u/s", p.wallJumpCount, cfg.maxWallJumps, speed);
            push(Move::WallBounce, buf, time);
        }
        // 탭 스트레이프: 꺾은 각도를 모아서 기준을 넘으면 한 번 알린다
        tapTurn_ += p.tapStrafeTurn;
        if (!tapShown_ && std::abs(tapTurn_) >= kTapStrafeMinTurn) {
            tapShown_ = true;
            std::snprintf(buf, sizeof buf, "TAP STRAFE  %.0f deg %s  %.0f u/s", std::abs(tapTurn_), tapTurn_ > 0 ? "left" : "right", speed);
            push(Move::TapStrafe, buf, time);
        }
    }

    // 집라인
    const int grabToJumpMs = static_cast<int>(std::lround(p.zipRideTime * 1000.0));
    switch (p.zipEvent) {
        case movephys::ZipEvent::Attach:
            if (!p.zipVertical && p.zipSpeed > cfg.ziplineSpeed + kZipEntryMinGain) {
                std::snprintf(buf, sizeof buf, "ZIP ENTRY  %.0f u/s (+%.0f)", p.zipSpeed, p.zipSpeed - cfg.ziplineSpeed);
                push(Move::ZipEntry, buf, time);
            }
            break;
        case movephys::ZipEvent::SuperJump:
            std::snprintf(buf, sizeof buf, "ZIPLINE SUPERJUMP  grab->jump %d ms", grabToJumpMs);
            push(Move::ZipSuperJump, buf, time);
            break;
        case movephys::ZipEvent::Jump:
            if (p.zipRideTime < 0.4 && !prev_.zipVertical) {  // 슈퍼 점프를 노렸지만 늦음
                std::snprintf(buf, sizeof buf, "ZIPLINE JUMP  %d ms - TOO LATE (+%d)", grabToJumpMs,
                              grabToJumpMs - static_cast<int>(std::lround(cfg.ziplineSuperJumpWindow * 1000.0)));
            } else {
                std::snprintf(buf, sizeof buf, "ZIPLINE JUMP  %.0f u/s", speed);
            }
            push(Move::ZipJump, buf, time);
            break;
        case movephys::ZipEvent::Drop:
            std::snprintf(buf, sizeof buf, "ZIP CROUCH  %.0f u/s", speed);
            push(Move::ZipCrouch, buf, time);
            break;
        case movephys::ZipEvent::TopExit: push(Move::VerticalZip, "VERTICAL ZIPLINE  top", time); break;
        default: break;
    }
    if (p.zipEvent == movephys::ZipEvent::Attach) bhopChain_ = 0;
    if (prev_.onZipline() && !p.onZipline()) {  // 줄에서 내림 = 새 체공 시작
        takeoffSpeed_ = speed;
        strafed_ = false;
        wallJumpedInAir_ = false;
        tapTurn_ = 0.0;
        tapShown_ = false;
    }

    // 착지: 공중에서 늘어난 속도 = 에어 스트레이프 (벽점프로 얻은 속도는 제외)
    if (!prev_.onGround && p.onGround) {
        const double gain = speed - takeoffSpeed_;
        if (strafed_ && !wallJumpedInAir_ && gain >= kStrafeMinGain) {
            std::snprintf(buf, sizeof buf, "AIR STRAFE  +%.0f u/s", gain);
            push(Move::AirStrafe, buf, time);
        }
    }

    groundTicks_ = p.onGround ? groundTicks_ + 1 : 0;
    if (groundTicks_ >= 2) bhopChain_ = 0;  // 땅에 한 틱 넘게 있었으면 연속 버니합 끊김
    prev_ = p;
}

Judgement judgeLatest(const MoveTracker& tracker, const Move* guideTarget, double now) {
    Judgement j;
    j.onGuide = guideTarget != nullptr;
    if (guideTarget) j.target = *guideTarget;
    const auto& events = tracker.events();
    if (events.empty()) return j;

    // 가이드맵에서는 같은 순간에 여러 이벤트가 났으면 목표 무빙을 우선 보여준다
    // (예: 슬라이드 점프 직후의 슬라이드보다 목표인 슬라이드 점프)
    const MoveEvent* pick = &events.back();
    if (guideTarget) {
        for (auto it = events.rbegin(); it != events.rend(); ++it) {
            if (now - it->time > kJudgementTime) break;
            if (it->move == *guideTarget) {
                pick = &*it;
                break;
            }
        }
    }
    const double age = now - pick->time;
    if (age < 0.0 || age > kJudgementTime) return j;
    j.active = true;
    j.event = pick;
    j.age = age;
    j.isTarget = guideTarget && pick->move == *guideTarget;
    return j;
}

}  // namespace game
