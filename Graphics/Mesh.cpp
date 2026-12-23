#include "Graphics/Mesh.hpp"
#include "Graphics/Coast/Dressing.hpp"

namespace ge {
Ground buildGround() {
    Ground mesh;
    const auto& heights = heightField();
    static_assert(resolution % divisions == 0);
    // Capacity estimates only. Smaller or denser future maps may grow these.
    mesh.vertices.reserve(groundCount * 6);
    mesh.indices.reserve(groundCount * 32);
    mesh.chunks.reserve(divisions * divisions);
    for (int y = 0; y <= resolution; y++) {
        for (int x = 0; x <= resolution; x++) {
            const auto [worldX, worldY] = HeightField::xy(x, y);
            mesh.vertices.push_back(
                {.x = worldX, .y = worldY, .z = heights.samples[y * stride + x], .tint = {}});
        }
    }
    for (int row = 0; row < resolution; row += steps) {
        for (int col = 0; col < resolution; col += steps) {
            const auto first = static_cast<unsigned>(mesh.indices.size());
            const auto lo = mesh.vertices[row * stride + col].point();
            const auto hi = mesh.vertices[(row + steps) * stride + col + steps].point();
            for (int y = row; y < row + steps; y++) {
                for (int x = col; x < col + steps; x++) {
                    Index a = static_cast<Index>(y * stride + x);
                    Index b = a + 1;
                    Index c = b + stride;
                    Index d = a + stride;
                    mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
                }
            }
            coast::populate(mesh, lo);
            mesh.chunks.push_back({.low = lo,
                                   .high = hi,
                                   .first = first,
                                   .count = static_cast<unsigned>(mesh.indices.size()) - first});
        }
    }
    return mesh;
}

// The CPU reference renderer and tests need all geometry throughout execution.
const Ground& groundMesh() {
    static const Ground ground = buildGround();
    return ground;
}
} // namespace ge
