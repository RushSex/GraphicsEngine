#pragma once
#include "Graphics/DirectX12/Diagnostics.hpp"
#include <cstddef>

namespace ge::dx12 {
// Maps live strictly inside the lifetime of the owning ComPtr. Unmap also
// runs when an index check or CPU allocation interrupts an upload.
class MappedBuffer final {
    ID3D12Resource& resource;
    void* memory = nullptr;
    D3D12_RANGE written;

  public:
    MappedBuffer(ID3D12Resource& resource, const D3D12_RANGE read, const D3D12_RANGE written)
        : resource(resource), written(written) {
        checkResult("Map", resource.Map(0, &read, &memory));
    }

    ~MappedBuffer() {
        resource.Unmap(0, &written);
    }

    MappedBuffer(const MappedBuffer&) = delete;
    MappedBuffer& operator=(const MappedBuffer&) = delete;

    [[nodiscard]] std::byte* data() const noexcept {
        return static_cast<std::byte*>(memory);
    }
};
} // namespace ge::dx12
