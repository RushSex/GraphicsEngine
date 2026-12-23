#pragma once
#include "Graphics/Geometry.hpp"
#include <algorithm>
#include <cstdint>
#include <utility>

namespace ge::coast {
// Shared with surfaceDetail() in Seabed.hlsli. The atlas instead stores shadow in byte four.
enum class Material : std::uint8_t { ground = 0, stone = 1, leaf = 2, bark = 3, coral = 4 };

struct Colour {
    float r, g, b;

    Colour operator*(const float f) const {
        return {.r = r * f, .g = g * f, .b = b * f};
    }

    Colour operator+(const Colour c) const {
        return {.r = r + c.r, .g = g + c.g, .b = b + c.b};
    }
};

inline Colour mix(const Colour a, const Colour b, const float t) {
    return a * (1 - t) + b * t;
}

inline std::uint8_t channel(const float v) {
    return static_cast<std::uint8_t>(std::clamp(v + 0.5f, 0.0f, 255.0f));
}

inline Tint pack(const Colour c, const std::uint8_t alpha) {
    return {.r = channel(c.r), .g = channel(c.g), .b = channel(c.b), .material = alpha};
}

inline Tint pack(const Colour c, const Material material) {
    return pack(c, std::to_underlying(material));
}

constexpr float sunX = -0.95f, sunY = -0.53f;

} // namespace ge::coast
