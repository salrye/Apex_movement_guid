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

constexpr int kMaxBumps = 4;        // 한 틱에 면에 부딪혀 방향을 꺾는 최대 횟수
constexpr int kMaxClipPlanes = 5;
constexpr double kGroundProbe = 0.25; // 공중에서 착지를 판정할 때 발 아래로 검사하는 거리

/// 속도에서 면을 향하는 성분을 제거한다 → 면을 따라 미끄러지는 속도
Vec3 clipVelocity(const Vec3& v, const Vec3& normal) { return v - normal * v.dot(normal); }

/// 부딪힌 면이 벽(충분히 가파른 면)이면 벽점프용으로 기억해 둔다
void recordWallContact(Player& p, const Vec3& normal, const MovementConfig& cfg) {
    if (std::abs(normal.z) > cfg.wallMaxNormalZ) return;  // 바닥·천장·완만한 경사는 벽이 아니다
    const Vec3 flat = Vec3{normal.x, normal.y, 0.0}.normalized();
    if (flat.length() < 0.5) return;
    p.wallNormal = flat;
    p.wallContactTimer = cfg.wallJumpGraceTime;
}

/// Quake 식 "미끄러지며 이동": 막히면 그 면을 따라 남은 시간만큼 계속 움직인다.
/// 두 면 사이(구석)에 끼면 두 면이 만나는 선을 따라 움직이고, 세 면 이상이면 멈춘다.
/// @return 무언가에 부딪혔으면 true
bool slideMove(Player& p, const CollisionWorld& world, const Hull& hull, const MovementConfig& cfg, double dt) {
    Vec3 planes[kMaxClipPlanes];
    int numPlanes = 0;
    const Vec3 primalVel = p.vel;
    Vec3 originalVel = p.vel;
    double timeLeft = dt;
    bool blocked = false;

    for (int bump = 0; bump < kMaxBumps; ++bump) {
        if (p.vel.dot(p.vel) < 1e-12) break;

        const TraceResult tr = world.trace(p.pos, p.pos + p.vel * timeLeft, hull);
        if (tr.startSolid) {  // 벽 속에 끼임: 움직이지 않는다
            p.vel = {};
            return true;
        }
        if (tr.fraction > 0.0) {
            p.pos = tr.endPos;
            originalVel = p.vel;
            numPlanes = 0;
        }
        if (!tr.hit) break;

        blocked = true;
        timeLeft -= timeLeft * tr.fraction;
        if (numPlanes >= kMaxClipPlanes) {
            p.vel = {};
            break;
        }
        planes[numPlanes++] = tr.normal;
        recordWallContact(p, tr.normal, cfg);

        // 지금까지 부딪힌 모든 면과 평행한 속도를 찾는다
        int i = 0;
        Vec3 newVel;
        for (; i < numPlanes; ++i) {
            newVel = clipVelocity(originalVel, planes[i]);
            int j = 0;
            for (; j < numPlanes; ++j) {
                if (j != i && newVel.dot(planes[j]) < 0.0) break;
            }
            if (j == numPlanes) break;
        }
        if (i != numPlanes) {
            p.vel = newVel;
        } else {
            if (numPlanes != 2) {  // 세 면 이상의 구석: 정지
                p.vel = {};
                break;
            }
            const Vec3 crease = planes[0].cross(planes[1]).normalized();  // 두 면이 만나는 선
            p.vel = crease * crease.dot(p.vel);
        }
        // 처음 방향과 반대로 튕겨 나가지 않게 한다
        if (p.vel.dot(primalVel) <= 0.0) {
            p.vel = {};
            break;
        }
    }
    return blocked;
}

