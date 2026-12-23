#pragma once
#include "Camera/Camera.hpp"
#include "World/Terrain.hpp"
#include <cstddef>
#include <type_traits>

namespace ge {
// Six 16-byte constant registers, in exactly the order used by Hex.hlsl.
// Change the ABI checks and the shader together if the layout changes.
struct alignas(16) View {
    float cosYaw, sinYaw, sinPitch, cosPitch;
    float scaleX, scaleY, grid, radius;
    float selectedQ, selectedR, depthScale, waterPass;
    float focusX, focusY, meshResolution = resolution, meshHalfSpan = halfSpan;
    float seconds = 0, surfGain = 1, sunGain = 1, density = 1;
    float distortion = 1, normalGain = 1, inspectBed = 0, reserved = 0;

    View(const Camera& camera, const int width, const int height)
        : cosYaw(std::cos(camera.yaw)), sinYaw(std::sin(camera.yaw)), sinPitch(std::sin(camera.pitch)),
          cosPitch(std::cos(camera.pitch)), grid(camera.grid ? 1.0f : 0.0f), radius(mapRadius),
          selectedQ(static_cast<float>(camera.selected.q)), selectedR(static_cast<float>(camera.selected.r)),
          depthScale(0.4f / (5 * mapRadius + 6)), waterPass(0), focusX(camera.focus.x),
          focusY(camera.focus.y) {
        inspectBed = camera.inspectBed ? 1.0f : 0.0f;
        surfGain = camera.surfGain;
        sunGain = camera.sunGain;
        density = camera.density;
        distortion = camera.distortion;
        normalGain = camera.normalGain;
        constexpr float diameter = mapRadius * 2 * root3 + 3;
        const float scale =
            camera.zoom * std::min(width / diameter, height / (diameter * sinPitch + 2 * cosPitch));
        scaleX = 2 * scale / width;
        scaleY = 2 * scale / height;
    }

    [[nodiscard]] Point project(const Point world, const float height = 0) const {
        const float x = world.x - focusX;
        const float y = world.y - focusY;
        return {.x = scaleX * (cosYaw * x - sinYaw * y),
                .y = scaleY * (cosPitch * height - sinPitch * (sinYaw * x + cosYaw * y))};
    }

    [[nodiscard]] Point offset(const float dx, const float dy) const {
        const float x = dx / scaleX;
        const float d = -dy / (sinPitch * scaleY);
        return {.x = cosYaw * x + sinYaw * d, .y = -sinYaw * x + cosYaw * d};
    }

    [[nodiscard]] Cell pick(const float ndcX, const float ndcY) const {
        const auto [offsetX, offsetY] = offset(ndcX, ndcY);
        return locate({.x = offsetX + focusX, .y = offsetY + focusY});
    }
};

static_assert(std::is_standard_layout_v<View> && std::is_trivially_copyable_v<View>);
static_assert(sizeof(View) == 96);
static_assert(offsetof(View, scaleX) == 16);
static_assert(offsetof(View, selectedQ) == 32);
static_assert(offsetof(View, focusX) == 48);
static_assert(offsetof(View, seconds) == 64);
static_assert(offsetof(View, distortion) == 80);
} // namespace ge
