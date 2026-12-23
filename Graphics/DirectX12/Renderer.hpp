#pragma once
#include "Camera/Camera.hpp"
#include <windows.h>
#include <memory>
#include <vector>

namespace ge::dx12 {
struct FrameRequest {
    UINT width;
    UINT height;
    Camera camera;
    float seconds = 0;
    UINT syncInterval = 0;
};

enum class TerrainMode { cached, redraw };
using Pixels = std::vector<UINT>;

// No DirectX objects escape this facade. Captures and measurements block until
// the submission completes. Normal drawing permits two frames in flight.
class Renderer final {
  public:
    explicit Renderer(HWND window);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void draw(const FrameRequest& frame) const;
    [[nodiscard]] Pixels capture(const FrameRequest& frame) const;
    [[nodiscard]] double measureMilliseconds(const FrameRequest& frame, TerrainMode mode) const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace ge::dx12
