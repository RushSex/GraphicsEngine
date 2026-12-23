#pragma once
#include "World/Terrain.hpp"
#include <vector>

namespace ge {
// The picking code keeps only this grid after GPU upload. Mesh decoration,
// index buffers and baked colors have a shorter lifetime.
constexpr int stride = resolution + 1;
constexpr int groundCount = stride * stride;

struct HeightField {
    std::vector<float> samples;

    static Point xy(const int x, const int y) {
        return {.x = x * spacing - halfSpan, .y = y * spacing - halfSpan};
    }

    HeightField() : samples(groundCount) {
        for (int y = 0; y <= resolution; y++) {
            for (int x = 0; x <= resolution; x++) {
                samples[y * stride + x] = elevation(xy(x, y));
            }
        }
    }

    [[nodiscard]] float bed(const int x, const int y) const {
        return samples[std::clamp(y, 0, resolution) * stride + std::clamp(x, 0, resolution)];
    }

    [[nodiscard]] float bedAt(const float x, const float y) const {
        const float fx = (x + halfSpan) / spacing;
        const float fy = (y + halfSpan) / spacing;
        const int i = static_cast<int>(fx);
        const int j = static_cast<int>(fy);
        const float u = fx - i;
        const float v = fy - j;
        return u > v ? (1 - u) * bed(i, j) + (u - v) * bed(i + 1, j) + v * bed(i + 1, j + 1)
                     : (1 - v) * bed(i, j) + (v - u) * bed(i, j + 1) + u * bed(i + 1, j + 1);
    }
};

inline const HeightField& heightField() {
    static const HeightField grid;
    return grid;
}
} // namespace ge
