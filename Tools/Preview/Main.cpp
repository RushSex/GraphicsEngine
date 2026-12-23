#include "Tools/Preview/Options.hpp"
#include "Tools/Preview/ReferenceRenderer.hpp"
#include <cstdio>
#include <iostream>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
void renderSequence(const ge::preview::Options& options) {
    ge::preview::ReferenceRenderer renderer(options.width, options.height(), options.camera);
    constexpr float framesPerSecond = 30.0f;
    for (int frame = 0; frame < options.frames; ++frame) {
        if (frame > 0 && options.turn != 0) {
            auto shot = options.camera;
            shot.yaw += options.turn * ge::waves::rampWater(0.0f,
                                                              static_cast<float>(options.frames - 1),
                                                              static_cast<float>(frame));
            renderer.move(shot);
        }
        renderer.draw(options.start + frame / framesPerSecond);
    }
    if (std::fflush(stdout) != 0) {
        throw std::runtime_error("Failed to flush RGB stream");
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        std::vector<std::string_view> arguments(argv + 1, argv + argc);
        auto options = ge::preview::parseOptions(arguments);
        if (!options) {
            std::cerr << options.error() << '\n';
            return 2;
        }
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) == -1) {
            throw std::runtime_error("Cannot switch stdout to binary mode");
        }
#endif
        renderSequence(*options);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
