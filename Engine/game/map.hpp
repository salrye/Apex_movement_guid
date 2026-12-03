// 무브먼트 테스트용 맵. 각 구역은 엔진 기능 하나씩을 눈으로 확인하기 위한 것이다.
#pragma once

#include <string>
#include <vector>

#include "movephys/collision.hpp"

namespace game {

struct Rgba {
    unsigned char r, g, b, a;
};

enum class BlockKind { Floor, Solid, Decor };

struct MapBlock {
    movephys::AABB box;
    Rgba color;
    BlockKind kind = BlockKind::Solid;
};

struct SpawnPoint {
    std::string name;
    movephys::Vec3 pos;
    double yaw = 0.0;  // 라디안
};

struct TestMap {
    std::vector<MapBlock> blocks;
    std::vector<SpawnPoint> spawns;

    /// 물리 계산에 들어가는 박스만 (장식 제외)
    std::vector<movephys::AABB> solids() const;
};

TestMap buildTestMap();

}  // namespace game