/// 지상 이동: 그냥 미끄러지며 이동한 결과와, "계단 높이만큼 올라가서 → 이동 → 내려오기" 결과 중
/// 더 멀리 간 쪽을 고른다 (Quake 2 의 StepSlideMove). 계단·낮은 턱을 걸어서 오르는 원리.
void stepSlideMove(Player& p, const CollisionWorld& world, const Hull& hull, const MovementConfig& cfg, double dt) {
    const Vec3 startPos = p.pos;
    const Vec3 startVel = p.vel;

    const bool blocked = slideMove(p, world, hull, cfg, dt);
    if (!blocked || cfg.stepHeight <= 0.0) return;  // 막힌 적이 없으면 계단 시도할 필요 없음

    const Vec3 downPos = p.pos;
    const Vec3 downVel = p.vel;

    // 위로 (천장에 막히면 거기까지만)
    const TraceResult up = world.trace(startPos, startPos + Vec3{0, 0, cfg.stepHeight}, hull);
    if (up.startSolid) return;
    p.pos = up.endPos;
    p.vel = startVel;
    slideMove(p, world, hull, cfg, dt);

    // 다시 아래로: 올라간 만큼 내려오면서 디딜 곳을 찾는다
    const double raised = up.endPos.z - startPos.z;
    const TraceResult down = world.trace(p.pos, p.pos - Vec3{0, 0, raised}, hull);
    const bool landed = !down.startSolid && down.hit && down.normal.z >= cfg.walkableNormalZ;
    if (!down.startSolid) p.pos = down.endPos;

    const double downDist = (downPos - startPos).length2D();
    const double upDist = (p.pos - startPos).length2D();
    if (!landed || upDist <= downDist + 1e-9) {  // 계단 오르기가 이득이 없으면 원래 결과 사용
        p.pos = downPos;
        p.vel = downVel;
        return;
    }
    p.vel.z = downVel.z;
}

/// 바닥 판정: 발 아래를 trace 해서 "걸을 수 있는 경사"의 면이 있으면 착지시키고 그 면에 붙인다.
void categorizePosition(Player& p, const CollisionWorld& world, const Hull& hull, const MovementConfig& cfg,
                        bool wasOnGround) {
    p.onGround = false;
    // 위로 빠르게 움직이는 중(점프, 경사로 끝에서 튀어 오름)이면 착지로 보지 않는다
    if (p.vel.z > cfg.groundLeaveSpeed) return;
    // 방금까지 지상이었다면 계단 높이만큼 아래까지 찾아서, 계단·내리막에서 붕 뜨지 않게 한다
    const double depth = wasOnGround ? cfg.stepHeight : kGroundProbe;
    const TraceResult tr = world.trace(p.pos, p.pos - Vec3{0, 0, depth}, hull);
    if (!tr.hit || tr.startSolid || tr.normal.z < cfg.walkableNormalZ) return;

    p.pos = tr.endPos;
    p.groundNormal = tr.normal;
    p.vel.z = 0.0;
    p.onGround = true;
}

void updateCrouch(Player& p, bool wantCrouch, const CollisionWorld& world, const MovementConfig& cfg) {
    const double diff = cfg.standHeight - cfg.crouchHeight;
    const Hull standing{cfg.hullHalfWidth, cfg.standHeight};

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
        if (world.isFree(lowered, standing)) {
            p.pos = lowered;
            p.crouched = false;
            return;
        }
    }
    // 발 위치 그대로 일어선다. 머리 위가 막혀 있으면 계속 웅크린다.
    if (world.isFree(p.pos, standing)) p.crouched = false;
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
    if (p.sprinting && in.forward > 0.0) return cfg.sprintSpeed;
    return cfg.walkSpeed;
}

void tickTimers(Player& p, double dt) {
    p.jumpBuffer = std::max(0.0, p.jumpBuffer - dt);
    p.slideBoostTimer = std::max(0.0, p.slideBoostTimer - dt);
    p.wallContactTimer = std::max(0.0, p.wallContactTimer - dt);
    p.wallJumpTimer = std::max(0.0, p.wallJumpTimer - dt);
    p.zipCooldown = std::max(0.0, p.zipCooldown - dt);
}

// ---------------------------------------------------------------------------
// 집라인
// ---------------------------------------------------------------------------

