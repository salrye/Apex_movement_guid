#include "map.hpp"

#include <numbers>

namespace game {

using movephys::AABB;

std::vector<AABB> TestMap::solids() const {
    std::vector<AABB> out;
    for (const MapBlock& b : blocks) {
        if (b.kind != BlockKind::Decor) out.push_back(b.box);
    }
    return out;
}

TestMap buildTestMap() {
    TestMap m;
    auto solid = [&](AABB box, Rgba c) { m.blocks.push_back({box, c, BlockKind::Solid}); };
    auto decor = [&](AABB box, Rgba c) { m.blocks.push_back({box, c, BlockKind::Decor}); };

    constexpr double half = 4096.0;  // 맵 크기: 8192u x 8192u (약 208m)
    constexpr Rgba wallColor{70, 75, 90, 255};

    // 바닥 (윗면 z=0) — 렌더링은 격자로 따로 그린다
    m.blocks.push_back({AABB::fromSize(-half, -half, -64, 2 * half, 2 * half, 64), {40, 44, 52, 255}, BlockKind::Floor});

    // 외곽 벽
    solid(AABB::fromSize(-half - 64, -half - 64, 0, 2 * half + 128, 64, 512), wallColor);
    solid(AABB::fromSize(-half - 64, half, 0, 2 * half + 128, 64, 512), wallColor);
    solid(AABB::fromSize(-half - 64, -half, 0, 64, 2 * half, 512), wallColor);
    solid(AABB::fromSize(half, -half, 0, 64, 2 * half, 512), wallColor);

    // [1] 직선 주로: 256u 마다 거리 표시 기둥 (충돌 없음) — 속도감 확인용
    for (int i = 0; i <= 14; ++i) {
        const double x = 256.0 * i;
        const Rgba c = (i % 4 == 0) ? Rgba{240, 240, 240, 255} : Rgba{140, 140, 150, 255};
        decor(AABB::fromSize(x - 4, -304, 0, 8, 8, i % 4 == 0 ? 48 : 24), c);
        decor(AABB::fromSize(x - 4, 296, 0, 8, 8, i % 4 == 0 ? 48 : 24), c);
    }
    m.spawns.push_back({"Straight track", {0, 0, 0}, 0.0});

    // [2] 계단: 16u 높이 6단 → 높이 96 플랫폼 (걸어서 오르기 / 내려올 때 바닥에 붙기)
    for (int i = 0; i < 6; ++i) {
        const double x = 200.0 + 48.0 * i;
        const unsigned char shade = static_cast<unsigned char>(110 + 15 * i);
        solid(AABB::fromSize(x, 1200, 0, 888.0 - x, 320, 16.0 * (i + 1)), {60, shade, 200, 255});
    }
    m.spawns.push_back({"Stairs", {0, 1360, 0}, 0.0});

    // [3] 턱 높이 비교: 40(걸어서 X, 점프 O), 56(점프), 70(웅크리며 점프만), 90(불가)
    const double heights[] = {40, 56, 70, 90};
    const Rgba ledgeColors[] = {{90, 200, 120, 255}, {230, 210, 80, 255}, {240, 140, 60, 255}, {220, 70, 70, 255}};
    for (int k = 0; k < 4; ++k) {
        solid(AABB::fromSize(300.0 + 400.0 * k, -1520, 0, 160, 320, heights[k]), ledgeColors[k]);
    }
    m.spawns.push_back({"Ledges 40/56/70/90", {0, -1360, 0}, 0.0});

    // [4] 슬라이드 터널: 천장 높이 56 (선 키 72 는 못 들어가고, 웅크리기/슬라이드로 통과)
    constexpr Rgba tunnelColor{150, 100, 200, 255};
    solid(AABB::fromSize(-2800, -112, 0, 800, 32, 200), tunnelColor);
    solid(AABB::fromSize(-2800, 80, 0, 800, 32, 200), tunnelColor);
    solid(AABB::fromSize(-2800, -80, 56, 800, 160, 144), {120, 80, 170, 255});
    m.spawns.push_back({"Slide tunnel", {-3400, 0, 0}, 0.0});

    // [5] 얇은 벽(4u): 고속에서 벽을 뚫지 않는지 확인
    solid(AABB::fromSize(-1200, -2800, 0, 4, 800, 256), {220, 80, 80, 255});
    m.spawns.push_back({"Thin wall", {-2600, -2400, 0}, 0.0});

    // [6] 기둥 숲: 에어 스트레이프로 돌아다니기
    for (int i = 0; i < 5; ++i) {
        for (int j = 0; j < 5; ++j) {
            solid(AABB::fromSize(1600.0 + 300.0 * i, 1600.0 + 300.0 * j, 0, 64, 64, 256), {120, 120, 135, 255});
        }
    }
    m.spawns.push_back({"Pillars", {1200, 2200, 0}, 0.0});

    return m;
}

}  // namespace game
