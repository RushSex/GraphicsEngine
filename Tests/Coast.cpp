#include "Tests/Check.hpp"
#include "Graphics/Mesh.hpp"
#include "Camera/Picking.hpp"
#include "Graphics/Coast/Surface.hpp"
#include <iostream>
#include <utility>

namespace ge::test {
static void testCoast() {
    const Ground& mesh = groundMesh();
    const auto& atlas = coast::atlas();
    if (atlas.lighting.size() + groundCount != mesh.vertices.size()) {
        fail("Invalid lighting count");
    }
    unsigned trees = 0;
    unsigned stones = 0;
    unsigned submerged = 0;
    for (const auto& [blockLow, blockHigh, blockFirst, blockCount] : mesh.chunks) {
        if (blockCount < gridSize || blockCount % 3 != 0) {
            fail("Invalid chunk triangle count");
        }
        for (unsigned n = 0; n < blockCount; n++) {
            const auto index = mesh.indices[blockFirst + n];
            const bool gridVertex = index < groundCount;
            if (const bool gridTriangle = n < gridSize; gridTriangle != gridVertex) {
                fail("Grid triangle mixed with decorations");
            }
            const auto [vertexX, vertexY, vertexZ, vertexTint] = mesh.vertices[index];
            if (!std::isfinite(vertexX + vertexY + vertexZ) || vertexZ > 2.4f ||
                vertexZ < bathymetry::rockBase) {
                fail("Nonfinite vertex or height out of range");
            }
            if (vertexX < blockLow.x - 0.9f || vertexX > blockHigh.x + 0.9f || vertexY < blockLow.y - 0.9f ||
                vertexY > blockHigh.y + 0.9f) {
                fail("Decoration exceeds chunk margin");
            }
            if (vertexTint.material == std::to_underlying(coast::Material::leaf)) {
                trees++;
            }
            if (vertexTint.material == std::to_underlying(coast::Material::stone)) {
                stones++;
                if (vertexZ < seaZ) {
                    submerged++;
                }
            }
        }
    }
    if (!trees || !stones || !submerged) {
        fail("Missing trees, rocks or underwater rocks");
    }
    unsigned shadows = 0;
    unsigned beach = 0;
    for (const auto [pixelR, pixelG, pixelB, pixelMaterial] : atlas.pixels) {
        shadows += pixelMaterial > 64;
        beach += pixelR > 185 && pixelG > 149 && pixelB < 191;
    }
    if (shadows < 10000 || beach < 10000) {
        fail("Missing shadows or sand");
    }
    // The logical tile centre must remain on the right side of the waterline.
    for (const auto [tileId, tileType] : terrain()) {
        const auto [centerX, centerY] = center(tileId);
        const bool isLandTile = tileType == TerrainType::OpenLand;
        if (const bool aboveWater = Ground::bedAt(centerX, centerY) > seaZ; aboveWater != isLandTile) {
            fail("Tile center on the wrong side of shoreline");
        }
    }
    std::cout << mesh.vertices.size() << " vertices, " << mesh.indices.size() / 3 << " triangles, " << shadows
              << " shaded texels, " << beach << " sand texels\n";
}
} // namespace ge::test

int main() {
    return ge::test::run(ge::test::testCoast);
}
