#include "Application/Window.hpp"
#include "Camera/Picking.hpp"
#include "World/HeightField.hpp"
#include <windowsx.h>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <system_error>
#include <utility>

namespace ge::app {
namespace {
[[noreturn]] void failWindows(const char* operation) {
    const DWORD code = GetLastError();
    throw std::system_error(static_cast<int>(code), std::system_category(), operation);
}

std::wstring cellDescription(Cell id) {
    if (!id.valid()) {
        return {};
    }
    constexpr std::array names{L"Океан", L"Мелководье", L"Суша"};
    const auto type = std::to_underlying(terrainAt(id));
    auto label = std::format(L" | {} ({}, {})", names[type], id.q, id.r);
    const auto [centerX, centerY] = center(id);
    if (const float depth = seaZ - heightField().bedAt(centerX, centerY); depth > 0) {
        label += std::format(L" | Глубина в центре {:.2f}", depth);
    }
    return label;
}
} // namespace

Window::~Window() {
    renderer.reset();
    if (handle) {
        DestroyWindow(handle);
    }
}

dx12::Renderer& Window::open(const HINSTANCE instance) {
    WNDCLASSW descriptor{};
    descriptor.hInstance = instance;
    descriptor.lpfnWndProc = dispatch;
    descriptor.lpszClassName = L"GraphicsEngineDX12";
    descriptor.style = CS_HREDRAW | CS_VREDRAW;
    descriptor.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&descriptor)) {
        failWindows("RegisterClassW");
    }
    auto window = CreateWindowW(descriptor.lpszClassName,
                                L"Graphics Engine",
                                WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT,
                                CW_USEDEFAULT,
                                1200,
                                800,
                                nullptr,
                                nullptr,
                                instance,
                                this);
    if (callbackError) {
        std::rethrow_exception(callbackError);
    }
    if (!window) {
        failWindows("CreateWindowW");
    }
    renderer = std::make_unique<dx12::Renderer>(window);
    return *renderer;
}

int Window::run(const int showCommand) {
    ShowWindow(handle, showCommand);
    syncTimer();
    updateCaption();
    MSG message{};
    for (;;) {
        const int status = GetMessageW(&message, nullptr, 0, 0);
        if (status == -1) {
            failWindows("GetMessageW");
        }
        if (status == 0) {
            break;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
        if (callbackError) {
            std::rethrow_exception(callbackError);
        }
    }
    if (callbackError) {
        std::rethrow_exception(callbackError);
    }
    return static_cast<int>(message.wParam);
}

LRESULT CALLBACK Window::dispatch(const HWND window,
                                  const UINT message,
                                  const WPARAM key,
                                  const LPARAM data) noexcept {
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(data);
        self = static_cast<Window*>(creation->lpCreateParams);
        SetLastError(ERROR_SUCCESS);
        if (!SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self)) &&
            GetLastError() != ERROR_SUCCESS) {
            return FALSE;
        }
        self->handle = window;
    }
    if (!self) {
        return DefWindowProcW(window, message, key, data);
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        self->handle = nullptr;
        return DefWindowProcW(window, message, key, data);
    }
    try {
        return self->handleMessage(message, key, data);
    } catch (...) {
        // Win32 must not unwind through a C++ exception. Report it on the application stack.
        self->callbackError = std::current_exception();
        PostQuitMessage(3);
        return 0;
    }
}

RECT Window::clientRect() const {
    RECT rect{};
    if (!GetClientRect(handle, &rect)) {
        failWindows("GetClientRect");
    }
    return rect;
}

void Window::redraw() const {
    InvalidateRect(handle, nullptr, FALSE);
}

void Window::syncTimer() {
    KillTimer(handle, animationTimer);
    previousTick = Clock::now();
    if (controls.animate && renderer && !IsIconic(handle)) {
        if (constexpr UINT intervalMs = 33; !SetTimer(handle, animationTimer, intervalMs, nullptr)) {
            failWindows("SetTimer");
        }
    }
}

