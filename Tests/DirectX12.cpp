#include "Tests/DirectX12.hpp"
#include "Graphics/DirectX12/Diagnostics.hpp"
#include <cstddef>
#include <stdexcept>

namespace ge::dx12 {
void testDirectX12(Renderer& renderer) {
    Camera camera = coastCamera();
    renderer.draw({.width = 800, .height = 600, .camera = camera, .seconds = 0.0f, .syncInterval = 1});
    Camera probe = coastCamera();
    Pixels full;
    Pixels flat;
    Pixels straight;
    Pixels animated;
    full =
        renderer.capture({.width = 768, .height = 432, .camera = probe, .seconds = 1.0f, .syncInterval = 0});
    animated =
        renderer.capture({.width = 768, .height = 432, .camera = probe, .seconds = 2.25f, .syncInterval = 0});
    // Third and later submissions restore both opaque color and depth.
    Pixels cached;
    cached =
        renderer.capture({.width = 768, .height = 432, .camera = probe, .seconds = 1.0f, .syncInterval = 0});
    if (cached != full) {
        throw std::runtime_error("Cached frame differs from cold draw");
    }
    probe.distortion = 0;
    straight =
        renderer.capture({.width = 768, .height = 432, .camera = probe, .seconds = 1.0f, .syncInterval = 0});
    probe.normalGain = 0;
    flat =
        renderer.capture({.width = 768, .height = 432, .camera = probe, .seconds = 1.0f, .syncInterval = 0});
    unsigned bent = 0;
    unsigned lit = 0;
    unsigned motion = 0;
    for (std::size_t j = 0; j < full.size(); j++) {
        if ((full[j] ^ animated[j]) & 0xffffffu) {
            ++motion;
        }
        if ((full[j] ^ straight[j]) & 0xffffffu) {
            ++bent;
        }
        if ((flat[j] ^ straight[j]) & 0xffffffu) {
            ++lit;
        }
    }
    if (motion < 1000) {
        throw std::runtime_error("Water animation changed fewer than 1000 pixels");
    }
    if (bent < 100) {
        throw std::runtime_error("Refraction changed fewer than 100 pixels");
    }
    if (lit < 100) {
        throw std::runtime_error("Normal maps changed fewer than 100 pixels");
    }
    diagnostics::log("Water pixel comparisons passed");
    auto ocean = coastCamera(6);
    full =
        renderer.capture({.width = 768, .height = 432, .camera = ocean, .seconds = 1.0f, .syncInterval = 0});
    ocean.inspectBed = true;
    flat =
        renderer.capture({.width = 768, .height = 432, .camera = ocean, .seconds = 1.0f, .syncInterval = 0});
    animated =
        renderer.capture({.width = 768, .height = 432, .camera = ocean, .seconds = 3.0f, .syncInterval = 0});
    ocean.inspectBed = false;
    straight =
        renderer.capture({.width = 768, .height = 432, .camera = ocean, .seconds = 1.0f, .syncInterval = 0});
    unsigned revealed = 0;
    unsigned underwater = 0;
    for (std::size_t j = 0; j < full.size(); j++) {
        if ((full[j] ^ flat[j]) & 0xffffffu) {
            ++revealed;
        }
        if ((animated[j] ^ flat[j]) & 0xffffffu) {
            ++underwater;
        }
        if (full[j] != straight[j]) {
            throw std::runtime_error("Returning to the surface changed a frozen frame");
        }
    }
    if (revealed < 50000 || underwater < 5000) {
        throw std::runtime_error("Seafloor visibility test failed");
    }
    diagnostics::log("Seafloor inspection and return passed");
    // Stress both in-flight allocators without readbacks between submissions.
    auto scene = coastCamera();
    for (int i = 0; i < 12; i++) {
        renderer.draw(
            {.width = 768, .height = 432, .camera = scene, .seconds = i / 30.0f, .syncInterval = 0});
    }
    auto checkCache = [&](const UINT w, const UINT h) {
        const auto first =
            renderer.capture({.width = w, .height = h, .camera = scene, .seconds = 1.0f, .syncInterval = 0});
        renderer.draw({.width = w, .height = h, .camera = scene, .seconds = 2.0f, .syncInterval = 0});
        const auto restored =
            renderer.capture({.width = w, .height = h, .camera = scene, .seconds = 1.0f, .syncInterval = 0});
        auto away = scene;
        away.yaw += 0.15f;
        renderer.draw({.width = w, .height = h, .camera = away, .seconds = 1.0f, .syncInterval = 0});
        const auto reference =
            renderer.capture({.width = w, .height = h, .camera = scene, .seconds = 1.0f, .syncInterval = 0});
        if (first != reference || restored != reference) {
            throw std::runtime_error("Opaque cache invalidation failed");
        }
        renderer.draw({.width = w, .height = h, .camera = scene, .seconds = 2.0f, .syncInterval = 0});
    };
    scene.grid = true;
    checkCache(768, 432);
    scene.selected = locate(scene.focus);
    checkCache(768, 432);
    scene.focus.x += 0.6f;
    checkCache(768, 432);
    checkCache(960, 540);
    diagnostics::log("Cached color, depth, camera, grid, selection and resize passed");
    camera.developmentAngle();
    camera.selected = {.q = 0, .r = 0};
    camera.zoom = 3;
    for (int i = 0; i < 8; i++) {
        camera.yaw += 0.15f;
        camera.normalGain = i % 2 ? 2.0f : 0.0f;
        camera.distortion = i % 3 ? 2.0f : 0.0f;
        renderer.draw({.width = i % 2 ? 800u : 960u,
                       .height = i % 2 ? 600u : 540u,
                       .camera = camera,
                       .seconds = i * 0.33f,
                       .syncInterval = 1});
    }
}
} // namespace ge::dx12
