#include "Application/Controls.hpp"
#include "Tests/Check.hpp"
#include <cstddef>
#include <array>
#include <cmath>

namespace ge::test {
static void testControls() {
    app::Controls input;
    require(!input.key('?'), "Unknown key accepted");
    require(input.key('B') && input.camera.inspectBed, "Cannot inspect seabed");
    require(input.key('G') && input.camera.grid, "Cannot show grid");
    input.camera.selected = {.q = 2, .r = -3};
    input.preset(6);
    require(input.camera.inspectBed && input.camera.grid && input.camera.selected == Cell{.q = 2, .r = -3},
            "Preset lost current view options");
    require(input.camera.focus.x == coastCamera(6).focus.x && input.camera.zoom == coastCamera(6).zoom,
            "Preset did not move the camera");
    require(input.key(' ') && !input.animate && input.key(' ') && input.animate, "Pause toggle failed");
    require(input.key('V') && input.syncInterval == 2 && input.key('V') && input.syncInterval == 1,
            "VSync interval toggle failed");
    input.zoomBy(200);
    require(input.camera.zoom == 8.0f, "Upper zoom bound failed");
    input.zoomBy(-200);
    require(input.camera.zoom == 0.45f, "Lower zoom bound failed");
    input.rotate(500, 500);
    require(input.camera.pitch == 0.18f, "Singular camera pitch");
    require(input.key('C') && input.camera.pitch == Camera{}.pitch, "Default angle reset failed");
    const auto [focusX, focusY] = input.camera.focus;
    input.pan(100, 50, 0, 0);
    require(input.camera.focus.x == focusX && input.camera.focus.y == focusY, "Pan with empty viewport");
    input.pan(5000, 3500, 100, 100);
    require(std::abs(input.camera.focus.x) <= root3 * mapRadius &&
                std::abs(input.camera.focus.y) <= 1.5f * mapRadius,
            "Pan exceeded map limits");
    require(input.key('R') && !input.camera.inspectBed && !input.camera.selected.valid() &&
                input.camera.grid && input.camera.zoom == 1,
            "Camera reset incomplete");
}

static void testWaterSettings() {
    app::Controls input;
    const auto& camera = input.camera;
    constexpr std::array fields{&Camera::surfGain,
                                &Camera::sunGain,
                                &Camera::density,
                                &Camera::distortion,
                                &Camera::normalGain};
    constexpr std::string_view keys = "1234567890";
    for (std::size_t i = 0; i < fields.size(); i++) {
        const auto field = fields[i];
        const float minimum = field == &Camera::density ? 0.2f : 0.0f;
        for (int step = 0; step < 40; ++step) {
            require(input.key(keys[i * 2]), "Missing decrease key");
        }
        require(camera.*field == minimum, "Wrong minimum");
        for (int step = 0; step < 40; ++step) {
            require(input.key(keys[i * 2 + 1]), "Missing increase key");
        }
        require(camera.*field == 2.0f, "Wrong maximum");
        require(input.key('R') && camera.*field == 1.0f, "Water reset failed");
    }
}
} // namespace ge::test

int main() {
    return ge::test::run([] {
        ge::test::testControls();
        ge::test::testWaterSettings();
    });
}