/// 선분 a-b 위에서 점 q 에 가장 가까운 위치 (0..1)
double closestT(const Zipline& z, const Vec3& q) {
    const Vec3 d = z.b - z.a;
    const double len2 = d.dot(d);
    if (len2 < 1e-12) return 0.0;
    return std::clamp((q - z.a).dot(d) / len2, 0.0, 1.0);
}

Vec3 pointAt(const Zipline& z, double t) { return z.a + (z.b - z.a) * t; }

bool isVertical(const Zipline& z, const MovementConfig& cfg) {
    return std::abs((z.b - z.a).normalized().z) >= cfg.verticalZiplineMinZ;
}

void detachZipline(Player& p, ZipEvent why, const MovementConfig& cfg) {
    p.zipLastLine = p.zipline;
    p.zipline = -1;
    p.zipCooldown = cfg.ziplineRegrabCooldown;
    p.zipEvent = why;
    p.onGround = false;
}

void attachZipline(Player& p, int index, double t, const Zipline& z, const YawBasis& basis, const MovementConfig& cfg) {
    const Vec3 dir = (z.b - z.a).normalized();
    p.zipVertical = isVertical(z, cfg);
    if (p.zipVertical) {
        p.zipDir = dir.z > 0.0 ? 1.0 : -1.0;  // 수직 집라인은 항상 위로
    } else {
        // 바라보는 쪽으로 탄다 (정확히 옆을 보면 지금 움직이던 쪽)
        const double facing = basis.forward.x * dir.x + basis.forward.y * dir.y;
        p.zipDir = facing > 1e-6 ? 1.0 : (facing < -1e-6 ? -1.0 : (p.vel.dot(dir) >= 0.0 ? 1.0 : -1.0));
    }
    // 줄로 뛰어들기: 줄 방향으로 움직이던 속도를 이어받고, ziplineCarryStart 를 넘는 만큼은 한 번 더 얹는다.
    // 목표 속도보다 빠르면 천천히(ziplineOverspeedDecay) 줄어든다
    const double along = std::max(0.0, p.vel.dot(dir * p.zipDir));
    p.zipEntrySpeed = along;
    p.zipSpeed = p.zipVertical ? along : along + std::max(0.0, along - cfg.ziplineCarryStart);
    p.zipRideTime = 0.0;
    p.zipline = index;
    p.zipT = t;
    p.pos = pointAt(z, t) - Vec3{0, 0, cfg.ziplineHangHeight};
    p.vel = dir * (p.zipDir * p.zipSpeed);
    p.onGround = false;
    p.sliding = false;
    p.crouched = false;
    p.sprinting = false;
    p.wallJumpCount = 0;  // 줄에 매달리면 착지와 같이 벽점프 횟수 초기화
    p.jumpBuffer = 0.0;   // 잡기 직전에 누른 점프로 바로 내리지 않게
    p.zipEvent = ZipEvent::Attach;
}

