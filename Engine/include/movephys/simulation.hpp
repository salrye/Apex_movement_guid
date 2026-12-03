// 고정 타임스텝 루프. 화면 프레임 속도(30/144/240fps)와 상관없이
// 물리는 항상 같은 간격(1/tickRate 초)으로 계산되므로 결과가 재현 가능하다.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "movephys/collision.hpp"
#include "movephys/config.hpp"
#include "movephys/movement.hpp"

namespace movephys {

class Simulation {
public:
    Simulation(MovementConfig config, std::vector<AABB> solids, Vec3 spawn)
        : cfg_(config), solids_(std::move(solids)), spawn_(spawn) {
        reset();
    }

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

    /// 정확히 한 틱 진행
    void tick(const Input& input) {
        prevPos_ = player_.pos;
        tickPlayer(player_, input, solids_, cfg_, cfg_.dt());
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
    const std::vector<AABB>& solids() const { return solids_; }
    std::uint64_t tickCount() const { return tickCount_; }
    double time() const { return static_cast<double>(tickCount_) * cfg_.dt(); }

private:
    MovementConfig cfg_;
    std::vector<AABB> solids_;
    Vec3 spawn_;
    Player player_;
    Vec3 prevPos_;
    double accumulator_ = 0.0;
    std::uint64_t tickCount_ = 0;
};

}  // namespace movephys
