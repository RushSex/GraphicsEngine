#pragma once
#include <algorithm>
#include <cmath>

namespace ge {
constexpr int mapRadius = 9;
constexpr float root3 = 1.73205080757f;

struct Cell {
    int q, r;

    [[nodiscard]] bool valid() const noexcept {
        return std::max({std::abs(q), std::abs(r), std::abs(q + r)}) <= mapRadius;
    }

    bool operator==(const Cell&) const = default;
};

constexpr Cell none{.q = mapRadius + 2, .r = 0};

struct Point {
    float x, y;
};

[[nodiscard]] constexpr Point center(const Cell cell) {
    return {.x = root3 * (cell.q + 0.5f * cell.r), .y = 1.5f * cell.r};
}

// Cube rounding. Keep the same tie rule as Hex.hlsl.
[[nodiscard]] inline Cell locate(const Point point) {
    const float r = point.y / 1.5f;
    const float q = point.x / root3 - 0.5f * r;
    const float s = -q - r;
    int a = static_cast<int>(std::floor(q + 0.5f));
    int b = static_cast<int>(std::floor(r + 0.5f));
    const int c = static_cast<int>(std::floor(s + 0.5f));
    const float x = std::abs(a - q);
    const float y = std::abs(b - r);
    if (const float z = std::abs(c - s); x > y && x > z) {
        a = -b - c;
    } else if (y > z) {
        b = -a - c;
    }
    const Cell tile{.q = a, .r = b};
    return tile.valid() ? tile : none;
}

constexpr int sideLength = 2 * mapRadius + 1;

[[nodiscard]] constexpr int indexOf(const Cell a) {
    return (a.r + mapRadius) * sideLength + a.q + mapRadius;
}

inline int distanceHex(const Cell a, const Cell b) {
    const int q = a.q - b.q;
    const int r = a.r - b.r;
    return std::max({std::abs(q), std::abs(r), std::abs(q + r)});
}
} // namespace ge
