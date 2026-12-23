#include "Graphics/DirectX12/RendererImpl.hpp"
#include "Graphics/Coast/Surface.hpp"
#include "Graphics/Mesh.hpp"
#include "Graphics/Water/Normals.hpp"
#include <cstddef>
#include <cstring>
#include <utility>
#include <limits>
#include <stdexcept>

namespace ge::dx12 {
ComPtr<ID3D12Resource> Renderer::Impl::buffer(const UINT bytes, const D3D12_HEAP_TYPE type) const {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = type;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes;
    desc.Height = desc.DepthOrArraySize = desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> result;
    checkResult("CreateCommittedResource",
                device->CreateCommittedResource(&heap,
                                                D3D12_HEAP_FLAG_NONE,
                                                &desc,
                                                type == D3D12_HEAP_TYPE_UPLOAD
                                                    ? D3D12_RESOURCE_STATE_GENERIC_READ
                                                    : D3D12_RESOURCE_STATE_COPY_DEST,
                                                nullptr,
                                                IID_PPV_ARGS(&result)));
    return result;
}

void Renderer::Impl::texture(ComPtr<ID3D12Resource>& resource,
                             const Slot slot,
                             const UINT w,
                             const UINT h,
                             const DXGI_FORMAT fmt,
                             const D3D12_RESOURCE_STATES state) const {
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = desc.DepthOrArraySize = 1;
    desc.Format = fmt;
    desc.SampleDesc.Count = 1;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    resource.Reset();
    checkResult("Water texture",
                device->CreateCommittedResource(&heap,
                                                D3D12_HEAP_FLAG_NONE,
                                                &desc,
                                                state,
                                                nullptr,
                                                IID_PPV_ARGS(&resource)));
    auto handle = waterHeap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += std::to_underlying(slot) *
                  device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device->CreateShaderResourceView(resource.Get(), nullptr, handle);
}

ComPtr<ID3D12Resource> Renderer::Impl::uploadMaterials(const coast::Atlas& atlas) {
    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    desc.NumDescriptors = std::to_underlying(Slot::count);
    checkResult("Water SRVs", device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&waterHeap)));
    constexpr UINT side = ripple::size;
    constexpr UINT bytes = sizeof(ripple::Tile);
    static_assert(side * sizeof(ripple::Pixel) == D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    static_assert(bytes % D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT == 0);
    constexpr UINT pitch = coast::size * sizeof(Tint);
    constexpr UINT atlasBytes = coast::size * pitch;
    static_assert(pitch % D3D12_TEXTURE_DATA_PITCH_ALIGNMENT == 0);
    auto staging = buffer(2 * bytes + atlasBytes, D3D12_HEAP_TYPE_UPLOAD);
    const auto& pixels = atlas.pixels;
    {
        const MappedBuffer mapping(*staging.Get(),
                                   {.Begin = 0, .End = 0},
                                   {.Begin = 0, .End = 2 * bytes + atlasBytes});
        auto* data = mapping.data();
        for (UINT n = 0; n < 2; n++) {
            auto tile = ripple::make(n);
            std::memcpy(data + n * bytes, tile.data(), bytes);
        }
        std::memcpy(data + 2 * bytes, pixels.data(), atlasBytes);
    }
    texture(albedo, Slot::albedo, coast::size, coast::size, format, D3D12_RESOURCE_STATE_COPY_DEST);
    const D3D12_TEXTURE_COPY_LOCATION source{.pResource = staging.Get(),
                                             .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
                                             .PlacedFootprint = {.Offset = 2 * bytes,
                                                                 .Footprint = {.Format = format,
                                                                               .Width = coast::size,
                                                                               .Height = coast::size,
                                                                               .Depth = 1,
                                                                               .RowPitch = pitch}}};
    const D3D12_TEXTURE_COPY_LOCATION dest{.pResource = albedo.Get(),
                                           .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
                                           .SubresourceIndex = 0};
    list->CopyTextureRegion(&dest, 0, 0, 0, &source, nullptr);
    transition(albedo.Get(), D3D12_RESOURCE_STATE_COPY_DEST, sampled);
    for (UINT n = 0; n < 2; n++) {
        constexpr auto fmt = DXGI_FORMAT_R8G8_UNORM;
        texture(normalMaps[n],
                n == 0 ? Slot::swell : Slot::ripple,
                side,
                side,
                fmt,
                D3D12_RESOURCE_STATE_COPY_DEST);
        const D3D12_TEXTURE_COPY_LOCATION src{.pResource = staging.Get(),
                                              .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
                                              .PlacedFootprint = {.Offset = n * bytes,
                                                                  .Footprint = {.Format = fmt,
                                                                                .Width = side,
                                                                                .Height = side,
                                                                                .Depth = 1,
                                                                                .RowPitch = side * 2}}};
        const D3D12_TEXTURE_COPY_LOCATION dst{.pResource = normalMaps[n].Get(),
                                              .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
                                              .SubresourceIndex = 0};
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        transition(dst.pResource, D3D12_RESOURCE_STATE_COPY_DEST, sampled);
    }
    return staging; // retained through the mesh upload fence
}

