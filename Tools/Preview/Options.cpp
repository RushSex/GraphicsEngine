#include "Tools/Preview/Options.hpp"
#include <charconv>
#include <cmath>
#include <numbers>
#include <system_error>

namespace ge::preview {
namespace {
template <class T> [[nodiscard]] bool parseNumber(std::string_view text, T& result) {
    if (text.empty()) {
        return false;
    }
    const auto* end = text.data() + text.size();
    const auto [next, error] = std::from_chars(text.data(), end, result);
    return error == std::errc{} && next == end && std::isfinite(result);
}
} // namespace

std::expected<Options, std::string> parseOptions(const std::span<const std::string_view> arguments) {
    if ((arguments.size() > 4 && arguments.size() < 9) || arguments.size() > 10) {
        return std::unexpected(
            "Usage: GraphicsPreview [preset [frames [width [start [x y yaw pitch zoom [turn]]]]]]");
    }
    Options result;
    int preset = 1;
    if (!arguments.empty() &&
        (!parseNumber(arguments[0], preset) || preset == 0 || preset < -6 || preset > 6)) {
        return std::unexpected("Preset must be 1..6 or -1..-6 for seabed inspection");
    }
    result.camera = coastCamera(std::abs(preset));
    result.camera.inspectBed = preset < 0;
    if (arguments.size() > 1 && (!parseNumber(arguments[1], result.frames) || result.frames < 1)) {
        return std::unexpected("Frame count must be a positive integer");
    }
    if (arguments.size() > 2 &&
        (!parseNumber(arguments[2], result.width) || result.width < 160 || result.width > 3840)) {
        return std::unexpected("Width must be an integer from 160 to 3840");
    }
    if (arguments.size() > 3 && (!parseNumber(arguments[3], result.start) || std::abs(result.start) > 1e6f)) {
        return std::unexpected("Start time must be finite and within 1000000 seconds of zero");
    }
    if (arguments.size() >= 9) {
        auto& camera = result.camera;
        if (!parseNumber(arguments[4], camera.focus.x) || !parseNumber(arguments[5], camera.focus.y) ||
            !parseNumber(arguments[6], camera.yaw) || !parseNumber(arguments[7], camera.pitch) ||
            !parseNumber(arguments[8], camera.zoom)) {
            return std::unexpected("All five camera parameters must be finite numbers");
        }
        // Keep screen-space coordinates representable and the inverse projection nonsingular.
        if (std::abs(camera.focus.x) > 1000 || std::abs(camera.focus.y) > 1000 || camera.pitch < 0.18f ||
            camera.pitch > std::numbers::pi_v<float> / 2 || camera.zoom < 0.45f || camera.zoom > 8.0f) {
            return std::unexpected("Camera outside range: focus +/-1000, pitch 0.18..pi/2, zoom 0.45..8");
        }
    }
    if (arguments.size() == 10 &&
        (!parseNumber(arguments[9], result.turn) || !std::isfinite(result.camera.yaw + result.turn))) {
        return std::unexpected("Invalid turn angle");
    }
    return result;
}
} // namespace ge::preview