/// 줄을 타고 한 틱 이동. 점프 = 속도를 가지고 내리기, 웅크리기(누른 순간) = 그냥 떨어지기, 끝 = 날아가며 내리기
void rideZipline(Player& p, const Input& in, bool crouchPressed, const YawBasis& basis, const CollisionWorld& world,
                 const MovementConfig& cfg, double dt) {
    const auto& lines = world.ziplines();
    if (p.zipline >= static_cast<int>(lines.size())) {
        detachZipline(p, ZipEvent::Drop, cfg);
        return;
    }
    const Zipline& z = lines[static_cast<std::size_t>(p.zipline)];
    const Vec3 d = z.b - z.a;
    const double len = d.length();
    const Vec3 dir = d * (1.0 / std::max(len, 1e-9));

    // 목표 속도로 가속/감속
    const double target = p.zipVertical ? cfg.verticalZiplineSpeed : cfg.ziplineSpeed;
    p.zipSpeed = p.zipSpeed < target ? std::min(target, p.zipSpeed + cfg.ziplineAccel * dt)
                                     : std::max(target, p.zipSpeed - cfg.ziplineOverspeedDecay * dt);
    const Vec3 rideVel = dir * (p.zipDir * p.zipSpeed);
    (void)in;

    // 점프: 줄 속도를 그대로 가지고 위로 뛰어 내린다 (집라인 점프).
    // 잡은 직후(ziplineSuperJumpWindow 안)에 뛰면 슈퍼 점프: 훨씬 높이, 시선 방향으로 더 멀리
    if (p.jumpBuffer > 0.0) {
        const bool super = !p.zipVertical && p.zipRideTime <= cfg.ziplineSuperJumpWindow;
        p.vel = rideVel;
        p.vel.z = std::max(p.vel.z, super ? cfg.ziplineSuperJumpSpeed : cfg.ziplineJumpSpeed);
        const double push = super ? cfg.ziplineSuperJumpPush : (p.zipVertical ? cfg.ziplineJumpPush : 0.0);
        p.vel.x += basis.forward.x * push;  // 수직 줄에서는 이 힘으로 줄에서 떨어진다
        p.vel.y += basis.forward.y * push;
        p.jumpBuffer = 0.0;
        detachZipline(p, super ? ZipEvent::SuperJump : ZipEvent::Jump, cfg);
        return;
    }
    p.zipRideTime += dt;
    // 웅크리기를 누른 순간: 그냥 놓고 떨어진다
    if (crouchPressed) {
        p.vel = rideVel;
        detachZipline(p, ZipEvent::Drop, cfg);
        return;
    }

    // 줄을 따라 이동 (매달린 몸이 벽에 부딪히면 놓친다)
    const double newT = std::clamp(p.zipT + p.zipDir * p.zipSpeed * dt / std::max(len, 1e-9), 0.0, 1.0);
    const bool reachedEnd = (p.zipDir > 0.0 && newT >= 1.0) || (p.zipDir < 0.0 && newT <= 0.0);
    const Vec3 targetPos = pointAt(z, newT) - Vec3{0, 0, cfg.ziplineHangHeight};
    const Hull standing{cfg.hullHalfWidth, cfg.standHeight};
    const TraceResult tr = world.trace(p.pos, targetPos, standing);
    if (tr.startSolid || tr.hit) {
        if (!tr.startSolid) p.pos = tr.endPos;
        p.vel = {};
        detachZipline(p, ZipEvent::Blocked, cfg);
        return;
    }
    p.pos = targetPos;
    p.zipT = newT;
    p.vel = rideVel;

    if (reachedEnd) {
        if (p.zipVertical && rideVel.z > 0.0) {
            // 수직 집라인 꼭대기: 바라보는 쪽 앞으로 밀어 올려 준다 (난간 위로 올라서기)
            p.vel = basis.forward * cfg.verticalZiplineExitPush;
            p.vel.z = cfg.verticalZiplineExitUp;
            detachZipline(p, ZipEvent::TopExit, cfg);
        } else {
            detachZipline(p, ZipEvent::End, cfg);  // 줄 속도 그대로 날아간다
        }
    }
}

}  // namespace

int findGrabbableZipline(const Player& p, const CollisionWorld& world, const MovementConfig& cfg, double* outT) {
    if (p.onZipline()) return -1;
    const Vec3 hands = p.pos + Vec3{0, 0, cfg.ziplineHangHeight};
    const Hull standing{cfg.hullHalfWidth, cfg.standHeight};
    const auto& lines = world.ziplines();
    int best = -1;
    double bestDist = cfg.ziplineGrabRadius;
    double bestT = 0.0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (p.zipCooldown > 0.0 && static_cast<int>(i) == p.zipLastLine) continue;  // 방금 내린 줄만 잠깐 못 잡는다
        const double t = closestT(lines[i], hands);
        const double dist = (pointAt(lines[i], t) - hands).length();
        if (dist > bestDist) continue;
        // 매달릴 자리가 벽 속이면 못 잡는다
        if (!world.isFree(pointAt(lines[i], t) - Vec3{0, 0, cfg.ziplineHangHeight}, standing)) continue;
        best = static_cast<int>(i);
        bestDist = dist;
        bestT = t;
    }
    if (outT && best >= 0) *outT = bestT;
    return best;
}

