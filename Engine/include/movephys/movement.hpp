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
    bool sprintToggle = false;  // 달리기 키를 "누른 순간"(한 틱만 true): 달리기 켜기/끄기
    bool use = false;           // 상호작용(E): 집라인 잡기 (누르고 있어도 된다)
    double yaw = 0.0;
};

/// 이번 틱에 집라인에서 일어난 일 (HUD·판정용)
enum class ZipEvent { None, Attach, Jump, SuperJump, Drop, End, TopExit, Blocked };

struct Player {
    Vec3 pos;  // 발 중앙
    Vec3 vel;
    double yaw = 0.0;

    bool onGround = false;
    bool crouched = false;
    bool sliding = false;
    /// 달리기 토글 상태. 점프·웅크리기(슬라이드)·전진 입력 중단 시 자동으로 꺼진다.
    bool sprinting = false;

    double slideBoostTimer = 0.0;  // 0 이 되면 슬라이드 부스트 사용 가능
    double jumpBuffer = 0.0;       // > 0 이면 "점프 입력 대기 중"
    bool jumpHeld = false;         // 점프 키를 누르고 있는지 (누른 순간 판정용)
    bool forwardHeld = false;      // 전진 입력이 있었는지 (탭 스트레이프: 새로 누른 순간 판정용)
    double tapStrafeTurn = 0.0;    // 이번 틱에 탭 스트레이프로 꺾은 각도(도, + = 왼쪽). HUD·판정용

    Vec3 groundNormal{0, 0, 1};    // 서 있는 바닥 면의 법선 (onGround 일 때 의미 있음)

    // 벽점프
    Vec3 wallNormal;               // 마지막으로 닿은 벽의 법선 (wallContactTimer > 0 일 때 의미 있음)
    double wallContactTimer = 0.0; // > 0 이면 "최근에 벽에 닿음" → 벽점프 가능
    double wallJumpTimer = 0.0;    // 벽점프 쿨다운. 0 이 되면 다시 가능
    int wallJumpCount = 0;         // 이번 공중 체공 중 벽점프 횟수
    bool wallJumped = false;       // 이번 틱에 벽점프했는지 (HUD·이펙트용)

    // 집라인
    int zipline = -1;              // 타고 있는 줄 번호 (CollisionWorld::ziplines), 없으면 -1
    double zipT = 0.0;             // 줄 위 위치 0(a) ~ 1(b)
    double zipDir = 1.0;           // +1 = a→b 방향, -1 = b→a
    double zipSpeed = 0.0;         // 줄을 따라가는 속력
    double zipCooldown = 0.0;      // > 0 이면 방금 내린 줄(zipLastLine)은 다시 잡을 수 없다 (다른 줄은 바로 가능)
    int zipLastLine = -1;
    double zipRideTime = 0.0;      // 잡은 뒤 지난 시간(초). 내린 뒤에도 남아 있다 (판정: 잡기 → 점프 간격)
    double zipEntrySpeed = 0.0;    // 잡을 때 줄 방향으로 들어온 속도 (판정: 줄로 뛰어들기)
    bool zipVertical = false;      // 타고 있는 줄이 수직 집라인인가
    ZipEvent zipEvent = ZipEvent::None;
    bool crouchHeld = false;       // 웅크리기 키를 누르고 있었는지 (줄에서 "누른 순간" 내리기용)

    bool onZipline() const { return zipline >= 0; }

    double height(const MovementConfig& cfg) const { return crouched ? cfg.crouchHeight : cfg.standHeight; }
    Hull hull(const MovementConfig& cfg) const { return {cfg.hullHalfWidth, height(cfg)}; }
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

/// 지금 잡을 수 있는 집라인 번호 (없으면 -1). outT 에는 잡을 위치(0..1)를 넣어 준다. HUD 의 "E 잡기" 안내에도 쓴다.
int findGrabbableZipline(const Player& p, const CollisionWorld& world, const MovementConfig& cfg, double* outT = nullptr);

/// 플레이어를 한 틱 진행한다.
/// world 는 충돌 질의만 하므로, 상자 월드든 Unreal 이든 CollisionWorld 를 구현하면 된다.
void tickPlayer(Player& p, const Input& input, const CollisionWorld& world, const MovementConfig& cfg, double dt);

}  // namespace movephys
