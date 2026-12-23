#include "Tests/Check.hpp"
#include "Graphics/Mesh.hpp"
#include "Camera/Picking.hpp"
#include "Graphics/Coast/Colour.hpp"
#include <iostream>
#include <utility>

namespace ge::test {
[[nodiscard]] static float transmission(const float depth) {
    return 1.0f - waves::shadeSea(3, 2, 1, depth, 0, 0, 1, 0.02f, 0, 0, 1, 0, 0).a;
}

static void testOcean() {
    const Ground& g = groundMesh();
    float shallowest = 100;
    float deepest = 0;
    unsigned count = 0;
    unsigned low = 0;
    unsigned raised = 0;
    unsigned hits = 0;
    for (const auto [tileId, tileType] : terrain()) {
        if (tileType != TerrainType::Ocean) {
            continue;
        }
        ++count;
        Point anchor = center(tileId);
        float z = Ground::bedAt(anchor.x, anchor.y);
        float depth = seaZ - z;
        shallowest = std::min(shallowest, depth);
        deepest = std::max(deepest, depth);
        if (depth > 1.3f) {
            ++low;
        }
        if (depth < 0.93f) {
            ++raised;
        }
        if (depth < 0.54f || !std::isfinite(depth)) {
            fail("Invalid ocean depth");
        }
        if (std::abs(elevation(anchor) - bathymetry::basin(anchor.x, anchor.y)) > 0.001f) {
            fail("Ocean center drifted from basin");
        }
        for (float angle : {0.0f, 0.84f, 1.59f, 3.8f}) {
            for (float pitch : {1.5707963f, 1.29f}) {
                Camera cam{.yaw = angle, .pitch = pitch, .zoom = 3.5f};
                cam.focus = anchor;
                cam.inspectBed = true;
                View bed(cam, 1280, 720);
                if (const auto [ndcX, ndcY] = bed.project(anchor, z);
                    pickSurface(bed, ndcX, ndcY) != tileId) {
                    fail("Seabed picking failed");
                }
                cam.inspectBed = false;
                View sea(cam, 1280, 720);
                if (const auto [surfaceX, surfaceY] = sea.project(anchor, seaZ);
                    pickSurface(sea, surfaceX, surfaceY) != tileId) {
                    fail("Surface picking failed");
                }
                hits += 2;
            }
        }
    }
    if (count != 128 || low < 5 || raised < 5 || deepest - shallowest < 0.7f) {
        fail("Missing seafloor relief");
    }
    // The alpha channel is RGBA8 UNORM on the GPU. Do not lose the trench
    // floor or confuse deep pixels with the zero-alpha background.
    for (int k = 0; k <= 2000; k++) {
        float d = k * 0.001f;
        if (const float packed = std::round(255 * waves::packBedDepth(d)) / 255;
            packed <= 0.01f || std::abs(waves::unpackBedDepth(packed) - d) > 0.005f) {
            fail("Quantized depth error or background collision");
        }
        if (const float actual = waves::localDepth(d, d); std::abs(actual - d) > 0.0001f) {
            fail("Depth reconstruction mismatch");
        }
        if (const auto [floorR, floorG, floorB] = waves::inspectFloor(0.48f, 0.64f, 0.69f, -4, 5, d, 1);
            !std::isfinite(floorR + floorG + floorB)) {
            fail("Nonfinite underwater lighting");
        }
    }
    if (!(transmission(0.35f) > transmission(0.7f) && transmission(0.7f) > transmission(1.45f) &&
          transmission(1.45f) > 0)) {
        fail("Transmission must decrease with depth");
    }
    unsigned polyps = 0;
    for (auto a : g.vertices) {
        if (a.tint.material == std::to_underlying(coast::Material::coral)) {
            ++polyps;
            if (a.z >= seaZ - 0.06f) {
                fail("Coral visible above water");
            }
        }
    }
    if (polyps == 0 || g.contacts.empty()) {
        fail("Missing underwater colonies or contact shadows");
    }
    std::cout << count << " ocean cells, " << low << " troughs, " << raised << " highs, " << hits
              << " selections, depth at centres " << shallowest << " to " << deepest << " units\n";
}
} // namespace ge::test

int main() {
    return ge::test::run(ge::test::testOcean);
}