// ---------------------------------------------------------------------------
// 한 틱
// ---------------------------------------------------------------------------

/// 탭 스트레이프: 수평 속도의 방향을 wishDir 쪽으로 최대 tapStrafeMaxTurn 만큼 돌린다
static void tapStrafe(Player& p, const Vec3& wishDir, const MovementConfig& cfg) {
    const double speed = p.vel.length2D();
    if (speed < 1.0 || wishDir.length2D() < 0.5) return;
    constexpr double kPi = 3.14159265358979323846;
    const double current = std::atan2(p.vel.y, p.vel.x);
    const double target = std::atan2(wishDir.y, wishDir.x);
    const double diff = std::remainder(target - current, 2.0 * kPi);  // -pi..pi
    const double maxTurn = cfg.tapStrafeMaxTurn * kPi / 180.0;
    const double turn = std::clamp(diff, -maxTurn, maxTurn);
    // 꺾은 만큼만 속도를 잃는다 (최대로 꺾으면 tapStrafeSpeedKeep, 안 꺾으면 그대로)
    const double kept = speed * (1.0 - (1.0 - cfg.tapStrafeSpeedKeep) * std::abs(turn) / maxTurn);
    p.vel.x = std::cos(current + turn) * kept;
    p.vel.y = std::sin(current + turn) * kept;
    p.tapStrafeTurn = turn * 180.0 / kPi;
}

