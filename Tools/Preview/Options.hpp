#pragma once
#include "Camera/Camera.hpp"
#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace ge::preview {
struct Options {
    Camera camera = coastCamera();
    int frames = 1;
    int width = 1280;
    float start = 0;
    float turn = 0;

    [[nodiscard]] int height() const noexcept {
        return width * 9 / 16;
    }
};

[[nodiscard]] std::expected<Options, std::string> parseOptions(std::span<const std::string_view> arguments);
} // namespace ge::preview
