// 콘솔 데모: 미리 정한 입력 시나리오를 재생하고 속도 변화를 표로 출력한다.
//   전력질주 → 슬라이드 → 슬라이드 점프 → 에어 스트레이프 + 버니합 → 정지
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>  // 콘솔 한글 출력(UTF-8)
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "movephys/simulation.hpp"

using namespace movephys;

namespace {

const char* stateName(const Player& p) {
    if (p.sliding) return "SLIDE";
    if (!p.onGround) return "AIR";
    return p.crouched ? "CROUCH" : "GROUND";
}

const char* phaseName(double t) {
    if (t < 1.5) return "sprint";
    if (t < 2.0) return "slide";
    if (t < 5.0) return "slide-jump + strafe + bhop";
    return "release";
}

/// 시나리오: 시간 t 와 현재 상태로 입력을 만든다 (사람 대신 "플레이어 봇").
Input scriptedInput(double t, const Player& p, long tick) {
    Input in;
    if (t < 1.5) {                    // 앞으로 전력질주
        in.forward = 1;
        in.sprintToggle = (tick == 0);  // 처음에 한 번 눌러 달리기 켜기
    } else if (t < 2.0) {             // 웅크려서 슬라이드
        in.crouch = true;
    } else if (t < 5.0) {             // 슬라이드 점프 후 공중에서 스트레이프, 착지마다 다시 점프
        in.jump = (tick % 2 == 0);    // 마우스 휠 점프처럼 연타
        // 0.5초마다 좌/우 스트레이프 방향을 바꾸고, 시선은 진행 방향을 따라간다
        const bool left = static_cast<long>(t * 2) % 2 == 0;
        in.right = left ? -1.0 : 1.0;
        in.yaw = std::atan2(p.vel.y, p.vel.x);
    }
    return in;
}

}  // namespace

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    MovementConfig cfg;
    const std::vector<AABB> world = {
        AABB::fromSize(-100000, -100000, -50, 200000, 200000, 50),  // 바닥 (윗면 z=0)
    };
    Simulation sim(cfg, world, {0, 0, 0});

    std::printf("%6s  %-7s %9s %8s   %s\n", "time", "state", "speed", "height", "phase");
    std::printf("------  ------- --------- --------   ---------------------------\n");

    double peak = 0.0;
    const long totalTicks = static_cast<long>(7.0 * cfg.tickRate);
    for (long i = 0; i < totalTicks; ++i) {
        const double t = sim.time();
        sim.tick(scriptedInput(t, sim.player(), i));

        const Player& p = sim.player();
        peak = std::max(peak, p.speed2D());
        if (i % 6 == 0) {  // 0.1초마다 출력
            std::printf("%5.1fs  %-7s %6.1f u/s %6.1f u   %s\n",
                        t, stateName(p), p.speed2D(), p.pos.z, phaseName(t));
        }
    }

    std::printf("\n최고 속도: %.1f u/s  (전력질주 최고 속도 %.0f u/s 대비 %.0f%%)\n",
                peak, cfg.sprintSpeed, 100.0 * peak / cfg.sprintSpeed);
    return 0;
}