void tickPlayer(Player& p, const Input& in, const CollisionWorld& world, const MovementConfig& cfg, double dt) {
    p.yaw = in.yaw;

    // 1) 입력 → 원하는 이동 방향과 속도
    const YawBasis basis = yawBasis(p.yaw);
    const Vec3 wish = basis.forward * std::clamp(in.forward, -1.0, 1.0) +
                      basis.right * std::clamp(in.right, -1.0, 1.0);
    const double inputAmount = std::min(wish.length(), 1.0);
    const Vec3 wishDir = wish.normalized();

    // 2) 점프 입력: 누른 순간만 인정하고 잠깐 기억해 둔다 (버퍼)
    const bool jumpPressed = in.jump && !p.jumpHeld;
    p.jumpHeld = in.jump;
    if (jumpPressed) p.jumpBuffer = cfg.jumpBufferTime;
    const bool forwardPressed = in.forward > 0.0 && !p.forwardHeld;
    p.forwardHeld = in.forward > 0.0;
    p.tapStrafeTurn = 0.0;

    // 달리기 토글: 누를 때마다 켜기/끄기. 앞으로 가지 않으면 꺼진다.
    if (in.sprintToggle) p.sprinting = !p.sprinting;
    if (in.forward <= 0.0) p.sprinting = false;

    const bool crouchPressed = in.crouch && !p.crouchHeld;
    p.crouchHeld = in.crouch;
    p.wallJumped = false;
    p.zipEvent = ZipEvent::None;

    // 2-1) 집라인을 타는 중이면 줄을 따라서만 움직인다 (마찰·중력·충돌 이동 없음)
    if (p.onZipline()) {
        // 이번 틱에 내렸으면 다음 틱부터 일반 공중 이동
        rideZipline(p, in, crouchPressed, basis, world, cfg, dt);
        tickTimers(p, dt);
        return;
    }

    // 3) 웅크리기 / 슬라이드. 웅크리면 달리기는 끊긴다 (슬라이드는 속도로 판정하므로 그대로 나간다)
    updateCrouch(p, in.crouch, world, cfg);
    if (p.crouched) p.sprinting = false;
    updateSlide(p, cfg);

    // 4) 점프. 착지한 바로 그 틱에 점프하면 마찰을 한 번도 받지 않는다 → 버니합
    bool jumpedThisTick = false;
    if (p.onGround && p.jumpBuffer > 0.0) {
        p.vel.z = cfg.jumpSpeed;
        p.onGround = false;
        p.sliding = false;  // 슬라이드 점프: 슬라이드 속도를 그대로 들고 공중으로
        p.jumpBuffer = 0.0;
        p.sprinting = false;  // 점프하면 달리기 토글은 끊긴다
        jumpedThisTick = true;
    }

    // 4-1) 벽점프 (월 바운스): 공중에서 최근 벽에 닿았고 점프 입력이 있으면 벽을 차고 튕겨 나간다.
    //      벽을 향하던 속도는 버리고, 벽을 따라가던 속도는 유지한 채 바깥·위쪽 속도를 더한다.
    if (!p.onGround && p.jumpBuffer > 0.0 && p.wallContactTimer > 0.0 && p.wallJumpTimer <= 0.0 &&
        p.wallJumpCount < cfg.maxWallJumps) {
        const Vec3& n = p.wallNormal;
        const double into = p.vel.x * n.x + p.vel.y * n.y;  // < 0 이면 벽 쪽으로 가는 중
        if (into < 0.0) {
            p.vel.x -= n.x * into;
            p.vel.y -= n.y * into;
        }
        p.vel.x += n.x * cfg.wallJumpPush;
        p.vel.y += n.y * cfg.wallJumpPush;
        p.vel.z = std::max(p.vel.z, cfg.wallJumpSpeed);
        p.jumpBuffer = 0.0;
        p.wallContactTimer = 0.0;  // 같은 접촉으로 두 번 튕기지 않게
        p.wallJumpTimer = cfg.wallJumpCooldown;
        ++p.wallJumpCount;
        p.sprinting = false;
        p.wallJumped = true;
    }

    // 5) 마찰 + 가속 (목표 속도는 위에서 바뀐 웅크림/달리기 상태로 계산)
    const double wishSpeed = wishSpeedFor(p, in, cfg) * inputAmount;
    if (p.onGround) {
        const double friction = cfg.friction * (p.sliding ? cfg.slideFrictionScale : 1.0);
        applyFriction(p.vel, friction, cfg.stopSpeed, dt);
        accelerate(p.vel, wishDir, wishSpeed, cfg.groundAccel, dt);
    } else {
        if (forwardPressed && !jumpedThisTick) tapStrafe(p, wishDir, cfg);
        airAccelerate(p.vel, wishDir, wishSpeed, cfg.airAccel, cfg.airSpeedCap, dt);
    }

    // 6) 중력 (공중일 때만). 지상에서는 수직 속도 0 으로 바닥을 따라 움직인다.
    if (p.onGround) {
        p.vel.z = 0.0;
    } else {
        p.vel.z -= cfg.gravity * dt;
    }

    // 7) 충돌을 고려한 이동. trace 는 이동 경로 전체를 검사하므로 아무리 빨라도 벽을 뚫지 않는다.
    const Hull hull = p.hull(cfg);
    const bool wasOnGround = p.onGround;
    if (wasOnGround) {
        stepSlideMove(p, world, hull, cfg, dt);
    } else {
        slideMove(p, world, hull, cfg, dt);
    }

    // 8) 바닥 판정 + 바닥에 붙이기 (점프한 틱은 제외)
    if (jumpedThisTick) {
        p.onGround = false;
    } else {
        categorizePosition(p, world, hull, cfg, wasOnGround);
    }
    if (!p.onGround) p.sliding = false;
    if (p.onGround) p.wallJumpCount = 0;  // 착지하면 벽점프 횟수 초기화

    // 9) 집라인 잡기: E 를 누르고 있고 손 닿는 곳에 줄이 있으면 매달린다 (다음 틱부터 줄을 탄다)
    if (in.use) {
        double t = 0.0;
        const int z = findGrabbableZipline(p, world, cfg, &t);
        if (z >= 0) attachZipline(p, z, t, world.ziplines()[static_cast<std::size_t>(z)], basis, cfg);
    }

    // 10) 타이머
    tickTimers(p, dt);
}

}  // namespace movephys
