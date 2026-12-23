#pragma once
#include "Graphics/Geometry.hpp"
#include "Camera/View.hpp"

namespace ge::test {
// Retain the old coarse algorithm only as an independent test baseline.
inline bool chunkVisible(const TerrainChunk& chunk, const View& view, const bool reflected = false) {
    const auto& [lowX, lowY] = chunk.low;
    const auto& [highX, highY] = chunk.high;
    unsigned mask = 15;
    for (unsigned i = 0; i < 8; i++) {
        // Keep space for tree crowns, cliff outcrops and mirrored geometry.
        const auto [projectedX, projectedY] =
            view.project({.x = i & 1 ? highX + 0.9f : lowX - 0.9f, .y = i & 2 ? highY + 0.9f : lowY - 0.9f},
                         i & 4       ? 2.4f
                         : reflected ? -1.0f
                                     : bathymetry::rockBase);
        unsigned outside = 0;
        if (projectedX < -1.00001f) {
            outside |= 1;
        }
        if (projectedX > 1.00001f) {
            outside |= 2;
        }
        if (projectedY < -1.00001f) {
            outside |= 4;
        }
        if (projectedY > 1.00001f) {
            outside |= 8;
        }
        mask &= outside;
    }
    return mask == 0;
}
} // namespace ge::test
