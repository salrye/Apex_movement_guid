// 고정 타임스텝 루프. 화면 프레임 속도(30/144/240fps)와 상관없이
// 물리는 항상 같은 간격(1/tickRate 초)으로 계산되므로 결과가 재현 가능하다.
#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "movephys/collision.hpp"
#include "movephys/config.hpp"
#include "movephys/movement.hpp"

namespace movephys {

class Simulation {
public:
    /// 아무 충돌 월드(상자 월드, Unreal 어댑터 등)로 시뮬레이션을 만든다
    Simulation(MovementConfig config, std::shared_ptr<const CollisionWorld> world, Vec3 spawn)
        : cfg_(config), world_(std::move(world)), spawn_(spawn) {
        reset();
    }

    /// 편의용: 상자 목록으로 BoxWorld 를 만들어 쓴다
    Simulation(MovementConfig config, std::vector<AABB> solids, Vec3 spawn)
        : Simulation(config, std::make_shared<BoxWorld>(std::move(solids)), spawn) {}

    void reset() {
        player_ = Player{};
        player_.pos = spawn_;
        prevPos_ = spawn_;
        accumulator_ = 0.0;
    }

    /// 다른 위치에서 새로 시작 (텔레포트)
    void respawn(const Vec3& spawn) {
        spawn_ = spawn;
        reset();
    }

    /// 물리 계산 주기(Hz)를 실행 중에 바꾼다. 플레이어 위치·속도·상태는 그대로 유지된다.
    void setTickRate(double hz) {
        if (hz <= 0.0) return;
        timeBase_ = time();  // 지금까지의 시간을 확정하고, 이후는 새 간격으로 센다
        tickBase_ = tickCount_;
        cfg_.tickRate = hz;
        accumulator_ = 0.0;
        prevPos_ = player_.pos;  // 보간이 튀지 않도록
    }

    /// 정확히 한 틱 진행
    void tick(const Input& input) {
        prevPos_ = player_.pos;
        tickPlayer(player_, input, *world_, cfg_, cfg_.dt());
        ++tickCount_;
    }

    /// 실제 경과 시간만큼 틱을 몰아서 실행한다.
    /// @return 보간 계수 alpha (0..1): 렌더링 위치 = interpolatedPos(alpha)
    double advance(double frameSeconds, const Input& input) {
        // 창 이동/탭 전환으로 시간이 크게 튀면 한꺼번에 수백 틱을 돌지 않도록 제한
        accumulator_ += frameSeconds < 0.25 ? frameSeconds : 0.25;
        while (accumulator_ >= cfg_.dt()) {
            tick(input);
            accumulator_ -= cfg_.dt();
        }
        return accumulator_ / cfg_.dt();
    }

    Vec3 interpolatedPos(double alpha) const { return lerp(prevPos_, player_.pos, alpha); }

    const Player& player() const { return player_; }
    Player& player() { return player_; }
    const MovementConfig& config() const { return cfg_; }
    const CollisionWorld& world() const { return *world_; }
    std::uint64_t tickCount() const { return tickCount_; }
    /// 시뮬레이션 경과 시간(초). 틱 속도가 중간에 바뀌어도 정확하다.
    double time() const { return timeBase_ + static_cast<double>(tickCount_ - tickBase_) * cfg_.dt(); }

private:
    MovementConfig cfg_;
    std::shared_ptr<const CollisionWorld> world_;
    Vec3 spawn_;
    Player player_;
    Vec3 prevPos_;
    double accumulator_ = 0.0;
    std::uint64_t tickCount_ = 0;
    // 경과 시간 = timeBase_ + (틱 수 - tickBase_) x dt. 매 틱 더하지 않으므로 오차가 쌓이지 않는다
    double timeBase_ = 0.0;
    std::uint64_t tickBase_ = 0;
};

}  // namespace movephys
