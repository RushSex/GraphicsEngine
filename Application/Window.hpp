#pragma once
#include "Application/Controls.hpp"
#include "Graphics/DirectX12/Renderer.hpp"
#include <chrono>
#include <exception>
#include <memory>

namespace ge::app {
class Window final {
  public:
    Window() = default;
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    dx12::Renderer& open(HINSTANCE instance);
    int run(int showCommand);

  private:
    using Clock = std::chrono::steady_clock;
    static constexpr UINT_PTR animationTimer = 1;
    HWND handle = nullptr;
    Controls controls;
    std::unique_ptr<dx12::Renderer> renderer;
    std::exception_ptr callbackError;
    POINT lastMouse{};
    Clock::time_point previousTick{};
    float animationTime = 0;
    float displayedTime = 0;

    static LRESULT CALLBACK dispatch(HWND window, UINT message, WPARAM key, LPARAM data) noexcept;
    LRESULT handleMessage(UINT message, WPARAM key, LPARAM data);
    void syncTimer();
    void updateCaption() const;
    void selectCell(int x, int y);
    void drag(WPARAM buttons, POINT position);
    void onKey(WPARAM key);
    void paint();
    void redraw() const;
    [[nodiscard]] RECT clientRect() const;
};
} // namespace ge::app
