#include "Application/Benchmark.hpp"
#include <algorithm>
#include <array>
#include <iomanip>
#include <fstream>

namespace ge::dx12 {
// Compare only the opaque cache. The pose, reflection, geometry, optics and
// animated time are identical within each pair. Alternate the draw order.
void benchmarkGpu(Renderer& renderer) {
    constexpr UINT width = 1280;
    constexpr UINT height = 720;
    std::ofstream csv("benchmark-gpu.csv");
    std::ofstream summary("benchmark-gpu.txt");
    csv.exceptions(std::ios::badbit | std::ios::failbit);
    summary.exceptions(std::ios::badbit | std::ios::failbit);
    csv << "preset,pair,redraw_ms,cached_ms\n" << std::fixed << std::setprecision(6);
    summary << "Graphics Engine | DirectX 12 | 1280 x 720 | median of 31 pairs, GPU time\n"
            << "Preset    Redraw (ms)    Cached (ms)\n"
            << std::fixed << std::setprecision(3);
    for (int preset : {1, 4, 6}) {
        constexpr int pairs = 31;
        Camera camera = coastCamera(preset);
        std::array<double, pairs> uncached{};
        std::array<double, pairs> cached{};
        for (int i = -5; i < pairs; ++i) {
            auto time = [&](const bool redraw) {
                const FrameRequest frame{.width = width,
                                         .height = height,
                                         .camera = camera,
                                         .seconds = (i + 5) / 30.0f};
                return renderer.measureMilliseconds(frame,
                                                    redraw ? TerrainMode::redraw : TerrainMode::cached);
            };
            bool first = i % 2 == 0;
            const double a = time(first);
            const double b = time(!first);
            if (i < 0) {
                continue;
            }
            uncached[i] = first ? a : b;
            cached[i] = first ? b : a;
            csv << 'F' << preset << ',' << i + 1 << ',' << uncached[i] << ',' << cached[i] << '\n';
        }
        std::ranges::sort(uncached);
        std::ranges::sort(cached);
        summary << 'F' << preset << std::setw(15) << uncached[pairs / 2] << std::setw(15) << cached[pairs / 2]
                << '\n';
    }
    csv.close();
    summary.close();
}
} // namespace ge::dx12
