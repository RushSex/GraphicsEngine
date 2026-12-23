#pragma once
#include <cstddef>
#include <array>
#include <cmath>
#include <algorithm>
#include <vector>

namespace ge::ripple {
constexpr int size = 128;

struct Pixel {
    unsigned char x, y;
};

static_assert(sizeof(Pixel) == 2);
using Tile = std::array<Pixel, size * size>;

// Every mode has an integer phase coordinate u*x+v*y. Tabulate only its
// reachable range. Keeping the signed coordinate and addition order preserves
// the two packed normal maps, even at their rounding thresholds.
inline Tile make(const int layer) {
    constexpr int maxBand = 26;
    std::array<float, 2 * maxBand*(size - 1) + 1> slopes;

    struct Gradient {
        float x = 0, y = 0;
    };

    std::vector<Gradient> gradients(size * size);
    for (int k = 1; k <= 96; k++) {
        constexpr float tau = 6.28318530718f;
        unsigned seed = static_cast<unsigned>(k + layer * 137) * 0x9e3779b9u;
        seed = (seed ^ (seed >> 13)) * 0x85ebca6bu;
        const int band = k < 55 ? 11 : maxBand;
        const int u = static_cast<int>((seed >> 8) % (2 * band + 1)) - band;
        const int v = static_cast<int>((seed >> 17) % (2 * band + 1)) - band;
        const int first = (size - 1) * (std::min(0, u) + std::min(0, v));
        const int last = (size - 1) * (std::max(0, u) + std::max(0, v));
        const float phase = static_cast<float>(seed & 255u) * (tau / 256);
        const float norm = std::sqrt(static_cast<float>(1 + u * u + v * v));
        for (int p = first; p <= last; ++p) {
            slopes[p - first] = std::cos(tau * p / size + phase) * (k < 55 ? 0.09f : 0.058f) / norm;
        }
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                const float slope = slopes[u * x + v * y - first];
                auto& [gradientX, gradientY] = gradients[y * size + x];
                gradientX += u * slope;
                gradientY += v * slope;
            }
        }
    }
    Tile data{};
    for (std::size_t i = 0; i < data.size(); i++) {
        auto [dx, dy] = gradients[i];
        const float scale = 127.0f / std::sqrt(1 + dx * dx + dy * dy);
        data[i] = {.x = static_cast<unsigned char>(128 + std::lround(dx * scale)),
                   .y = static_cast<unsigned char>(128 + std::lround(dy * scale))};
    }
    return data;
}
} // namespace ge::ripple
