#include "Tests/Check.hpp"
#include "Graphics/Mesh.hpp"
#include "Camera/Picking.hpp"
#include "Tests/OldCulling.hpp"
#include <iostream>
#include <utility>

namespace ge::test {
static void testMap() {
    const auto& cells = terrain();
    static_assert(tileCount == 271);
    if (groundMesh().vertices.size() <= groundCount || locate({.x = 50, .y = 50}).valid()) {
        fail("Unexpected map dimensions or invalid exterior lookup");
    }
    int totals[3]{};
    for (const auto [cellId, cellType] : cells) {
        int steps = 1000;
        for (const auto [otherId, otherType] : cells) {
            if (otherType == TerrainType::OpenLand) {
                int q = cellId.q - otherId.q;
                int r = cellId.r - otherId.r;
                steps = std::min(steps, (std::abs(q) + std::abs(r) + std::abs(q + r)) / 2);
            }
        }
        unsigned expected = steps == 0 ? 2u : steps <= 2 ? 1u : 0u;
        if (std::to_underlying(cellType) != expected || std::to_underlying(terrainAt(cellId)) != expected) {
            fail("Incorrect two-ring coastal classification");
        }
        ++totals[expected];
    }
    for (int count : totals) {
        if (!count) {
            fail("Missing terrain category");
        }
        std::cout << count << " ";
    }
    unsigned hits = 0;
    unsigned culled = 0;
    const auto& mesh = groundMesh();
    for (auto idx : mesh.indices) {
        if (idx >= mesh.vertices.size()) {
            fail("Vertex index outside mesh");
        }
    }
    for (const auto [tileId, tileType] : cells) {
        auto pos = center(tileId);
        auto h = levels[std::to_underlying(tileType)];
        // The ocean datum is a reference level, not a prescribed height.
        if (tileType == TerrainType::Ocean) {
            if (const float z = elevation(pos); z < bathymetry::low || z > bathymetry::high ||
                                                std::abs(0.01f * sampleHeight(pos) - z) > 0.00501f) {
                fail("Elevation differs from expected terrain");
            }
        } else if (sampleHeight(pos) != h) {
            fail("Elevation differs from expected terrain");
        }
        for (float angle : {0.76f, 1.5707963f}) {
            View view({.yaw = 0.45f, .pitch = angle, .zoom = 1.0f}, 1200, 800);
            if (const auto [ndcX, ndcY] = view.project(pos, 0.01f * std::max(h, waterLevel));
                pickSurface(view, ndcX, ndcY) != tileId) {
                fail("Selection at tile center missed");
            }
        }
    }
    std::cout << mesh.vertices.size() * sizeof(Vertex) + mesh.indices.size() * sizeof(Index) << " bytes, ";
    Camera base;
    base.developmentAngle();
    if (mesh.chunks.size() != divisions * divisions ||
        std::abs(std::tan(base.pitch) - 67.0f / 52.0f) > 0.0001f) {
        fail("Unexpected camera angle or chunk count");
    }
    for (float pitch : {0.18f, 0.76f, 1.5707963f}) {
        for (float zoom : {0.45f, 1.0f, 4.0f}) {
            for (int i = 0; i < 32; ++i) {
                Camera cam{.yaw = i * 0.2f, .pitch = pitch, .zoom = zoom};
                cam.focus = {.x = static_cast<float>(i % 15 - 7), .y = static_cast<float>(i % 9 - 4)};
                View v(cam, 1280, 720);
                for (auto chunk : mesh.chunks) {
                    if (chunk.first + chunk.count > mesh.indices.size()) {
                        fail("Chunk escapes the index stream");
                    }
                    if (chunkVisible(chunk, v)) {
                        continue;
                    }
                    ++culled;
                    for (int j = 0; j <= 10; j++) {
                        for (int k = 0; k <= 10; k++) {
                            const auto [projectedX, projectedY] =
                                v.project({.x = std::lerp(chunk.low.x, chunk.high.x, j * 0.1f),
                                           .y = std::lerp(chunk.low.y, chunk.high.y, k * 0.1f)});
                            if (std::abs(projectedX) <= 1 && std::abs(projectedY) <= 1) {
                                fail("Coarse culling rejected a visible point");
                            }
                        }
                    }
                }
                for (const auto [tileId, unusedType] : cells) {
                    const auto [centerX, centerY] = center(tileId);
                    if (!tileId.valid()) {
                        fail("Tile outside axial map");
                    }
                    for (float offset : {-0.79f, 0.0f, 0.79f}) {
                        float x = centerX + offset - cam.focus.x;
                        if (const float y = centerY - cam.focus.y;
                            v.pick(v.scaleX * (v.cosYaw * x - v.sinYaw * y),
                                   -v.scaleY * v.sinPitch * (v.sinYaw * x + v.cosYaw * y)) != tileId) {
                            fail("Projection failed to round-trip");
                        }
                        ++hits;
                    }
                }
            }
        }
    }
    if (!culled) {
        fail("Culling did not reject any chunk");
    }
    std::cout << culled << " chunks culled, " << hits << " projection and picking checks passed\n";
}
} // namespace ge::test

int main() {
    return ge::test::run(ge::test::testMap);
}