void Renderer::Impl::uploadWorld() {
    const auto ground = buildGround();
    const coast::Atlas atlas(ground);
    draws.emplace(ground);
    beginFrame(0);
    [[maybe_unused]] auto textures = uploadMaterials(atlas); // retained through the upload fence
    const auto& data = ground.vertices;
    // D3D12 buffer views store sizes in UINT. Validate before narrowing or writing.
    constexpr auto maxBytes = std::numeric_limits<UINT>::max();
    if (data.size() > maxBytes / sizeof(Vertex)) {
        throw std::length_error("Vertex buffer exceeds D3D12 range");
    }
    const auto vertexBytes = static_cast<UINT>(data.size() * sizeof(Vertex));
    if (ground.indices.size() > (maxBytes - vertexBytes) / sizeof(std::uint16_t)) {
        throw std::length_error("Combined mesh buffer exceeds D3D12 range");
    }
    const auto indexBytes = static_cast<UINT>(ground.indices.size() * sizeof(std::uint16_t));
    const auto bytes = vertexBytes + indexBytes;
    const auto staging = buffer(bytes, D3D12_HEAP_TYPE_UPLOAD);
    {
        const MappedBuffer mapping(*staging.Get(), {.Begin = 0, .End = 0}, {.Begin = 0, .End = bytes});
        auto* dst = mapping.data();
        std::memcpy(dst, data.data(), vertexBytes);
        const auto& lighting = atlas.lighting;
        for (std::size_t n = groundCount; n < data.size(); n++) {
            const auto offset = n * sizeof(Vertex) + offsetof(Vertex, tint);
            std::memcpy(dst + offset, &lighting[n - groundCount], sizeof(Tint));
        }
        auto* packed = reinterpret_cast<std::uint16_t*>(dst + vertexBytes);
        draws->pack(ground.indices, {packed, ground.indices.size()});
    }
    mesh = buffer(bytes, D3D12_HEAP_TYPE_DEFAULT);
    list->CopyBufferRegion(mesh.Get(), 0, staging.Get(), 0, bytes);
    transition(mesh.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_GENERIC_READ);
    submit();
    waitForGpu();
    vertices = {.BufferLocation = mesh->GetGPUVirtualAddress(),
                .SizeInBytes = vertexBytes,
                .StrideInBytes = sizeof(Vertex)};
    indices = {.BufferLocation = mesh->GetGPUVirtualAddress() + vertexBytes,
               .SizeInBytes = indexBytes,
               .Format = DXGI_FORMAT_R16_UINT};
}

D3D12_CPU_DESCRIPTOR_HANDLE Renderer::Impl::target(const UINT i) const {
    auto handle = renderTargets->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += i * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    return handle;
}

void Renderer::Impl::resize(const UINT w, const UINT h) {
    if (width == w && height == h) {
        return;
    }
    diagnostics::log("ResizeBuffers");
    if (width) {
        waitForGpu();
    }
    for (auto& image : back) {
        image.Reset();
    }
    depth.Reset();
    savedDepth.Reset();
    checkResult("ResizeBuffers", swap->ResizeBuffers(frameCount, w, h, format, 0));
    width = w;
    height = h;
    history.reset();
    texture(scene, Slot::scene, w, h, format, sampled);
    texture(reflection, Slot::reflection, w, h, format, sampled);
    for (UINT i = 0; i < frameCount; ++i) {
        checkResult("GetBuffer", swap->GetBuffer(i, IID_PPV_ARGS(&back[i])));
        device->CreateRenderTargetView(back[i].Get(), nullptr, target(i));
    }
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = desc.DepthOrArraySize = 1;
    desc.Format = DXGI_FORMAT_D32_FLOAT;
    desc.SampleDesc.Count = 1;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = desc.Format;
    clear.DepthStencil.Depth = 1;
    checkResult("CreateCommittedResource",
                device->CreateCommittedResource(&heap,
                                                D3D12_HEAP_FLAG_NONE,
                                                &desc,
                                                D3D12_RESOURCE_STATE_DEPTH_WRITE,
                                                &clear,
                                                IID_PPV_ARGS(&depth)));
    createDepthCache(heap, desc);
    device->CreateDepthStencilView(depth.Get(), nullptr, depthViews->GetCPUDescriptorHandleForHeapStart());
}
} // namespace ge::dx12
