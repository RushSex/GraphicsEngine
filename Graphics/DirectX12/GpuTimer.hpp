#pragma once
#include "Graphics/DirectX12/MappedBuffer.hpp"
#include <cstring>

namespace ge::dx12 {
// Diagnostics only. The interactive render loop never creates a query heap,
// resolves timestamps or waits for a timing sample.
struct FrameProbe {
    bool redrawTerrain = false;
    double milliseconds = 0;
};

class GpuTimer {
    ComPtr<ID3D12QueryHeap> heap;
    ComPtr<ID3D12Resource> samples;
    UINT64 frequency = 0;
    static constexpr auto type = D3D12_QUERY_TYPE_TIMESTAMP;
    static constexpr SIZE_T byteCount = 2 * sizeof(UINT64);

    void initialize(ID3D12Device* device, ID3D12CommandQueue* queue) {
        checkResult("Timestamp frequency", queue->GetTimestampFrequency(&frequency));
        if (!frequency) {
            throw std::runtime_error("Invalid timestamp frequency");
        }
        D3D12_QUERY_HEAP_DESC query{};
        query.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
        query.Count = 2;
        checkResult("Create timestamp queries", device->CreateQueryHeap(&query, IID_PPV_ARGS(&heap)));
        D3D12_HEAP_PROPERTIES read{};
        read.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = byteCount;
        desc.Height = desc.DepthOrArraySize = desc.MipLevels = 1;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        checkResult("Timestamp readback",
                    device->CreateCommittedResource(&read,
                                                    D3D12_HEAP_FLAG_NONE,
                                                    &desc,
                                                    D3D12_RESOURCE_STATE_COPY_DEST,
                                                    nullptr,
                                                    IID_PPV_ARGS(&samples)));
    }

  public:
    void start(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12GraphicsCommandList* list) {
        if (!samples) {
            initialize(device, queue);
        }
        list->EndQuery(heap.Get(), type, 0);
    }

    void stop(ID3D12GraphicsCommandList* list) const {
        list->EndQuery(heap.Get(), type, 1);
        list->ResolveQueryData(heap.Get(), type, 0, 2, samples.Get(), 0);
    }

    // Called after the fence associated with ResolveQueryData has completed.
    [[nodiscard]] double readMilliseconds() const {
        const MappedBuffer mapping(*samples.Get(), {.Begin = 0, .End = byteCount}, {.Begin = 0, .End = 0});
        UINT64 ticks[2]{};
        std::memcpy(ticks, mapping.data(), byteCount);
        if (ticks[1] < ticks[0]) {
            throw std::runtime_error("Invalid GPU timing data");
        }
        return 1000.0 * static_cast<double>(ticks[1] - ticks[0]) / static_cast<double>(frequency);
    }
};
} // namespace ge::dx12