void Window::updateCaption() const {
    const auto& camera = controls.camera;
    const auto percent = [](const float x) { return std::lround(100 * x); };
    const auto caption = std::format(L"Graphics Engine | VSync x{} | {} [B]{} | {} | Foam {}% Sun {}% "
                                     L"Density {}% | Refraction {}% Normals {}%",
                                     controls.syncInterval,
                                     camera.inspectBed ? L"Дно" : L"Поверхность",
                                     cellDescription(camera.selected),
                                     controls.animate ? L"Waves" : L"Paused",
                                     percent(camera.surfGain),
                                     percent(camera.sunGain),
                                     percent(camera.density),
                                     percent(camera.distortion),
                                     percent(camera.normalGain));
    SetWindowTextW(handle, caption.c_str());
}

void Window::selectCell(const int x, const int y) {
    const auto rect = clientRect();
    if (!rect.right || !rect.bottom) {
        return;
    }
    View view(controls.camera, rect.right, rect.bottom);
    view.seconds = displayedTime;
    controls.camera.selected =
        pickSurface(view, 2.0f * (x + 0.5f) / rect.right - 1.0f, 1.0f - 2.0f * (y + 0.5f) / rect.bottom);
    updateCaption();
    redraw();
}

void Window::drag(const WPARAM buttons, const POINT position) {
    if (GetCapture() != handle) {
        return;
    }
    const float dx = static_cast<float>(position.x - lastMouse.x);
    const float dy = static_cast<float>(position.y - lastMouse.y);
    if (buttons & MK_MBUTTON) {
        const auto rect = clientRect();
        controls.pan(dx, dy, rect.right, rect.bottom);
    } else if (buttons & MK_LBUTTON) {
        controls.rotate(dx, dy);
    }
    lastMouse = position;
    redraw();
}

void Window::onKey(const WPARAM key) {
    if (key == VK_ESCAPE) {
        SendMessageW(handle, WM_CLOSE, 0, 0);
        return;
    }
    if (key >= VK_F1 && key <= VK_F6) {
        controls.preset(static_cast<int>(key - VK_F1) + 1);
    } else {
        if (key > 127 || !controls.key(static_cast<char>(key))) {
            return;
        }
        if (key == VK_SPACE) {
            syncTimer();
        }
    }
    updateCaption();
    redraw();
}

void Window::paint() {
    PAINTSTRUCT paintInfo{};
    BeginPaint(handle, &paintInfo);
    EndPaint(handle, &paintInfo);
    if (!renderer || IsIconic(handle)) {
        return;
    }
    const auto rect = clientRect();
    if (rect.right <= 0 || rect.bottom <= 0) {
        return;
    }
    renderer->draw({.width = static_cast<UINT>(rect.right),
                    .height = static_cast<UINT>(rect.bottom),
                    .camera = controls.camera,
                    .seconds = animationTime,
                    .syncInterval = controls.syncInterval});
    displayedTime = animationTime;
}

LRESULT Window::handleMessage(const UINT message, const WPARAM key, const LPARAM data) {
    switch (message) {
    case WM_SIZE:
        syncTimer();
        redraw();
        return 0;
    case WM_TIMER:
        if (key == animationTimer && controls.animate && !IsIconic(handle)) {
            const auto now = Clock::now();
            animationTime += std::chrono::duration<float>(now - previousTick).count();
            previousTick = now;
            redraw();
        }
        return 0;
    case WM_CLOSE:
        renderer.reset();
        DestroyWindow(handle);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_RBUTTONDOWN:
        selectCell(GET_X_LPARAM(data), GET_Y_LPARAM(data));
        return 0;
    case WM_MBUTTONDOWN:
    case WM_LBUTTONDOWN:
        SetCapture(handle);
        lastMouse = {.x = GET_X_LPARAM(data), .y = GET_Y_LPARAM(data)};
        return 0;
    case WM_MBUTTONUP:
    case WM_LBUTTONUP:
        if (!(key & (MK_LBUTTON | MK_MBUTTON))) {
            ReleaseCapture();
        }
        return 0;
    case WM_MOUSEMOVE:
        drag(key, {.x = GET_X_LPARAM(data), .y = GET_Y_LPARAM(data)});
        return 0;
    case WM_MOUSEWHEEL:
        controls.zoomBy(static_cast<float>(GET_WHEEL_DELTA_WPARAM(key)) / WHEEL_DELTA);
        redraw();
        return 0;
    case WM_KEYDOWN:
        if (!(data & (1LL << 30))) {
            onKey(key);
        }
        return 0;
    case WM_PAINT:
        paint();
        return 0;
    default:
        return DefWindowProcW(handle, message, key, data);
    }
}
} // namespace ge::app
