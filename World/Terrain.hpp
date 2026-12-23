#pragma once
#include "World/Hex.hpp"
#include "World/OceanFloor.hpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <utility>

namespace ge {
enum class TerrainType : unsigned char { Ocean, Coast, OpenLand };

struct Tile {
    Cell id;
    TerrainType type = TerrainType::Ocean;
};

constexpr int coastWidth = 2;

inline bool isLand(const Cell id) {
    auto [x, y] = center(id);
    return std::hypot(x + 3, y + 1) < 5.4f || std::hypot(x - 0.7f, y - 3) < 4.2f ||
           std::hypot(x - 4, y - 4) < 2.6f || std::hypot(x - 6, y + 5) < 2.55f;
}

[[nodiscard]] inline TerrainType classify(const Cell id) {
    if (isLand(id)) {
        return TerrainType::OpenLand;
    }
    for (int q = -coastWidth; q <= coastWidth; ++q) {
        for (int r = -coastWidth; r <= coastWidth; ++r) {
            if (const Cell neighbor{.q = id.q + q, .r = id.r + r};
                neighbor.valid() && distanceHex(id, neighbor) <= coastWidth && isLand(neighbor)) {
                return TerrainType::Coast;
            }
        }
    }
    return TerrainType::Ocean;
}

inline constexpr int tileCount = 1 + 3 * mapRadius * (mapRadius + 1);
using TileMap = std::array<Tile, tileCount>;

[[nodiscard]] inline const TileMap& terrain() {
    static const TileMap tiles = [] {
        TileMap result{};
        std::size_t next = 0;
        for (int q = -mapRadius; q <= mapRadius; ++q) {
            for (int r = -mapRadius; r <= mapRadius; ++r) {
                if (const Cell id{.q = q, .r = r}; id.valid()) {
                    result[next++] = {.id = id, .type = classify(id)};
                }
            }
        }
        return result;
    }();
    return tiles;
}

// Callers must validate the axial coordinates before indexing the square table.
[[nodiscard]] inline TerrainType terrainAt(const Cell id) {
    static const auto types = [] {
        std::array<TerrainType, sideLength * sideLength> result{};
        for (const auto& [tileId, tileType] : terrain()) {
            result[indexOf(tileId)] = tileType;
        }
        return result;
    }();
    assert(id.valid());
    return types[indexOf(id)];
}

using Height = short; // hundredths of one world unit
constexpr Height oceanDatum = 0, coastFloor = 35, waterLevel = 70, openLand = 100;
inline constexpr std::array levels{oceanDatum, coastFloor, openLand};
constexpr int resolution = 384;
constexpr float halfSpan = 18;
constexpr float seaZ = 0.01f * waterLevel;
constexpr float spacing = 2 * halfSpan / resolution;

// A compact radial kernel gives equal slopes on both sides of a hex edge.
// The warp vanishes at cell centres. The logical rings remain 2 cells wide.
inline float elevation(const Point p) {
    const Cell cell = locate(p);
    if (!cell.valid()) {
        return bathymetry::basin(p.x, p.y);
    }
    const auto [hexX, hexY] = center(cell);
    const float dx = p.x - hexX;
    const float dy = p.y - hexY;
    const float mask = waves::rampWater(0, 0.52f, dx * dx + dy * dy);
    constexpr auto noise = waves::seaNoise;
    const float x = p.x + mask * (0.81f * (noise(0.61f * p.x, 0.61f * p.y) - 0.5f) +
                                  0.27f * (noise(1.74f * p.x + 7, 1.74f * p.y) - 0.5f) +
                                  0.095f * (noise(5 * p.x, 5 * p.y) - 0.5f));
    const float y = p.y + mask * (0.78f * (noise(0.64f * p.x + 11, 0.64f * p.y) - 0.5f) +
                                  0.24f * (noise(1.85f * p.x, 1.85f * p.y + 7) - 0.5f) +
                                  0.082f * (noise(5 * p.x, 5 * p.y + 34) - 0.5f));
    const Cell seed = locate({.x = x, .y = y});
    if (!seed.valid()) {
        return bathymetry::basin(p.x, p.y);
    }
    float sum = 0.0f;
    float weight = 0.0f;
    for (int q = -1; q <= 1; q++) {
        for (int r = -1; r <= 1; r++) {
            Cell id{.q = seed.q + q, .r = seed.r + r};
            if (!id.valid() || distanceHex(seed, id) > 1) {
                continue;
            }
            const auto [centerX, centerY] = center(id);
            const float px = x - centerX;
            const float py = y - centerY;
            float w = std::max(0.0f, 1.0f - (px * px + py * py) / 3.0f);
            w = w * w * w;
            sum += w * levels[std::to_underlying(terrainAt(id))];
            weight += w;
        }
    }
    const float z = sum * 0.01f / weight;
    const float shelf = waves::rampWater(0.01f, 0.26f, z) * (1 - waves::rampWater(0.4f, 0.67f, z));
    const float relief =
        0.18f * (noise(0.91f * x + 46, 1.01f * y) - 0.5f) + 0.053f * (noise(2.31f * x, 2.4f * y) - 0.5f);
    // A convex berm eases into a gently sloping intertidal zone.
    const float berm = (seaZ - z) * 0.41f * (1 - waves::rampWater(0, 0.27f, std::abs(seaZ - z)));
    return bathymetry::join(p.x, p.y, z, z + mask * (shelf * relief + berm));
}

inline Height sampleHeight(const Point pos) {
    return static_cast<Height>(std::lround(100.0f * elevation(pos)));
}
} // namespace ge
