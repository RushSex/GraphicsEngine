#pragma once
#include "Graphics/Water.hpp"
#include <algorithm>
#include <cmath>

namespace ge::bathymetry {
// Elevations share the land coordinate system. Negative Z is valid.
constexpr float low = -1.16f;
constexpr float rockBase = -1.5f;
constexpr float high = 0.125f;

inline float folded(const float u, const float v) {
    return 1.0f - std::abs(2.0f * waves::seaNoise(u, v) - 1.0f);
}

inline float bell(const float v) {
    return std::exp(-v * v);
}

// Folded rock, winding valleys and submarine ridges. No tile-local coordinates.
inline float basin(const float x, const float y) {
    using waves::seaNoise;
    const float u =
        x + 0.93f * (seaNoise(0.77f * x, 0.81f * y) - 0.5f) + 0.21f * (seaNoise(2.6f * x, 2.4f * y) - 0.5f);
    const float v = y + 0.86f * (seaNoise(0.65f * x + 29, 0.77f * y) - 0.5f) +
              0.23f * (seaNoise(2.8f * x + 9, 2.3f * y) - 0.5f);
    const float r = std::sqrt(u * u + v * v);
    const float axis = r - 11.05f + 0.71f * std::sin(0.92f * u + 0.56f * v) +
                 1.08f * (seaNoise(0.48f * u, 0.48f * v) - 0.5f);
    const float ridge = bell(axis / 0.87f);
    const float trench = bell((axis - 1.42f + 0.40f * std::sin(u * 0.9f - v * 1.3f)) / 0.58f);
    const float knoll = std::pow(seaNoise(0.62f * u + 5, 0.67f * v), 3.0f);
    const float faults = 0.61f * folded(0.98f * u + 0.48f * v, 0.8f * v - 0.33f * u) +
                   0.27f * folded(1.7f * u - 1.24f * v, 1.56f * v + 1.6f * u) +
                   0.12f * folded(4.37f * u + v, 4.59f * v - u);
    const float apron = 0.33f * (seaNoise(0.41f * u, 0.4f * v + 14) - 0.5f);
    float z = -0.43f + apron + 0.31f * knoll + (0.21f + 0.43f * ridge) * (faults - 0.53f) +
              ridge * (0.28f + 0.24f * seaNoise(0.65f * x, 0.72f * y)) - 0.48f * trench;
    // Soft-limit pinnacles below the continental shelf.
    if (z > 0) {
        z = high * z / (high + z);
    }
    return std::max(low, z);
}

inline float join(const float x, const float y, const float datum, const float base) {
    if (datum >= 0.35f) {
        return base;
    }
    const float ocean = 1.0f - waves::rampWater(0.0f, 0.35f, datum);
    return base + ocean * basin(x, y);
}
} // namespace ge::bathymetry
