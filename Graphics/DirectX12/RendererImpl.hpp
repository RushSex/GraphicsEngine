#pragma once
#include "Graphics/DirectX12/Renderer.hpp"
#include "Graphics/DirectX12/Device.hpp"
#include "Graphics/DirectX12/GpuTimer.hpp"
#include "Graphics/DrawPlan.hpp"
#include "Graphics/FramePlan.hpp"
#include <array>
#include <optional>

namespace ge::coast {
struct Atlas;
}

namespace ge::dx12 {

struct Renderer::Impl {
    explicit Impl(HWND window);
    ~Impl() noexcept;
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    static constexpr auto format = DXGI_FORMAT_R8G8B8A8_UNORM;
    static constexpr auto direct = D3D12_COMMAND_LIST_TYPE_DIRECT;
    static constexpr UINT frameCount = 2;

    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> swap;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pipeline;
    ComPtr<ID3D12DescriptorHeap> renderTargets, depthViews;
    std::array<ComPtr<ID3D12Resource>, frameCount> back;
    ComPtr<ID3D12Resource> depth, mesh;
    D3D12_INDEX_BUFFER_VIEW indices{};
    D3D12_VERTEX_BUFFER_VIEW vertices{};
    std::optional<DrawPlan> draws;
    UINT width = 0, height = 0;

    // Each back buffer owns its command allocator and a retirement fence value.
    struct Frame {
        ComPtr<ID3D12CommandAllocator> commands;
        ComPtr<ID3D12GraphicsCommandList> recorder;
        UINT64 done = 0;
    };

    FenceEvent completion;
    ComPtr<ID3D12Fence> fence;
    std::array<Frame, frameCount> frames;
    ID3D12GraphicsCommandList* list = nullptr; // borrowed from the active frame
    UINT64 serial = 0;
    GpuTimer timer;

    // Texture slots must match the declarations at the top of Hex.hlsl.
    enum class Slot : UINT { swell = 0, ripple = 1, scene = 2, albedo = 3, reflection = 4, count = 5 };
    ComPtr<ID3D12DescriptorHeap> waterHeap;
    std::array<ComPtr<ID3D12Resource>, 2> normalMaps;
    ComPtr<ID3D12Resource> scene, albedo, reflection, savedDepth;
    static constexpr auto sampled = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    FrameHistory history;
    const bool allowCache = GetEnvironmentVariableW(L"GE_NO_CACHE", nullptr, 0) == 0;

    void createPipeline();
    void createFrames();
    void submit() const;
    [[nodiscard]] UINT64 signal();
    void waitUntil(UINT64 value) const;
    void waitForGpu();
    void beginFrame(UINT i);
    void transition(ID3D12Resource* resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) const;

    [[nodiscard]] ComPtr<ID3D12Resource> buffer(UINT bytes, D3D12_HEAP_TYPE type) const;
    void texture(ComPtr<ID3D12Resource>& resource,
                 Slot slot,
                 UINT w,
                 UINT h,
                 DXGI_FORMAT fmt,
                 D3D12_RESOURCE_STATES state) const;
    [[nodiscard]] ComPtr<ID3D12Resource> uploadMaterials(const coast::Atlas& atlas);
    void uploadWorld();
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE target(UINT i) const;
    void resize(UINT w, UINT h);

    void createDepthCache(const D3D12_HEAP_PROPERTIES& heap, const D3D12_RESOURCE_DESC& desc);
    void storeOpaqueDepth() const;
    void restoreOpaque(ID3D12Resource* image) const;
    void copyColor(ID3D12Resource* image, ID3D12Resource* destination) const;
    void drawScene(View view,
                   ID3D12Resource* image,
                   D3D12_CPU_DESCRIPTOR_HANDLE color,
                   D3D12_CPU_DESCRIPTOR_HANDLE depthView,
                   bool redrawTerrain);
    void bindPipeline() const;
    void render(const FrameRequest& frame, Pixels* pixels = nullptr, FrameProbe* probe = nullptr);
};
} // namespace ge::dx12
