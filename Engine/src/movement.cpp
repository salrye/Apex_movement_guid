#include "movephys/movement.hpp"

#include <algorithm>
#include <cmath>

namespace movephys {

// ---------------------------------------------------------------------------
// 핵심 공식
// ---------------------------------------------------------------------------

void applyFriction(Vec3& vel, double friction, double stopSpeed, double dt) {
    const double speed = vel.length2D();
    if (speed < 0.1) {
        vel.x = 0.0;
        vel.y = 0.0;
        return;
    }
    const double control = std::max(speed, stopSpeed);
    const double drop = control * friction * dt;
    const double k = std::max(speed - drop, 0.0) / speed;
    vel.x *= k;
    vel.y *= k;
}

void accelerate(Vec3& vel, const Vec3& wishDir, double wishSpeed, double accel, double dt) {
    const double current = vel.dot(wishDir);
    const double addSpeed = wishSpeed - current;
    if (addSpeed <= 0.0) return;
    const double accelSpeed = std::min(accel * wishSpeed * dt, addSpeed);
    vel.x += wishDir.x * accelSpeed;
    vel.y += wishDir.y * accelSpeed;
}

void airAccelerate(Vec3& vel, const Vec3& wishDir, double wishSpeed, double accel, double cap, double dt) {
    const double current = vel.dot(wishDir);
    const double addSpeed = std::min(wishSpeed, cap) - current;
    if (addSpeed <= 0.0) return;
    // 가속량 자체는 cap 이 아닌 원래 wishSpeed 기준 → 수직 입력 시 매 틱 cap 만큼 꽉 채워 더해진다
    const double accelSpeed = std::min(accel * wishSpeed * dt, addSpeed);
    vel.x += wishDir.x * accelSpeed;
    vel.y += wishDir.y * accelSpeed;
}

// ---------------------------------------------------------------------------
// 상태 처리
// ---------------------------------------------------------------------------

namespace {

void updateCrouch(Player& p, bool wantCrouch, Solids solids, const MovementConfig& cfg) {
    const double diff = cfg.standHeight - cfg.crouchHeight;
    const double hw = cfg.hullHalfWidth;

    if (wantCrouch) {
        if (p.crouched) return;
        p.crouched = true;
        // 공중에서 웅크리면 머리는 그대로 두고 다리를 끌어올린다 → 더 높은 턱을 넘을 수 있다.
        // 새 박스는 기존 박스 안쪽이므로 항상 빈 공간이다.
        if (!p.onGround) p.pos.z += diff;
        return;
    }
    if (!p.crouched) return;

    // 공중에서 일어서면 다리를 다시 내린다 (아래가 막혀 있으면 아래 방식으로 시도)
    if (!p.onGround) {
        Vec3 lowered = p.pos;
        lowered.z -= diff;
        if (!overlapsAny(solids, playerBox(lowered, hw, cfg.standHeight))) {
            p.pos = lowered;
            p.crouched = false;
            return;
        }
    }
    // 발 위치 그대로 일어선다. 머리 위가 막혀 있으면 계속 웅크린다.
    if (!overlapsAny(solids, playerBox(p.pos, hw, cfg.standHeight))) p.crouched = false;
}

/// 수평(x, y) 이동. 지상에서 턱에 막히면 "올라갔다 → 이동 → 내려오기"로 계단을 오른다.
void moveHorizontal(Player& p, const Vec3& delta, Solids solids, const MovementConfig& cfg, double h) {
    const double hw = cfg.hullHalfWidth;
    const Vec3 start = p.pos;
    bool hitX = moveAxis(solids, p.pos, 0, delta.x, hw, h);
    bool hitY = moveAxis(solids, p.pos, 1, delta.y, hw, h);

    if ((hitX || hitY) && p.onGround && cfg.stepHeight > 0.0) {
        Vec3 s = start;
        moveAxis(solids, s, 2, cfg.stepHeight, hw, h);  // 위로 (천장에 막히면 거기까지만)
        const double raised = s.z - start.z;
        const bool stepHitX = moveAxis(solids, s, 0, delta.x, hw, h);
        const bool stepHitY = moveAxis(solids, s, 1, delta.y, hw, h);
        const bool landed = moveAxis(solids, s, 2, -raised, hw, h);  // 다시 아래로

        // 무언가 위에 섰고, 그냥 이동했을 때보다 더 멀리 갔을 때만 계단 오르기로 인정
        if (landed && (s - start).length2D() > (p.pos - start).length2D() + 1e-9) {
            p.pos = s;
            hitX = stepHitX;
            hitY = stepHitY;
        }
    }
    if (hitX) p.vel.x = 0.0;
    if (hitY) p.vel.y = 0.0;
}

void updateSlide(Player& p, const MovementConfig& cfg) {
    const double speed = p.speed2D();

    if (!p.sliding && p.onGround && p.crouched && speed >= cfg.slideStartSpeed) {
        p.sliding = true;
        if (p.slideBoostTimer <= 0.0) {
            // 현재 진행 방향으로 속도 부스트
            const double k = (speed + cfg.slideBoost) / speed;
            p.vel.x *= k;
            p.vel.y *= k;
            p.slideBoostTimer = cfg.slideBoostCooldown;
        }
    }

    if (p.sliding && (!p.crouched || !p.onGround || speed < cfg.slideEndSpeed)) p.sliding = false;
}

double wishSpeedFor(const Player& p, const Input& in, const MovementConfig& cfg) {
    if (p.crouched) return cfg.crouchSpeed;
    if (in.sprint && in.forward > 0.0) return cfg.sprintSpeed;
    return cfg.walkSpeed;
}

}  // namespace

// ---------------------------------------------------------------------------
// 한 틱
// ---------------------------------------------------------------------------

void tickPlayer(Player& p, const Input& in, Solids solids, const MovementConfig& cfg, double dt) {
    p.yaw = in.yaw;

    // 1) 입력 → 원하는 이동 방향과 속도
    const YawBasis basis = yawBasis(p.yaw);
    const Vec3 wish = basis.forward * std::clamp(in.forward, -1.0, 1.0) +
                      basis.right * std::clamp(in.right, -1.0, 1.0);
    const double inputAmount = std::min(wish.length(), 1.0);
    const Vec3 wishDir = wish.normalized();
    const double wishSpeed = wishSpeedFor(p, in, cfg) * inputAmount;

    // 2) 점프 입력: 누른 순간만 인정하고 잠깐 기억해 둔다 (버퍼)
    const bool jumpPressed = in.jump && !p.jumpHeld;
    p.jumpHeld = in.jump;
    if (jumpPressed) p.jumpBuffer = cfg.jumpBufferTime;

    // 3) 웅크리기 / 슬라이드
    updateCrouch(p, in.crouch, solids, cfg);
    updateSlide(p, cfg);

    // 4) 점프. 착지한 바로 그 틱에 점프하면 마찰을 한 번도 받지 않는다 → 버니합
    bool jumpedThisTick = false;
    if (p.onGround && p.jumpBuffer > 0.0) {
        p.vel.z = cfg.jumpSpeed;
        p.onGround = false;
        p.sliding = false;  // 슬라이드 점프: 슬라이드 속도를 그대로 들고 공중으로
        p.jumpBuffer = 0.0;
        jumpedThisTick = true;
    }

    // 5) 마찰 + 가속
    if (p.onGround) {
        const double friction = cfg.friction * (p.sliding ? cfg.slideFrictionScale : 1.0);
        applyFriction(p.vel, friction, cfg.stopSpeed, dt);
        accelerate(p.vel, wishDir, wishSpeed, cfg.groundAccel, dt);
    } else {
        airAccelerate(p.vel, wishDir, wishSpeed, cfg.airAccel, cfg.airSpeedCap, dt);
    }

    // 6) 중력 (공중일 때만; 지상에서는 바닥에 붙어 있음)
    if (!p.onGround) p.vel.z -= cfg.gravity * dt;

    // 7) 충돌을 고려한 이동 (축 분리).
    //    한 번에 박스 반폭의 절반(8u)보다 많이 움직이지 않도록 쪼개서, 빠른 속도에서도 얇은 벽을 뚫지 않는다.
    const double hw = cfg.hullHalfWidth;
    const double h = p.height(cfg);
    const bool wasOnGround = p.onGround;
    const Vec3 total = p.vel * dt;
    const double largest = std::max({std::abs(total.x), std::abs(total.y), std::abs(total.z)});
    const int substeps = std::max(1, static_cast<int>(std::ceil(largest / (hw * 0.5))));
    const double subDt = dt / substeps;
    for (int i = 0; i < substeps; ++i) {
        moveHorizontal(p, p.vel * subDt, solids, cfg, h);
        if (moveAxis(solids, p.pos, 2, p.vel.z * subDt, hw, h)) p.vel.z = 0.0;
    }

    // 8) 바닥 판정 + 바닥에 딱 붙이기 (위로 솟구치는 중에는 착지로 보지 않음).
    //    방금까지 지상이었다면 계단 높이만큼 아래까지 찾아서, 계단을 내려갈 때 붕 뜨지 않게 한다.
    p.onGround = false;
    if (!jumpedThisTick && p.vel.z <= 0.0) {
        const double probeDepth = wasOnGround ? cfg.stepHeight : 0.25;
        if (const auto ground = findGround(solids, p.pos, hw, probeDepth)) {
            p.pos.z = *ground;
            p.vel.z = 0.0;
            p.onGround = true;
        }
    }
    if (!p.onGround) p.sliding = false;

    // 9) 타이머
    p.jumpBuffer = std::max(0.0, p.jumpBuffer - dt);
    p.slideBoostTimer = std::max(0.0, p.slideBoostTimer - dt);
}

}  // namespace movephys
