#include "Camera/Picking.hpp"
#include "Tools/Preview/ReferenceRenderer.hpp"
#include <chrono>
#include <cstdio>
using Clock = std::chrono::steady_clock;

int main() {
    using namespace ge;
    auto t = Clock::now();
    auto lap = [&]() {
        auto n = Clock::now();
        double ms = std::chrono::duration<double, std::milli>(n - t).count();
        t = n;
        return ms;
    };
    const auto& g = groundMesh();
    auto ground = lap();
    const auto& a = coast::atlas();
    auto bake = lap();
    auto cam = coastCamera(1);
    preview::ReferenceRenderer renderer(1280, 720, cam);
    auto prepare = lap();
    renderer.draw(0.1f);
    renderer.draw(0.2f);
    lap();
    for (int i = 0; i < 24; i++) {
        renderer.draw(i / 30.0f);
    }
    auto draw = lap() / 24;
    for (int i = 0; i < 8; i++) {
        cam.yaw += 0.012f;
        renderer.move(cam);
        renderer.draw(i / 30.0f);
    }
    auto orbit = lap() / 8;
    unsigned checksum = 0;
    for (int i = 0; i < 4000; i++) {
        auto shot = coastCamera(1 + i % 6);
        shot.inspectBed = i % 4 == 0;
        shot.pitch = 0.18f + float(i % 90) * 0.014f;
        shot.yaw += i * 0.15f;
        View v(shot, 1280, 720);
        v.seconds = i * 0.01f;
        auto id = pickSurface(v, (i % 31 - 15) * 0.065f, (i % 43 - 21) * 0.045f);
        checksum = checksum * 31 + unsigned(id.r * 100 + id.q);
    }
    auto pick = lap();
    std::fprintf(stderr,
                 "%0.3f %0.3f %0.3f %0.3f %0.3f %0.3f %u %zu %zu\n",
                 ground,
                 bake,
                 prepare,
                 draw,
                 orbit,
                 pick,
                 checksum,
                 g.vertices.size(),
                 a.pixels.size());
}
