#include "Application/Benchmark.hpp"
#include "Application/Window.hpp"
#include "Graphics/DirectX12/Diagnostics.hpp"
#include "Tests/DirectX12.hpp"
#include <exception>
#include <fstream>

int WINAPI WinMain(const HINSTANCE instance, HINSTANCE, LPSTR, const int nShowCmd) {
    const bool test = GetEnvironmentVariableW(L"GE_DX12_TEST", nullptr, 0) > 0;
    const bool benchmark = GetEnvironmentVariableW(L"GE_BENCHMARK", nullptr, 0) > 0;
    try {
        {
            ge::app::Window window;
            auto& renderer = window.open(instance);
            if (test) {
                ge::dx12::testDirectX12(renderer);
            } else if (benchmark) {
                ge::dx12::benchmarkGpu(renderer);
            } else {
                return window.run(nShowCmd);
            }
        }
        // Include any errors reported while retiring the final frame.
        return ge::dx12::diagnostics::failed.load() ? 4 : 0;
    } catch (const std::exception& error) {
        if (test || benchmark) {
            std::ofstream(test ? "dx12-error.txt" : "benchmark-error.txt") << error.what() << '\n';
        } else {
            MessageBoxA(nullptr, error.what(), "Graphics Engine", MB_ICONERROR);
        }
        return 3;
    }
}
