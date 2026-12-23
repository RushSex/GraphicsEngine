#pragma once
#include "World/Hex.hpp"
#include "Graphics/Water/Normals.hpp"

namespace ge::preview {
inline Point sampleNormal(const ripple::Tile& tile, const float u, const float v) {
    constexpr int n = ripple::size;
    constexpr int mask = n - 1;
    const float x = u * n - 0.5f;
    const float y = v * n - 0.5f;
    const int i = static_cast<int>(std::floor(x));
    const int j = static_cast<int>(std::floor(y));
    Point result{};
    for (int a = 0; a < 2; a++) {
        for (int b = 0; b < 2; b++) {
            const float weight = (a ? x - i : 1 - (x - i)) * (b ? y - j : 1 - (y - j));
            const int rowIndex = j + b;
            const int columnIndex = i + a;
            const int row = rowIndex & mask;
            const int column = columnIndex & mask;
            const auto [pixelX, pixelY] = tile[row * n + column];
            result.x += weight * (static_cast<int>(pixelX) - 128) / 127.0f;
            result.y += weight * (static_cast<int>(pixelY) - 128) / 127.0f;
        }
    }
    return result;
}
} // namespace ge::preview
