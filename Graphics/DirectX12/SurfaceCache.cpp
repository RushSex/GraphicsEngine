#include "Graphics/DirectX12/RendererImpl.hpp"
#include <utility>

namespace ge::dx12 {
void Renderer::Impl::copyColor(ID3D12Resource* image, ID3D12Resource* destination) const {
    transition(image, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
    transition(destination, sampled, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyResource(destination, image);
    transition(destination, D3D12_RESOURCE_STATE_COPY_DEST, sampled);
    transition(image, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
}

void Renderer::Impl::createDepthCache(const D3D12_HEAP_PROPERTIES& heap, const D3D12_RESOURCE_DESC& desc) {
    if (!allowCache) {
        return;
    }
    const HRESULT hr = device->CreateCommittedResource(&heap,
                                                       D3D12_HEAP_FLAG_NONE,
                                                       &desc,
                                                       D3D12_RESOURCE_STATE_COPY_SOURCE,
                                                       nullptr,
                                                       IID_PPV_ARGS(&savedDepth));
    // A missing optimization should not prevent a high-resolution window
    // from opening. The underlying renderer can draw terrain each frame.
    if (hr == E_OUTOFMEMORY) {
        diagnostics::log("Insufficient memory for depth cache. Redrawing terrain.");
        return;
    }
    checkResult("Create cached depth", hr);
}

void Renderer::Impl::storeOpaqueDepth() const {
    transition(depth.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_COPY_SOURCE);
    transition(savedDepth.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyResource(savedDepth.Get(), depth.Get());
    transition(savedDepth.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE);
    transition(depth.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
}

void Renderer::Impl::restoreOpaque(ID3D12Resource* image) const {
    transition(image, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST);
    transition(scene.Get(), sampled, D3D12_RESOURCE_STATE_COPY_SOURCE);
    transition(depth.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyResource(image, scene.Get());
    list->CopyResource(depth.Get(), savedDepth.Get());
    transition(depth.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    transition(scene.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, sampled);
    transition(image, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET);
}

void Renderer::Impl::drawScene(View view,
                               ID3D12Resource* image,
                               const D3D12_CPU_DESCRIPTOR_HANDLE color,
                               const D3D12_CPU_DESCRIPTOR_HANDLE depthView,
                               const bool redrawTerrain) {
    constexpr float bg[] = {0.065f, 0.12f, 0.18f, 0};
    constexpr float empty[] = {0, 0, 0, 0};
    const auto [passReflection, passTerrain, passWater, passStoreDepth] =
        history.next(view, savedDepth.Get() != nullptr);
    auto drawPass = [&](const Pass pass) {
        if (pass != Pass::Water) {
            list->ClearRenderTargetView(color, pass == Pass::Terrain ? bg : empty, 0, nullptr);
            list->ClearDepthStencilView(depthView, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
        }
        list->OMSetRenderTargets(1, &color, FALSE, &depthView);
        view.waterPass = static_cast<float>(std::to_underlying(pass));
        list->SetGraphicsRoot32BitConstants(0, sizeof(View) / sizeof(UINT), &view, 0);
        draws->visit(view, pass, [&](const DrawRange range) {
            list->DrawIndexedInstanced(range.count, 1, range.first, static_cast<INT>(range.base), 0);
        });
        list->OMSetRenderTargets(0, nullptr, FALSE, nullptr);
    };
    if (passReflection) {
        drawPass(Pass::Reflection);
        copyColor(image, reflection.Get());
    }
    if (passTerrain || redrawTerrain) {
        drawPass(Pass::Terrain);
        if (passWater) {
            copyColor(image, scene.Get());
        }
        if (passStoreDepth) {
            storeOpaqueDepth();
        }
    } else {
        restoreOpaque(image);
    }
    if (passWater) {
        drawPass(Pass::Water);
    }
}
} // namespace ge::dx12
