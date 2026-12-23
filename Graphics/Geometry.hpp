#pragma once
#include "World/HeightField.hpp"
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace ge {
struct Tint {
    std::uint8_t r, g, b, material;
};

struct Vertex {
    float x, y, z;
    Tint tint;

    [[nodiscard]] Point point() const {
        return {.x = x, .y = y};
    }
};

static_assert(sizeof(Vertex) == 16 && offsetof(Vertex, tint) == 12);
static_assert(std::is_trivially_copyable_v<Vertex>);
constexpr int divisions = 8;
constexpr int steps = resolution / divisions;
constexpr int gridSize = steps * steps * 6;
using Index = std::uint32_t;

struct TerrainChunk {
    Point low, high;
    unsigned first, count;
};

struct Footprint {
    float x, y, radius;
};

struct Ground {
    std::vector<Footprint> contacts;
    std::vector<Vertex> vertices;
    std::vector<Index> indices;
    std::vector<TerrainChunk> chunks;

    [[nodiscard]] static float bedAt(const float x, const float y) {
        return heightField().bedAt(x, y);
    }
};
} // namespace ge
