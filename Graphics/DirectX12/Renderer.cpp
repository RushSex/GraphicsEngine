#include "Graphics/DirectX12/RendererImpl.hpp"
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace ge::dx12 {
Renderer::Impl::Impl(const HWND window) {
    ComPtr<IDXGIFactory4> factory;
    diagnostics::log("Create device", true);
    createHardwareDevice(factory, device);
    diagnostics::attach(device.Get());
    constexpr D3D12_COMMAND_QUEUE_DESC q{};
    checkResult("CreateCommandQueue", device->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)));
    createFrames();
    checkResult("CreateFence", device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
    DXGI_SWAP_CHAIN_DESC1 d{};
    d.BufferCount = frameCount;
    d.Format = format;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.SampleDesc.Count = 1;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGISwapChain1> chain;
    checkResult("CreateSwapChainForHwnd",
                factory->CreateSwapChainForHwnd(queue.Get(), window, &d, nullptr, nullptr, &chain));
    checkResult("As", chain.As(&swap));
    checkResult("MakeWindowAssociation", factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER));
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heap.NumDescriptors = frameCount;
    checkResult("CreateDescriptorHeap", device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&renderTargets)));
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    heap.NumDescriptors = 1;
    checkResult("CreateDescriptorHeap", device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&depthViews)));
    diagnostics::log("Create pipeline");
    createPipeline();
    diagnostics::log("Upload geometry");
    uploadWorld();
}

Renderer::Impl::~Impl() noexcept {
    try {
        waitForGpu();
    } catch (const std::exception& e) {
        diagnostics::log(e.what());
    }
}

void Renderer::Impl::bindPipeline() const {
    const D3D12_VIEWPORT vp{.TopLeftX = 0,
                            .TopLeftY = 0,
                            .Width = static_cast<float>(width),
                            .Height = static_cast<float>(height),
                            .MinDepth = 0,
                            .MaxDepth = 1};
    const D3D12_RECT rect{.left = 0,
                          .top = 0,
                          .right = static_cast<LONG>(width),
                          .bottom = static_cast<LONG>(height)};
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, &rect);
    list->SetGraphicsRootSignature(root.Get());
    ID3D12DescriptorHeap* heaps[] = {waterHeap.Get()};
    list->SetDescriptorHeaps(1, heaps);
    list->SetGraphicsRootDescriptorTable(1, waterHeap->GetGPUDescriptorHandleForHeapStart());
    list->IASetIndexBuffer(&indices);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->IASetVertexBuffers(0, 1, &vertices);
}

namespace {
// Readback is only used for diagnostics, after the frame fence completes.
struct FrameReadback {
    ComPtr<ID3D12Resource> resource;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
    UINT64 bytes = 0;

    void copyFrom(ID3D12Device& device, ID3D12GraphicsCommandList& list, ID3D12Resource& image) {
        const auto desc = image.GetDesc();
        device.GetCopyableFootprints(&desc, 0, 1, 0, &layout, nullptr, nullptr, &bytes);
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC buffer{};
        buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        buffer.Width = bytes;
        buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = 1;
        buffer.SampleDesc.Count = 1;
        buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        checkResult("Readback",
                    device.CreateCommittedResource(&heap,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &buffer,
                                                   D3D12_RESOURCE_STATE_COPY_DEST,
                                                   nullptr,
                                                   IID_PPV_ARGS(&resource)));
        const D3D12_TEXTURE_COPY_LOCATION dst{.pResource = resource.Get(),
                                              .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
                                              .PlacedFootprint = layout};
        const D3D12_TEXTURE_COPY_LOCATION src{.pResource = &image,
                                              .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
                                              .SubresourceIndex = 0};
        list.CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    }

    void read(Pixels& output) const {
        const auto& footprint = layout.Footprint;
        const auto rowWidth = static_cast<std::size_t>(footprint.Width);
        output.resize(rowWidth * footprint.Height);
        const MappedBuffer mapping(*resource.Get(),
                                   {.Begin = 0, .End = static_cast<SIZE_T>(bytes)},
                                   {.Begin = 0, .End = 0});
        for (std::size_t row = 0; row < footprint.Height; ++row) {
            std::memcpy(output.data() + row * rowWidth,
                        mapping.data() + layout.Offset + row * footprint.RowPitch,
                        rowWidth * sizeof(UINT));
        }
    }
};
} // namespace

void Renderer::Impl::render(const FrameRequest& frame, Pixels* pixels, FrameProbe* probe) {
    if (!frame.width || !frame.height) {
        return;
    }
    resize(frame.width, frame.height);
    View view(frame.camera, width, height);
    view.seconds = frame.seconds;
    const UINT index = swap->GetCurrentBackBufferIndex();
    beginFrame(index);
    if (probe) {
        if (!savedDepth) {
            throw std::runtime_error("Cannot benchmark without a depth cache");
        }
        timer.start(device.Get(), queue.Get(), list);
    }
    auto* image = back[index].Get();
    transition(image, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    bindPipeline();
    drawScene(view,
              image,
              target(index),
              depthViews->GetCPUDescriptorHandleForHeapStart(),
              probe && probe->redrawTerrain);
    FrameReadback readback;
    if (pixels) {
        transition(image, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        readback.copyFrom(*device.Get(), *list, *image);
        transition(image, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
    } else {
        transition(image, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    }
    if (probe) {
        timer.stop(list);
    }
    submit();
    const HRESULT presented = swap->Present(frame.syncInterval, 0);
    frames[index].done = signal();
    if (pixels || probe) {
        waitUntil(frames[index].done);
    }
    checkResult("Present", presented);
    if (probe) {
        probe->milliseconds = timer.readMilliseconds();
    }
    if (pixels) {
        readback.read(*pixels);
    }
    if (diagnostics::failed.load()) {
        throw std::runtime_error("D3D12 validation failed. See dx12.log.");
    }
}

Renderer::Renderer(HWND window) : impl(std::make_unique<Impl>(window)) {}

Renderer::~Renderer() = default;

void Renderer::draw(const FrameRequest& frame) const {
    impl->render(frame);
}

Pixels Renderer::capture(const FrameRequest& frame) const {
    Pixels pixels;
    impl->render(frame, &pixels);
    return pixels;
}

double Renderer::measureMilliseconds(const FrameRequest& frame, const TerrainMode mode) const {
    FrameProbe probe{.redrawTerrain = mode == TerrainMode::redraw};
    impl->render(frame, nullptr, &probe);
    return probe.milliseconds;
}
} // namespace ge::dx12
