#include "Graphics/DrawPlan.hpp"
#include "Graphics/FramePlan.hpp"
#include <cstddef>
#include <iostream>

#include "Graphics/Mesh.hpp"
#include "Tests/Check.hpp"
#include "Tests/OldCulling.hpp"

namespace ge::test {
static void testHistory() {
    FrameHistory history;
    Camera camera = coastCamera();
    auto expect = [&](const FramePlan expected) {
        const auto [actualReflection, actualTerrain, actualWater, actualStoreDepth] =
            history.next(View(camera, 1280, 720));
        require(actualReflection == expected.reflection && actualTerrain == expected.terrain &&
                    actualWater == expected.water && actualStoreDepth == expected.storeDepth,
                "Unexpected frame plan");
    };
    constexpr FramePlan cold{.reflection = true, .terrain = true, .water = true, .storeDepth = false};
    constexpr FramePlan arm{.reflection = false, .terrain = true, .water = true, .storeDepth = true};
    constexpr FramePlan hit{.reflection = false, .terrain = false, .water = true, .storeDepth = false};
    constexpr FramePlan overlay{.reflection = false, .terrain = true, .water = true, .storeDepth = false};
    constexpr FramePlan underwater{.reflection = false, .terrain = true, .water = false, .storeDepth = false};
    expect(cold);
    camera.yaw += 0.15f;
    expect(cold);
    expect(arm);
    expect(hit);
    camera.surfGain = 0;
    camera.sunGain = 0;
    camera.density = 2;
    camera.distortion = 0;
    camera.normalGain = 2;
    expect(hit);
    View animated(camera, 1280, 720);
    animated.seconds = 500;
    require(!history.next(animated).terrain, "Time invalidated opaque scene");
    camera.selected = {.q = 2, .r = 0};
    expect(overlay);
    expect(arm);
    expect(hit);
    camera.grid = !camera.grid;
    expect(overlay);
    expect(arm);
    expect(hit);
    camera.inspectBed = true;
    expect(underwater);
    expect(underwater);
    camera.inspectBed = false;
    expect(hit);
    camera.inspectBed = true;
    camera.focus.y += 0.002f;
    expect(underwater);
    camera.inspectBed = false;
    expect(cold);
    expect(arm);
    expect(hit);
    camera.pitch -= 0.2f;
    expect(cold);
    camera.zoom *= 1.1f;
    expect(cold);
    expect(arm);
    expect(hit);
    for (int i = 0; i < 4; i++) {
        const auto [fallbackReflection, fallbackTerrain, fallbackWater, fallbackStoreDepth] =
            history.next(View(camera, 1280, 720), false);
        require(!fallbackReflection && fallbackTerrain && fallbackWater && !fallbackStoreDepth,
                "Cache disabled but depth copy requested");
    }
    expect(overlay);
    expect(arm);
    expect(hit);
    history.reset(); // same aspect ratio and pose, different target
    expect(cold);
}

static void testPacking(const Ground& g, const DrawPlan& plan) {
    std::vector<std::uint16_t> indices(g.indices.size());
    // Equal span lengths alone are not sufficient. Both must fit this plan.
    expectThrow<std::invalid_argument>([&] { plan.pack({}, {}); });
    expectThrow<std::invalid_argument>(
        [&] { plan.pack(std::span(g.indices).first(3), std::span(indices).first(3)); });
    expectThrow<std::invalid_argument>([&] { plan.pack(g.indices, std::span(indices).first(3)); });
    auto invalid = g.indices;
    invalid[0] = static_cast<Index>(g.vertices.size());
    expectThrow<std::out_of_range>([&] { plan.pack(invalid, indices); });
    invalid[0] = 65536;
    expectThrow<std::out_of_range>([&] { plan.pack(invalid, indices); });
    plan.pack(g.indices, indices);
    Index position = 0;
    for (const auto& [batchRange, batchBounds, batchGrid] : plan.units()) {
        auto [first, count, base] = batchRange;
        require(first == position && count % 3 == 0 && count > 0 && first + count <= indices.size(),
                "Bad triangle range");
        for (Index i = first; i < first + count; i++) {
            const auto idx = base + indices[i];
            require(idx == g.indices[i] && idx < g.vertices.size(), "Packed index mismatch");
            const bool gridVertex = idx < groundCount;
            require(gridVertex == batchGrid, "Grid/decoration range mismatch");
            const auto& a = g.vertices[idx];
            const auto& [boundX0, boundY0, boundZ0, boundX1, boundY1, boundZ1] = batchBounds;
            require(a.x >= boundX0 && a.x <= boundX1 && a.y >= boundY0 && a.y <= boundY1 && a.z >= boundZ0 &&
                        a.z <= boundZ1,
                    "Insufficient batch bounds");
        }
        position += count;
    }
    require(position == indices.size(), "Unpacked tail");
    std::cout << position << " verified indices, " << plan.units().size() << " batches\n";
}

// Independent point test of rejected batches, including maximum zoom,
// grazing angles and waves. The CPU image regression also checks interiors.
static void checkReject(const Ground& g, const Batch& b, const View& v, const Pass pass) {
    const Index end = b.range.first + b.range.count;
    for (Index i = b.range.first; i < end; i += 29) {
        auto a = g.vertices[g.indices[i]];
        if (pass == Pass::Reflection) {
            if (a.z < seaZ) {
                continue;
            }
            a.z = 2 * seaZ - a.z;
        } else if (pass == Pass::Water) {
            const auto [waveX, waveY, waveZ] = waves::displacement(a.x, a.y, v.seconds, seaZ - a.z);
            a.x += waveX;
            a.y += waveY;
            a.z = seaZ + waveZ;
        }
        const auto [projectedX, projectedY] = v.project(a.point(), a.z);
        require(std::abs(projectedX) > 1 || std::abs(projectedY) > 1 || !locate(a.point()).valid(),
                "Visible vertex in rejected batch");
    }
}

static Index testPass(const Ground& g, const DrawPlan& plan, const View& view, const Pass pass) {
    std::vector<DrawRange> runs;
    plan.visit(view, pass, [&](const DrawRange range) { runs.push_back(range); });
    std::size_t i = 0;
    Index total = 0;
    Index used = 0;
    for (const auto& b : plan.units()) {
        if (pass == Pass::Water && !b.grid) {
            continue;
        }
        if (!b.bounds.visible(view, pass)) {
            checkReject(g, b, view, pass);
            continue;
        }
        require(i < runs.size(), "Missing draw");
        const auto& [runFirst, runCount, runBase] = runs[i];
        require(runFirst + used == b.range.first && runBase == b.range.base, "Draw reordered or wrong base");
        total += b.range.count;
        used += b.range.count;
        require(used <= runCount, "Run truncates batch");
        if (used == runCount) {
            used = 0;
            ++i;
        }
    }
    require(i == runs.size() && used == 0, "Extra draw");
    return total / 3;
}

static void testViews() {
    const Ground& ground = groundMesh();
    const DrawPlan plan(ground);
    testPacking(ground, plan);
    for (int i = 1; i <= 30; i++) {
        Camera camera = coastCamera(1 + (i - 1) % 6);
        if (i > 6) {
            camera.pitch = i % 2 ? 0.18f : 1.5707963f;
            camera.yaw = 0.38f * i;
            camera.zoom = i % 3 ? 8.0f : 0.45f;
            camera.focus = {.x = static_cast<float>(i % 11 - 5) * 3.0f,
                            .y = static_cast<float>(i % 9 - 4) * 3.0f};
        }
        View view(camera, 1280, 720);
        view.seconds = i * 0.37f;
        const Index water = testPass(ground, plan, view, Pass::Water);
        const Index terrain = testPass(ground, plan, view, Pass::Terrain);
        const Index mirror = testPass(ground, plan, view, Pass::Reflection);
        if (i > 6) {
            continue;
        }
        Index oldStable = 0;
        Index oldMirror = 0;
        for (auto& c : ground.chunks) {
            if (chunkVisible(c, view)) {
                oldStable += (c.count + gridSize) / 3;
            }
            if (chunkVisible(c, view, true)) {
                oldMirror += c.count / 3;
            }
        }
        require(water && terrain && water < oldStable, "Unexpected static geometry count");
        std::cout << "F" << i << " static triangles " << oldStable << " -> " << water << ", cold "
                  << oldStable + oldMirror << " -> " << water + terrain + mirror << '\n';
    }
}
} // namespace ge::test

int main() {
    return ge::test::run([] {
        ge::test::testHistory();
        ge::test::testViews();
    });
}
