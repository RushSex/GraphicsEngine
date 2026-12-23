#include "Tests/Check.hpp"
#include "Graphics/Mesh.hpp"
#include "Camera/Picking.hpp"
#include "Tools/Preview/Sampling.hpp"
#include <iostream>

namespace ge::test {
static void testWater() {
    const auto large = ripple::make(0);
    const auto small = ripple::make(1);
    using namespace waves;
    for (int k = 0; k < 20000; k++) {
        const float x = k % 117 * 0.15f;
        const float y = k % 53 * 0.21f;
        const float time = k * 0.017f;
        const auto [normalX, normalY] = preview::sampleNormal(large, x, y);
        const auto [wrappedX, wrappedY] = preview::sampleNormal(large, x + 1, y - 1);
        const auto [detailX, detailY] = preview::sampleNormal(small, x, y);
        if (std::abs(normalX - wrappedX) + std::abs(normalY - wrappedY) > 0.001f ||
            normalX * normalX + normalY * normalY > 1.02f) {
            fail("Normal map seam or invalid normal");
        }
        if (k == 0 && normalX == detailX && normalY == detailY) {
            fail("Normal layers unexpectedly equal");
        }
        const float depth = k % 71 * 0.01f;
        const float d = swell(x, y, time, depth);
        if (std::abs(d) > 0.037f || depth + d < -0.01601f || std::abs(swell(x, y, time, 0)) > 0.01601f) {
            fail("Wave exceeded envelope");
        }
        if (swell(x, y, time, -0.19f) != 0) {
            fail("Wave displaced a dry vertex");
        }
        const auto [colorR, colorG, colorB, colorA] =
            shadeSea(x,
                     y,
                     time,
                     localDepth(depth + d, depth),
                     0,
                     0.6f,
                     0.8f,
                     0.04f,
                     1,
                     1,
                     1,
                     normalX * macroWeight(0.04f) + detailX * microWeight(0.04f),
                     normalY * macroWeight(0.04f) + detailY * microWeight(0.04f));
        if (!std::isfinite(colorR + colorG + colorB + colorA) || colorA < 0 || colorA > 1) {
            fail("Nonfinite water shade or invalid opacity");
        }
    }
    const auto clear = shadeSea(1, 2, 0, 0.35f, 0, 0, 1, 0.01f, 0, 0, 0.2f, 0, 0);
    if (const auto dense = shadeSea(1, 2, 0, 0.35f, 0, 0, 1, 0.01f, 0, 0, 2, 0, 0); clear.a >= dense.a) {
        fail("Optical density has no effect");
    }
    float low = 1.0f;
    float high = -1.0f;
    for (int i = 0; i < 200; ++i) {
        auto z = swell(1, 2, i * 0.05f, 0);
        low = std::min(low, z);
        high = std::max(high, z);
    }
    if (low > -0.014f || high < 0.014f || microWeight(0.11f) != 0 || macroWeight(0.2f) != 0) {
        fail("Swash or distance fade outside expected range");
    }
    View v({}, 1200, 800);
    for (const float sec : {0.1f, 1.5f, 4.0f}) {
        v.seconds = sec;
        for (Cell cell :
             {Cell{.q = 0, .r = 0}, Cell{.q = 6, .r = 0}, Cell{.q = -5, .r = 2}, Cell{.q = 1, .r = -7}}) {
            const auto pos = center(cell);
            float bed = 0.01f * sampleHeight(pos);
            const auto [ndcX, ndcY] =
                v.project(pos, std::max(bed, 0.70f + swell(pos.x, pos.y, sec, 0.70f - bed)));
            if (pickSurface(v, ndcX, ndcY) != cell) {
                fail("Animated surface picking failed");
            }
        }
    }
    std::cout << "Water tests passed\n";
}
} // namespace ge::test

int main() {
    return ge::test::run(ge::test::testWater);
}
