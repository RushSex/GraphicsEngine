#pragma once
#include "Camera/View.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace ge::app {
// Platform-independent actions. Presets move the camera and keep the player's
// selection, grid, water settings and seabed inspection mode.
class Controls {
    struct Adjustment {
        char decrease;
        char increase;
        float Camera::* setting;
        float minimum = 0;
    };

    static constexpr std::array adjustments{
        Adjustment{.decrease = '1', .increase = '2', .setting = &Camera::surfGain, .minimum = 0},
        Adjustment{.decrease = '3', .increase = '4', .setting = &Camera::sunGain, .minimum = 0},
        Adjustment{.decrease = '5', .increase = '6', .setting = &Camera::density, .minimum = 0.2f},
        Adjustment{.decrease = '7', .increase = '8', .setting = &Camera::distortion, .minimum = 0},
        Adjustment{.decrease = '9', .increase = '0', .setting = &Camera::normalGain, .minimum = 0}};

  public:
    Camera camera = coastCamera();
    bool animate = true;
    unsigned syncInterval = 1;

    void preset(const int number) {
        const auto shot = coastCamera(number);
        camera.focus = shot.focus;
        camera.yaw = shot.yaw;
        camera.pitch = shot.pitch;
        camera.zoom = shot.zoom;
    }

    [[nodiscard]] bool key(const char character) {
        switch (character) {
        case 'R':
            camera = Camera{};
            return true;
        case 'B':
            camera.inspectBed = !camera.inspectBed;
            return true;
        case ' ':
            animate = !animate;
            return true;
        case 'C':
            camera.developmentAngle();
            return true;
        case 'G':
            camera.grid = !camera.grid;
            return true;
        case 'V':
            syncInterval = syncInterval == 1 ? 2 : 1;
            return true;
        default:
            break;
        }
        for (const auto& [keyDecrease, keyIncrease, keySetting, keyMinimum] : adjustments) {
            if (character != keyDecrease && character != keyIncrease) {
                continue;
            }
            float& value = camera.*keySetting;
            const float delta = character == keyIncrease ? 0.1f : -0.1f;
            value = std::clamp(value + delta, keyMinimum, 2.0f);
            return true;
        }
        return false;
    }

    void zoomBy(const float wheelSteps) {
        camera.zoom = std::clamp(camera.zoom * std::pow(1.12f, wheelSteps), 0.45f, 8.0f);
    }

    void rotate(const float dx, const float dy) {
        camera.yaw += dx * 0.008f;
        // Remain just below pi/2 so the cosine is non-negative during culling.
        constexpr float maxPitch = 1.5707963f;
        camera.pitch = std::clamp(camera.pitch - dy * 0.006f, 0.18f, maxPitch);
    }

    void pan(const float dx, const float dy, const int width, const int height) {
        if (width <= 0 || height <= 0) {
            return;
        }
        const View view(camera, width, height);
        const auto [panX, panY] = view.offset(-2.0f * dx / width, 2.0f * dy / height);
        camera.focus.x = std::clamp(camera.focus.x + panX, -root3 * mapRadius, root3 * mapRadius);
        camera.focus.y = std::clamp(camera.focus.y + panY, -1.5f * mapRadius, 1.5f * mapRadius);
    }
};
} // namespace ge::app
