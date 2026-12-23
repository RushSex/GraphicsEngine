#pragma once
#include "World/Hex.hpp"
#include <cmath>

namespace ge {
struct Camera {
    float yaw = 0, pitch = std::atan2(67.0f, 52.0f), zoom = 1;
    bool grid = true;
    float distortion = 1, normalGain = 1;
    float surfGain = 1, sunGain = 1, density = 1;
    Cell selected = none;
    Point focus{};
    bool inspectBed = false;

    void developmentAngle() {
        pitch = std::atan2(67.0f, 52.0f);
    }
};

// Named bookmarks are shared between the desktop build and the preview.
[[nodiscard]] inline Camera coastCamera(const int preset = 1) {
    Camera camera;
    camera.grid = false;
    switch (preset) {
    case 2:
        camera.focus = {.x = 2.7f, .y = -3.45f};
        camera.yaw = 0.23f;
        camera.pitch = 0.71f;
        camera.zoom = 3.35f;
        break;
    case 3:
        camera.focus = {.x = 4.52f, .y = -2.91f};
        camera.yaw = 3.6f;
        camera.pitch = 0.49f;
        camera.zoom = 3.6f;
        break;
    case 4:
        camera.focus = {.x = 0, .y = 0};
        camera.yaw = 0.05f;
        camera.zoom = 1.48f;
        break;
    case 5:
        camera.focus = {.x = -6.26f, .y = 5.56f};
        camera.yaw = -0.83f;
        camera.pitch = 0.78f;
        camera.zoom = 4.75f;
        break;
    case 6:
        camera.focus = {.x = -0.35f, .y = 10.32f};
        camera.yaw = 0.065f;
        camera.pitch = 0.71f;
        camera.zoom = 7.65f;
        break;
    default:
        camera.focus = {.x = -4.95f, .y = 3.35f};
        camera.yaw = 0.075f;
        camera.zoom = 4;
        break;
    }
    return camera;
}
} // namespace ge
