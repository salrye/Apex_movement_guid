// 플레이어 무브먼트 컨트롤러: 한 틱(tick) 동안의 물리 갱신.
// 구조는 Quake/Source 계열 무브먼트 모델을 따른다:
//   입력 → 웅크리기/슬라이드 → 점프 → 마찰·가속 → 중력 → 충돌 이동 → 바닥 판정
#pragma once

#include "movephys/collision.hpp"
#include "movephys/config.hpp"
#include "movephys/vec3.hpp"

namespace movephys {

/// 한 틱의 입력. forward/right 는 -1..1, yaw 는 라디안.
struct Input {
    double forward = 0.0;
    double right = 0.0;
    bool jump = false;
    bool crouch = false;
    bool sprint = false;
    double yaw = 0.0;
};

struct Player {
    Vec3 pos;  // 발 중앙
    Vec3 vel;
    double yaw = 0.0;

    bool onGround = false;
    bool crouched = false;
    bool sliding = false;

    double slideBoostTimer = 0.0;  // 0 이 되면 슬라이드 부스트 사용 가능
    double jumpBuffer = 0.0;       // > 0 이면 "점프 입력 대기 중"
    bool jumpHeld = false;         // 점프 키를 누르고 있는지 (누른 순간 판정용)

    double height(const MovementConfig& cfg) const { return crouched ? cfg.crouchHeight : cfg.standHeight; }
    double speed2D() const { return vel.length2D(); }
};

// ---- 핵심 공식 (테스트와 재사용을 위해 공개) ----

/// 지상 마찰. stopSpeed 아래에서는 stopSpeed 기준으로 깎아서 딱 멈추게 한다.
void applyFriction(Vec3& vel, double friction, double stopSpeed, double dt);

/// 가속: 현재 속도의 wishDir 방향 성분이 wishSpeed 보다 작을 때만 더한다 (= 최고 속도 제한).
void accelerate(Vec3& vel, const Vec3& wishDir, double wishSpeed, double accel, double dt);

/// 공중 가속: 위와 같지만 더할 수 있는 양을 cap 으로 제한한다.
/// 진행 방향과 수직으로 입력하면 매 틱 cap 만큼 더해져 속도가 늘어난다 = 에어 스트레이프.
void airAccelerate(Vec3& vel, const Vec3& wishDir, double wishSpeed, double accel, double cap, double dt);

/// 플레이어를 한 틱 진행한다.
void tickPlayer(Player& p, const Input& input, Solids solids, const MovementConfig& cfg, double dt);

}  // namespace movephys
