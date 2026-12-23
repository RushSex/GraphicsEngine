#include "Graphics/DirectX12/RendererImpl.hpp"

namespace ge::dx12 {
void Renderer::Impl::createFrames() {
    for (auto& frame : frames) {
        checkResult("CreateCommandAllocator",
                    device->CreateCommandAllocator(direct, IID_PPV_ARGS(&frame.commands)));
        checkResult("CreateCommandList",
                    device->CreateCommandList(0,
                                              direct,
                                              frame.commands.Get(),
                                              nullptr,
                                              IID_PPV_ARGS(&frame.recorder)));
        checkResult("Close initial list", frame.recorder->Close());
    }
}

void Renderer::Impl::submit() const {
    checkResult("Close", list->Close());
    ID3D12CommandList* batch[] = {list};
    queue->ExecuteCommandLists(1, batch);
}

UINT64 Renderer::Impl::signal() {
    checkResult("Signal", queue->Signal(fence.Get(), ++serial));
    return serial;
}

void Renderer::Impl::waitUntil(const UINT64 value) const {
    UINT64 done = fence->GetCompletedValue();
    if (done < value) {
        checkResult("SetEventOnCompletion", fence->SetEventOnCompletion(value, completion.value));
        if (WaitForSingleObject(completion.value, INFINITE) != WAIT_OBJECT_0) {
            throw std::runtime_error("Wait for GPU fence failed");
        }
        done = fence->GetCompletedValue();
    }
    if (done == UINT64_MAX) {
        checkResult("GPU removed", device->GetDeviceRemovedReason());
    }
}

void Renderer::Impl::waitForGpu() {
    waitUntil(signal());
}

void Renderer::Impl::beginFrame(const UINT i) {
    const auto& [frameCommands, frameRecorder, frameDone] = frames[i];
    waitUntil(frameDone);
    checkResult("Reset allocator", frameCommands->Reset());
    list = frameRecorder.Get();
    checkResult("Reset commands", list->Reset(frameCommands.Get(), pipeline.Get()));
}

void Renderer::Impl::transition(ID3D12Resource* resource,
                                const D3D12_RESOURCE_STATES from,
                                const D3D12_RESOURCE_STATES to) const {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = {.pResource = resource,
                    .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                    .StateBefore = from,
                    .StateAfter = to};
    list->ResourceBarrier(1, &b);
}
} // namespace ge::dx12
